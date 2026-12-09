"""Exercise stock serial authentication's command and EFLS admission order."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

from test_menu_cdplayer import ROOT, function


class MenuCDAuthEventTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        source = Path(os.environ.get('SAROO_MENU_CD_SOURCE', ROOT / 'Firm_Saturn'))
        raw = (source / 'cdblock.c').read_bytes()
        code = b'\n'.join(function(raw, name) for name in
                          ('cdc_reply', 'cdc_cmd', 'cdc_auth_device'))
        cls.work = tempfile.TemporaryDirectory(prefix='saroo-auth-event-')
        work = Path(cls.work.name)
        (work / 'actual.inc').write_bytes(code)
        cls.binary = work / 'auth-event'
        subprocess.run([
            os.environ.get('CC', 'cc'), '-std=gnu11', '-O1', '-g', '-Wall',
            '-Wextra', '-Werror', '-Wno-unused-function',
            '-fsanitize=address,undefined', '-fno-omit-frame-pointer',
            '-I', str(work), str(ROOT / 'tests/menu_cd_auth_event.c'),
            '-o', str(cls.binary),
        ], check=True, capture_output=True, timeout=30)

    @classmethod
    def tearDownClass(cls):
        cls.work.cleanup()

    def scenario(self, name):
        result = subprocess.run([str(self.binary), name], capture_output=True,
                                timeout=10,
                                env={**os.environ, 'UBSAN_OPTIONS': 'halt_on_error=1'})
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_unready_command_preserves_pending_event(self):
        self.scenario('busy')

    def test_admitted_command_clears_old_event_once(self):
        self.scenario('admitted')

    def test_command_timeout_does_not_wait_for_authentication(self):
        self.scenario('command-timeout')


if __name__ == '__main__':
    unittest.main()
