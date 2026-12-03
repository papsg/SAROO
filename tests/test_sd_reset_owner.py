"""Join current public disk wrappers, SD reset and virtual-tray ownership."""
# Adapted from paps-g b483124c; no private source preparation or device access.
import hashlib
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]


def function(source, signature):
    start = source.index(signature)
    brace = source.index(b'{', start)
    depth, end = 1, brace + 1
    while depth:
        depth += (source[end] == ord('{')) - (source[end] == ord('}'))
        end += 1
    return source[start:end] + b'\n'


class SDResetOwnerTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        build = ROOT / 'tests/build/sd-reset-owner'
        build.mkdir(parents=True, exist_ok=True)
        cls.target = Path(tempfile.mkdtemp(prefix='case-', dir=build))
        cls.results = []
        source_root = Path(os.environ.get('SAROO_SD_RESET_ROOT', ROOT / 'Firm_MCU'))
        driver = (source_root / 'Main/sdio_h7.c').read_bytes()
        tray = (source_root / 'Saturn/saturn_main.c').read_bytes()
        diskio = (source_root / 'FatFS/diskio.c').read_bytes()
        constants = re.search(rb'^#define SDCLK_LOW\s+\d+', driver, re.M)
        assert constants
        inputs = {
            'sdio_h7.c': driver,
            'saturn_main.c': tray,
            'diskio.c': diskio,
            'reset-constants.inc': constants[0] + b'\n',
            'reset.inc': (function(driver, b'int sdio_ready(void)') +
                          function(driver, b'int sdio_reset(void)')),
            'tray.inc': function(tray, b'static int service_tray(void)'),
            'main.h': (ROOT / 'tests/diskio-stubs/main.h').read_bytes(),
            'cmsis_os2.h': (ROOT / 'tests/diskio-stubs/cmsis/cmsis_os2.h').read_bytes(),
            'sd_reset_owner.c': (ROOT / 'tests/sd_reset_owner.c').read_bytes(),
            'test_sd_reset_owner.py': Path(__file__).read_bytes(),
        }
        for name in ('ff.h', 'ffconf.h', 'diskio.h'):
            inputs[name] = (source_root / 'FatFS' / name).read_bytes()
        for name, content in inputs.items():
            (cls.target / name).write_bytes(content)
        (cls.target / 'inputs.json').write_text(json.dumps({
            name: hashlib.sha256(content).hexdigest() for name, content in inputs.items()
        }, indent=2) + '\n')
        flags = ['-O2'] if os.environ.get('SAROO_FIRMWARE_SAVE_PROFILE') == 'release' else [
            '-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer']
        cls.binary = cls.target / 'sd-reset-owner'
        command = [*shlex.split(os.environ.get('CC', 'cc')), '-std=gnu11', '-g',
                   '-Wall', '-Wextra', '-Werror', '-Wno-unused-parameter',
                   *flags, '-I', str(cls.target),
                   str(cls.target / 'sd_reset_owner.c'), str(cls.target / 'diskio.c'),
                   '-o', str(cls.binary)]
        result = subprocess.run(command, capture_output=True, timeout=60)
        (cls.target / 'compile.log').write_bytes(result.stdout + result.stderr)
        if result.returncode:
            raise RuntimeError(result.stderr.decode(errors='replace'))

    @classmethod
    def tearDownClass(cls):
        (cls.target / 'results.json').write_text(json.dumps(cls.results, indent=2) + '\n')

    def case(self, mode, value=0):
        result = subprocess.run([str(self.binary), mode, str(value)],
                                capture_output=True, timeout=10,
                                env={**os.environ, 'UBSAN_OPTIONS': 'halt_on_error=1',
                                     'ASAN_OPTIONS': 'detect_leaks=0'})
        self.results.append(dict(mode=mode, value=value,
                                 status=result.returncode,
                                 out=result.stdout.decode(errors='replace'),
                                 err=result.stderr.decode(errors='replace')))
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_reinsertion_and_revoked_resume_hold_owner_through_identification(self):
        for mode in ('reset', 'resume'):
            with self.subTest(mode=mode): self.case(mode)

    def test_reset_cannot_replace_an_outstanding_read_or_write(self):
        for mode in ('read-owner', 'write-owner'):
            with self.subTest(mode=mode): self.case(mode)

    def test_every_acquisition_error_prevents_reset_and_release(self):
        for value in (-1, -2, -3, -4, -5, -6):
            with self.subTest(value=value): self.case('acquire-error', value)
        self.case('missing-owner')

    def test_failed_identification_releases_owner_and_revokes_session(self):
        self.case('identify-error')

    def test_ready_resume_performs_no_reset_or_disk_acquisition(self):
        self.case('healthy')

    def test_fatfs_sync_owns_disk_and_propagates_result(self):
        for mode in ('sync', 'sync-error'):
            with self.subTest(mode=mode): self.case(mode)

    def test_failed_write_waits_for_programming_before_retry(self):
        for mode in ('retry-sync', 'retry-sync-error'):
            with self.subTest(mode=mode): self.case(mode)


if __name__ == '__main__': unittest.main()
