"""Run the stock console's actual reader/parser with bounded host buffers."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class MenuShellBoundsTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        source = Path(os.environ.get('SAROO_MENU_SHELL_SOURCE',
                                     ROOT / 'Firm_Saturn/sci_shell.c')).read_bytes()
        start = source.index(b'int gets_from_stm32 = 0;')
        end = source.index(b'static int dump_width', start)
        cls.work = tempfile.TemporaryDirectory(prefix='saroo-menu-shell-')
        work = Path(cls.work.name)
        (work / 'actual.inc').write_bytes(source[start:end])
        cls.binary = work / 'menu-shell-bounds'
        result = subprocess.run([
            os.environ.get('CC', 'cc'), '-std=gnu11', '-O1', '-g', '-Wall',
            '-Wextra', '-Werror', '-Wno-pointer-sign', '-fsanitize=address,undefined',
            '-fno-omit-frame-pointer', '-I', str(work),
            str(ROOT / 'tests/menu_shell_bounds.c'), '-o', str(cls.binary),
        ], capture_output=True, timeout=30)
        if result.returncode:
            raise RuntimeError(result.stderr.decode())

    @classmethod
    def tearDownClass(cls):
        cls.work.cleanup()

    def scenario(self, name):
        result = subprocess.run([str(self.binary), name], capture_output=True,
                                timeout=10,
                                env={**os.environ, 'UBSAN_OPTIONS': 'halt_on_error=1'})
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_serial_length_and_drain(self):
        self.scenario('serial')

    def test_shared_length_and_acknowledgment(self):
        self.scenario('shared')

    def test_numeric_slot_limit(self):
        self.scenario('numbers')

    def test_history_recall_preserves_saved_length(self):
        self.scenario('history')


if __name__ == '__main__':
    unittest.main()
