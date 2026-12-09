"""Check actual query publication and physical-disc authentication callers."""
import os
from pathlib import Path
import re
import shlex
import subprocess
import tempfile
import unittest

from test_menu_cdplayer import ROOT, function


class MenuCDQueryTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        source = Path(os.environ.get('SAROO_MENU_CD_SOURCE', ROOT / 'Firm_Saturn'))
        raw = (source / 'cdblock.c').read_bytes()
        names = ('cdc_get_status', 'cdc_get_hwinfo', 'cdc_get_cddev',
                 'cdc_get_filter_range', 'cdc_get_filter_mode', 'cdc_get_filter_connect',
                 'cdc_get_buffer_size', 'cdc_get_numsector', 'cdc_get_actsize',
                 'cdc_get_sector_info', 'cdc_auth_status', 'cdc_get_file_scope',
                 'cdc_set_size', 'cdc_auth_device', 'jhl_auth_hack', 'cdblock_check',
                 'cdc_init', 'cd_cmd')
        header = (source / 'main.h').read_bytes()
        ticks = re.search(rb'^#define MS2TICK\b[^\n]+', header, re.M).group()
        progress = re.search(rb'^#define CDC_PROGRESS_TIMEOUT\b[^\n]+', raw, re.M).group()
        timer = function(header.replace(b'static inline int timer_reached',
                                        b'static int timer_reached'), 'timer_reached')
        code = ticks + b'\n' + progress + b'\n' + timer + b''.join(function(raw, name) for name in names)
        # Run the actual cdc_file_test admission prefix without its later media reads.
        file_test = function(raw, 'cdc_file_test')
        code += file_test[:file_test.index(b'\tshow_toc();')] + b'\tshow_toc();\n}\n'
        # Model only the relocated routine's storage and call.
        for original, replacement in (
            (b'memcpy((u8*)0x06080000, cdc_auth_hram, 0x400);',
             b'memcpy(auth_copy, cdc_auth_hram, 0x400);'),
            (b'int (*go)(CDCMD*, int) = (void*)0x06080000;',
             b'int (*go)(CDCMD*, int) = auth_go;'),
        ):
            assert code.count(original) == 1
            code = code.replace(original, replacement)

        build = ROOT / 'tests/build/menu-cd-queries'
        build.mkdir(parents=True, exist_ok=True)
        cls.target = Path(tempfile.mkdtemp(prefix='case-', dir=build))
        (cls.target / 'actual.inc').write_bytes(code)
        cls.binary = cls.target / 'menu-cd-queries'
        flags = ['-O2'] if os.environ.get('SAROO_MENU_CD_PROFILE') == 'release' else [
            '-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer']
        result = subprocess.run(
            [*shlex.split(os.environ.get('CC', 'cc')), '-std=gnu11', '-g',
             '-Wall', '-Wextra', '-Werror', '-Wno-unused-variable', *flags, '-I', str(cls.target),
             str(ROOT / 'tests/menu_cd_queries.c'), '-o', str(cls.binary)],
            capture_output=True, text=True, timeout=60)
        (cls.target / 'compile.log').write_text(result.stdout + result.stderr)
        if result.returncode:
            raise RuntimeError(result.stderr)

    def scenario(self, name):
        result = subprocess.run(
            [str(self.binary), name], capture_output=True, text=True, timeout=10,
            env={**os.environ, 'UBSAN_OPTIONS': 'halt_on_error=1'})
        (self.target / f'{name}.log').write_text(result.stdout + result.stderr)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_queries_preserve_outputs_after_errors(self):
        self.scenario('errors')

    def test_queries_decode_success_and_optional_status(self):
        self.scenario('success')

    def test_authentication_requires_setup_and_valid_status(self):
        self.scenario('auth')

    def test_authentication_restores_size_and_preserves_first_error(self):
        self.scenario('restore')

    def test_device_authentication_propagates_errors(self):
        self.scenario('device')

    def test_device_authentication_stops_on_terminal_status(self):
        self.scenario('device-terminal')

    def test_console_authentication_has_outer_deadline(self):
        for suffix in ('', '-wrap'):
            with self.subTest(suffix=suffix):
                self.scenario('device-timeout' + suffix)

    def test_console_status_poll_has_outer_deadline(self):
        for suffix in ('', '-wrap'):
            with self.subTest(suffix=suffix):
                self.scenario('check-timeout' + suffix)

    def test_console_busy_status_also_has_outer_deadline(self):
        for suffix in ('', '-wrap'):
            with self.subTest(suffix=suffix):
                self.scenario('check-busy' + suffix)

    def test_console_status_poll_stops_on_terminal_states(self):
        self.scenario('check-terminal')

    def test_console_setup_stops_at_first_error(self):
        self.scenario('check-setup')

    def test_console_toc_callers_stop_on_setup_and_toc_errors(self):
        self.scenario('console-init')

    def test_terminal_authentication_error_restores_sector_size(self):
        self.scenario('terminal-auth')

    def test_stalled_pre_auth_wait_expires_before_setup(self):
        for suffix in ('', '-wrap'):
            with self.subTest(wrap=bool(suffix)):
                self.scenario('pre-timeout' + suffix)

    def test_stalled_post_auth_wait_restores_size_and_keeps_timeout(self):
        for suffix in ('', '-wrap', '-cleanup', '-wrap-cleanup'):
            with self.subTest(suffix=suffix):
                self.scenario('post-timeout' + suffix)

    def test_two_progressing_auth_waits_use_separate_budgets(self):
        self.scenario('slow-auth')

    def test_relocated_auth_failure_restores_sector_size(self):
        self.scenario('auth-raw-failure')


if __name__ == '__main__':
    unittest.main()
