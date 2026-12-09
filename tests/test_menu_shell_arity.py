"""Check mandatory operands in the two stock serial-console dispatchers."""
import os
from pathlib import Path
import re
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class MenuShellArityTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        source = Path(os.environ.get('SAROO_MENU_SHELL_DIR', ROOT / 'Firm_Saturn'))
        cls.shells = {name: (source / name).read_text() for name in
                      ('sci_shell.c', 'ubr_debug.c')}
        shell = cls.shells['sci_shell.c']
        start = shell.index('{', shell.index('CMD(wtt)'))
        at, depth = start + 1, 1
        while depth:
            if shell[at] == '{': depth += 1
            elif shell[at] == '}': depth -= 1
            at += 1
        guard = next((line for line in shell.splitlines()
                      if line.startswith('#define NEED(')), '#define NEED(n)')
        code = (guard + '\nstatic void selected_wtt(int argc, int *arg) {\n'
                '(void)argc;\n'
                'for (unsigned dispatch = 0; dispatch < 1; ++dispatch) {\n'
                + shell[start+1:at-1] + '\n}\n}\n')
        cls.work = tempfile.TemporaryDirectory(prefix='saroo-shell-arity-')
        work = Path(cls.work.name)
        (work / 'wtt.inc').write_text(code)
        cls.binary = work / 'shell-arity'
        result = subprocess.run([
            os.environ.get('CC', 'cc'), '-std=gnu11', '-O1', '-g', '-Wall',
            '-Wextra', '-Werror', '-fsanitize=address,undefined',
            '-fno-omit-frame-pointer', '-I', str(work),
            str(ROOT / 'tests/menu_shell_arity.c'), '-o', str(cls.binary),
        ], capture_output=True, timeout=30)
        if result.returncode:
            raise RuntimeError(result.stderr.decode())

    @classmethod
    def tearDownClass(cls):
        cls.work.cleanup()

    def test_all_required_operands_are_guarded_before_use(self):
        common = {'rb': 1, 'rw': 1, 'rd': 1, 'wb': 2,
                  'ww': 2, 'wd': 2, 'go': 1}
        extra = {'sci_shell.c': {'wtt': 1, 'jhl': 1, 'loadb': 1},
                 'ubr_debug.c': {'r0': 1, 'r6': 1}}
        for name, source in self.shells.items():
            self.assertIn('#define NEED(n) if(argc<(n))', source)
            for cmd, count in (common | extra[name]).items():
                with self.subTest(shell=name, command=cmd):
                    match = re.search(r'\bCMD\(' + cmd + r'\)\s*\{', source)
                    self.assertIsNotNone(match)
                    next_command = source.find('CMD(', match.end())
                    block = source[match.end():next_command if next_command >= 0 else None]
                    self.assertIn('arg[', block)
                    self.assertIn('NEED(' + str(count) + ');', block)
                    self.assertLess(block.index('NEED('), block.index('arg['))

    def test_missing_argument_skips_actual_command_body(self):
        result = subprocess.run([str(self.binary), 'missing'], capture_output=True,
                                timeout=10,
                                env={**os.environ, 'UBSAN_OPTIONS': 'halt_on_error=1'})
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_valid_argument_keeps_command_path(self):
        result = subprocess.run([str(self.binary), 'valid'], capture_output=True,
                                timeout=10,
                                env={**os.environ, 'UBSAN_OPTIONS': 'halt_on_error=1'})
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_full_width_count_avoids_signed_overflow(self):
        result = subprocess.run([str(self.binary), 'high'], capture_output=True,
                                timeout=10,
                                env={**os.environ, 'UBSAN_OPTIONS': 'halt_on_error=1'})
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)


if __name__ == '__main__':
    unittest.main()
