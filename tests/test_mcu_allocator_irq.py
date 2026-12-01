"""Compile the MCU's selected allocator wrappers with a preemption detector."""
import os
from pathlib import Path
import re
import shlex
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


def function(source, signature):
    match = re.search(rb'^' + re.escape(signature) + rb'\n\{', source, re.M)
    assert match, signature
    return source[match.start():source.index(b'\n}', match.end()) + 3]


class MCUAllocatorIRQTests(unittest.TestCase):
    def test_provider_runs_masked_and_restores_previous_state(self):
        source = Path(os.environ.get('SAROO_MCU_SOURCE', ROOT / 'Firm_MCU'))
        raw = (source / 'Main/main.c').read_bytes()
        actual = function(raw, b'void *malloc(size_t size)').replace(
            b'void *malloc(', b'void *saroo_malloc(')
        actual += function(raw, b'void free(void *p)').replace(
            b'void free(', b'void saroo_free(')
        with tempfile.TemporaryDirectory(prefix='mcu-allocator-', dir=ROOT / 'tests/build') as d:
            path = Path(d)
            (path / 'actual.inc').write_bytes(actual)
            binary = path / 'test'
            flags = ['-O2'] if os.environ.get('SAROO_MCU_PROFILE') == 'release' else [
                '-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer']
            result = subprocess.run([
                *shlex.split(os.environ.get('CC', 'cc')), '-std=c11', '-Wall', '-Wextra',
                '-Werror', *flags, '-I', str(path), str(ROOT / 'tests/mcu_allocator_irq.c'),
                '-o', str(binary)], capture_output=True, text=True, timeout=60)
            self.assertEqual(result.returncode, 0, result.stderr)
            result = subprocess.run([str(binary)], capture_output=True, text=True, timeout=10,
                                    env={**os.environ, 'UBSAN_OPTIONS': 'halt_on_error=1'})
            self.assertEqual(result.returncode, 0, result.stderr)


if __name__ == '__main__':
    unittest.main()
