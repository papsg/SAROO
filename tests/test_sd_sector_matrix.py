"""Selected SD sector wrapper against independent historical event controls."""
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


class SDSectorMatrixTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        output = ROOT / 'tests/build/sd-sector-matrix'
        output.mkdir(parents=True, exist_ok=True)
        cls.target = Path(tempfile.mkdtemp(prefix='case-', dir=output))
        cls.source = ROOT / 'Firm_MCU/Main/sdio_h7.c'
        raw = cls.source.read_bytes()

        def body(signature):
            start = raw.index(signature)
            return raw[start:raw.index(b'\n}', start) + 2] + b'\n'

        defines = []
        for name, value in ((b'SDBUF_SIZE', b'8'),
                            (b'SD_DIRECT_MAX_SECTORS', b'4096')):
            match = re.search(rb'^#define ' + name + rb' [^\n]+$', raw, re.M)
            if not match or match.group().split()[-1] != value:
                raise RuntimeError(f'Unexpected selected SD bound: {name.decode()}')
            defines.append(match.group() + b'\n')
        sector = raw[raw.index(b'static __attribute__((noinline)) int sd_sectors('):
                     raw.index(b'int sdcard_identify(')]
        cast = b'u32 address = (u32)buf;'
        if sector.count(cast) != 1:
            raise RuntimeError('Expected exactly one host DMA-address cast')
        sector = sector.replace(cast, b'u32 address = model_sd_address(buf);')
        selected = b''.join(defines) + body(b'static int sd_range_valid(') + sector
        (cls.target / 'sector_matrix.inc').write_bytes(selected)
        inputs = {'sdio_h7.c': raw, 'sector_matrix.inc': selected}
        for name in ('sd_sector_matrix.c', 'test_sd_sector_matrix.py'):
            inputs[name] = (ROOT / 'tests' / name).read_bytes()
        (cls.target / 'inputs.json').write_text(json.dumps({
            name: hashlib.sha256(content).hexdigest() for name, content in inputs.items()
        }, indent=2) + '\n')
        cls.flags = ['-O2'] if os.environ.get('SAROO_SD_PROFILE') == 'release' else [
            '-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer']
        cls.binary = cls.compile(cls.target, selected)

    @classmethod
    def compile(cls, folder, source):
        folder.mkdir(exist_ok=True)
        (folder / 'sector_matrix.inc').write_bytes(source)
        binary = folder / 'sd-sector-matrix'
        command = [*shlex.split(os.environ.get('CC', 'cc')), '-std=gnu11', '-g',
                   '-Wall', '-Wextra', '-Werror', *cls.flags, '-I', str(folder),
                   str(ROOT / 'tests/sd_sector_matrix.c'), '-o', str(binary)]
        (folder / 'command.json').write_text(json.dumps(command, indent=2) + '\n')
        result = subprocess.run(command, capture_output=True, text=True, timeout=60)
        (folder / 'compile.log').write_text(result.stdout + result.stderr)
        if result.returncode:
            raise RuntimeError(result.stdout + result.stderr)
        return binary

    def invoke(self, scenario, binary=None):
        target = binary or self.binary
        result = subprocess.run([str(target), scenario],
                                capture_output=True, text=True, timeout=30,
                                env={**os.environ, 'UBSAN_OPTIONS': 'halt_on_error=1'})
        (target.parent / f'{scenario}.log').write_text(result.stdout + result.stderr)
        return result

    def test_selected_wrapper_matches_11020_event_sequences(self):
        result = self.invoke('matrix')
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('11020 sector event comparisons pass', result.stdout)

    def test_unaligned_bounce_progress_and_failure_order(self):
        result = self.invoke('unaligned')
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('48 unaligned event controls pass', result.stdout)

    def test_whole_request_refusals_have_no_transfer_side_effects(self):
        result = self.invoke('refusals')
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('18 whole-request refusal controls pass', result.stdout)

    def test_wrong_bounce_progress_trips_event_oracle(self):
        source = (self.target / 'sector_matrix.inc').read_bytes()
        old = b'start += count;'
        self.assertEqual(source.count(old), 1)
        inverse = self.target / 'wrong-bounce-progress'
        binary = self.compile(inverse, source.replace(old, b'start++;', 1))
        result = self.invoke('matrix', binary)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('events[i].block == expected[i].block', result.stderr)

    def test_stale_rca_cannot_bypass_revoked_media_admission(self):
        source = (self.target / 'sector_matrix.inc').read_bytes()
        old = b'!sd_range_valid(start, size) || !sdio_ready()'
        self.assertEqual(source.count(old), 1)
        inverse = self.target / 'stale-rca'
        binary = self.compile(inverse, source.replace(
            old, b'!sd_range_valid(start, size) || !sd_rca', 1))
        result = self.invoke('refusals', binary)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('got == want', result.stderr)


if __name__ == '__main__':
    unittest.main()
