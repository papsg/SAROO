"""Actual CD worker, command handoff and FatFs on authored fragmented FAT32."""
# Adapted from paps-g 7b490a72 / SSR-036; host scheduling is modeled.
import hashlib
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest

import test_cdc_drive as drive

ROOT = Path(__file__).resolve().parents[1]


def function(raw, signature):
    start = raw.index(signature)
    return raw[start:raw.index(b'\n}', start) + 2] + b'\n'


class CDStartupRequestTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        drive.CDDriveTests.setUpClass()
        source = ROOT / 'Firm_MCU/Saturn'
        main = (source / 'saturn_main.c').read_bytes()
        cdc = (source / 'saturn_cdc.c').read_bytes()
        build = ROOT / 'tests/build/cdc-startup-request'
        build.mkdir(parents=True, exist_ok=True)
        cls.target = Path(tempfile.mkdtemp(prefix='case-', dir=build))
        cls.results = []
        copy = (ROOT / 'tests/cdc_copy.c').read_bytes()
        stub = b'static void disk_task_wakeup(void) { assert(0); }'
        assert copy.count(stub) == 1
        copy = copy.replace(stub,
            b'static void (*copy_wakeup_hook)(void);\n'
            b'static void disk_task_wakeup(void) { if (copy_wakeup_hook) copy_wakeup_hook(); }')
        (cls.target / 'cdc_copy.c').write_bytes(copy)
        harness = (ROOT / 'tests/cdc_drive.c').read_bytes()
        harness = harness[:harness.index(b'int main(')]
        original = b'static void disk_task_wakeup(void) { assert(!irq_depth);wakeups++; }'
        assert harness.count(original) == 1
        harness = harness.replace(original,
            b'static void (*whole_wakeup_hook)(void);\n'
            b'static void disk_task_wakeup(void) { assert(!irq_depth);wakeups++;'
            b'if (whole_wakeup_hook) whole_wakeup_hook(); }')
        assert harness.count(b'#include "drive-dispatch.inc"') == 1
        harness = harness.replace(b'#include "drive-dispatch.inc"',
                                  b'int reset_filter(void);\n#include "drive-dispatch.inc"')
        (cls.target / 'drive-harness.inc').write_bytes(harness)

        dispatch = (drive.CDDriveTests.target / 'drive-dispatch.inc').read_bytes()
        full = function(cdc, b'void cdc_cmd_process(')
        for name, before in ((b'0x10', b'case 0x11: hirq'),
                             (b'0x48', b'case 0x55: hirq')):
            start = full.index(b'case ' + name + b':')
            entry = full[start:full.index(b'break;', start) + 6] + b'\n'
            assert dispatch.count(before) == 1 and entry not in dispatch
            dispatch = dispatch.replace(before, entry + before, 1)
        (cls.target / 'drive-dispatch.inc').write_bytes(dispatch)

        for name, raw, signatures in (
            ('whole-disk-task', main, (b'void disk_task(',)),
            ('actual-disc-read', main, (b'static int read_disc_bytes(',)),
            ('actual-sector-input', main, (b'int get_sector(',)),
            ('actual-filter', cdc, (b'static u8 sector_bcd(',
                                    b'static void mode2_header(', b'int filter_sector(')),
        ):
            extracted = b''.join(function(raw, sig) for sig in signatures)
            if name == 'whole-disk-task':
                # The private worker's integration gate is not part of the
                # public worker. Add a stop point only to this extracted copy,
                # at the same next-sector boundary, so the fixture observes
                # the first 20 admitted blocks before the real range ends.
                anchor = b'\t\twhile(cdb.fad<cdb.play_fad_end){\n_play_checkpoint:\n'
                assert extracted.count(anchor) == 1
                extracted = extracted.replace(anchor,
                    anchor + b'\t\t\tintegration_service_gate(1);\n', 1)
            (cls.target / (name + '.inc')).write_bytes(extracted)

        fatfs = cls.target / 'FatFS'
        fatfs.mkdir()
        for name in ('ff.c', 'ff.h', 'ffconf.h', 'ffunicode.c', 'diskio.h'):
            shutil.copyfile(ROOT / 'Firm_MCU/FatFS' / name, fatfs / name)
        config = fatfs / 'ffconf.h'
        raw = config.read_bytes()
        token = b'#define FF_USE_MKFS\t\t0'
        assert raw.count(token) == 1 and b'#define FF_FS_EXFAT\t\t(!SAROO_FAT32_ONLY)' in raw
        config.write_bytes(raw.replace(token, b'#define FF_USE_MKFS\t\t1'))

        includes = [cls.target, fatfs, drive.CDDriveTests.target, source, ROOT / 'tests']
        cls.binary = cls.target / 'worker'
        flags = ['-O2'] if os.environ.get('SAROO_CDC_PROFILE') == 'release' else [
            '-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer']
        command = [*shlex.split(os.environ.get('CC', 'cc')), '-std=gnu11', '-g',
                   '-Wall', '-Wextra', '-Werror', '-Wno-unused-variable',
                   '-Wno-unused-function', '-Wno-unused-label', '-Wno-sign-compare',
                   '-Wno-unused-parameter', '-Wno-parentheses', '-pthread',
                   '-DSAROO_FAT32_ONLY=1', *flags,
                   *['-I' + str(path) for path in includes],
                   str(ROOT / 'tests/cdc_startup_request.c'),
                   str(fatfs / 'ff.c'), str(fatfs / 'ffunicode.c'),
                   str(drive.OVERLAY), '-o', str(cls.binary)]
        cls.execute(command, 'compile', timeout=60)
        # Restore the former phase capture only in an extracted worker copy.
        # The rest of the command, filesystem and sector dependencies remain
        # identical. A replacement after the capture must then fail the
        # one-delay contract while the valid schedules still pass.
        inverse = cls.target / 'inverse'
        inverse.mkdir()
        worker = (cls.target / 'whole-disk-task.inc').read_bytes()
        before = (b'_restart_nowait:\n\t\tretained_startup = 0;\n'
                  b'\t\tif(cdb.pause_request){\n'
                  b'\t\t\tif (!acknowledge_drive_request()) goto _restart_wait;\n'
                  b'\t\t\tretained_startup = 1;\n')
        after = (b'_restart_nowait:\n'
                 b'\t\tretained_startup = cdb.pause_request < 0;\n'
                 b'\t\tif(cdb.pause_request){\n'
                 b'\t\t\tif (!acknowledge_drive_request()) goto _restart_wait;\n')
        assert worker.count(before) == 1
        (inverse / 'whole-disk-task.inc').write_bytes(worker.replace(before, after, 1))
        cls.inverse_binary = inverse / 'worker-inverse'
        inverse_command = command.copy()
        inverse_command.insert(inverse_command.index('-I' + str(cls.target)),
                               '-I' + str(inverse))
        inverse_command[-1] = str(cls.inverse_binary)
        cls.execute(inverse_command, 'compile-inverse', timeout=60)
        cls.image = cls.target / 'fragmented-fat32.img'
        cls.execute([cls.binary, 'create', cls.image], 'create', timeout=60)
        cls.image_hash = hashlib.sha256(cls.image.read_bytes()).hexdigest()
        inputs = [ROOT / 'tests/cdc_startup_request.c', Path(__file__),
                  ROOT / 'tests/cdc_drive.c', ROOT / 'tests/cdc_copy.c',
                  cls.target / 'cdc_copy.c', ROOT / 'tests/test_cdc_drive.py',
                  source / 'saturn_main.c', source / 'saturn_cdc.c',
                  ROOT / 'Firm_MCU/Saturn/cdc.h', *fatfs.iterdir(),
                  drive.OVERLAY, *cls.target.glob('*.inc'),
                  inverse / 'whole-disk-task.inc',
                  *drive.CDDriveTests.target.glob('*.inc')]
        (cls.target / 'inputs.json').write_text(json.dumps({
            str(path): hashlib.sha256(path.read_bytes()).hexdigest() for path in inputs
        }, indent=2) + '\n')

    @classmethod
    def execute(cls, command, label, timeout=45):
        command = [str(part) for part in command]
        result = subprocess.run(command, capture_output=True, timeout=timeout,
                                env={**os.environ, 'UBSAN_OPTIONS': 'halt_on_error=1'})
        (cls.target / (label + '.command.json')).write_text(json.dumps(command, indent=2) + '\n')
        (cls.target / (label + '.log')).write_bytes(result.stdout + result.stderr)
        cls.results.append(dict(label=label, returncode=result.returncode,
                                stdout=result.stdout.decode(errors='replace'),
                                stderr=result.stderr.decode(errors='replace')))
        if label.startswith('compile') or label == 'create':
            result.check_returncode()
        return result

    @classmethod
    def tearDownClass(cls):
        current = hashlib.sha256(cls.image.read_bytes()).hexdigest()
        (cls.target / 'results.json').write_text(json.dumps({
            'results': cls.results,
            'image_sha256_before': cls.image_hash,
            'image_sha256_after': current,
        }, indent=2) + '\n')
        assert current == cls.image_hash

    def test_replaced_startup_request_uses_acknowledged_play_phase(self):
        for mode in (0, 1, 2, 3, 4, 5, 7):
            with self.subTest(mode=mode):
                result = self.execute([self.binary, 'run', self.image, mode],
                                      f'run-{mode}')
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertIn(b'valid=1', result.stdout)

    def test_old_phase_capture_fails_after_replacement(self):
        for mode in (0, 1, 2, 3, 4, 5, 7):
            with self.subTest(mode=mode):
                result = self.execute([self.inverse_binary, 'run', self.image, mode],
                                      f'inverse-{mode}')
                expected = 42 if mode == 4 else 0
                self.assertEqual(result.returncode, expected,
                                 result.stdout + result.stderr)
                self.assertIn(b'valid=0' if mode == 4 else b'valid=1',
                              result.stdout)


if __name__ == '__main__':
    unittest.main()
