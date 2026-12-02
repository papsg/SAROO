"""Actual menu CD transfers with an ordered FIFO and scripted command errors."""
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess
import tempfile
import unittest

import test_cdc_bounds as mcu_bounds
from test_menu_cdplayer import ROOT, command_functions, function


class MenuCDTransferTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        source = Path(os.environ.get('SAROO_MENU_CD_SOURCE', ROOT / 'Firm_Saturn'))
        raw = (source / 'cdblock.c').read_bytes()
        names = ('cdc_set_size', 'cdc_reset_selector', 'cdc_cddev_connect',
                 'cdc_play_fad', 'cdc_get_numsector', 'cdc_get_del_data',
                 'cdc_end_trans', 'cdc_trans_data', 'cdc_get_toc')
        code = b''.join(function(raw, name) for name in names)
        if b'static int cdc_file_info(' in raw:
            code += b'\n#define HAS_FILE_INFO_COUNT 1\n' + function(raw, 'cdc_file_info')
        code += function(raw, 'cdc_get_file_info') + function(raw, 'cdc_read_sector')
        hooks = (source / 'game_patch.c').read_bytes()
        if b'static u8 kaitei_music_ready;' in hooks:
            code += b'\nstatic u8 kaitei_music_ready;\n'
        for name in ('KAITEI_DAISENSOU_handle1', 'KAITEI_DAISENSOU_handle2',
                     'KAITEI_DAISENSOU_patch'):
            code += function(hooks, name)
        for original, replacement in (
            (b'(void*)0x22400000', b'hook_ram'),
            (b'(u8*)0x22400000', b'hook_ram'),
            (b'(u8*)0x2AA000', b'hook_game'),
            (b'(u32*)(0x6007324)', b'&hook_install[0]'),
            (b'(u32*)(0x60044E0)', b'&hook_install[1]'),
        ):
            assert code.count(original) == 1
            code = code.replace(original, replacement)

        build = ROOT / 'tests/build/menu-cd-transfer'
        build.mkdir(parents=True, exist_ok=True)
        cls.target = Path(tempfile.mkdtemp(prefix='case-', dir=build))
        (cls.target / 'transfers.inc').write_bytes(code)
        header = (ROOT / 'Firm_Saturn/main.h').read_bytes()
        tick = next(line for line in header.splitlines() if line.startswith(b'#define MS2TICK('))
        elapsed = function(header.replace(b'static inline int timer_reached',
                                          b'static int timer_reached'), 'timer_reached')
        (cls.target / 'timing.inc').write_bytes(
            tick + b'\n' + elapsed.replace(b'static int', b'static __attribute__((unused)) int', 1))
        (cls.target / 'commands.inc').write_bytes(
            command_functions(raw) + function(raw, 'cdc_end_trans') + function(raw, 'cdc_read_file'))
        flags = ['-O2'] if os.environ.get('SAROO_MENU_CD_PROFILE') == 'release' else [
            '-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer']
        cls.flags = flags
        cls.binaries = {}
        for kind, definitions in (('transfers', []), ('commands', ['-DTEST_COMMAND'])):
            binary = cls.target / kind
            result = subprocess.run(
                [*shlex.split(os.environ.get('CC', 'cc')), '-std=gnu11', '-g', '-Wall',
                 '-Wextra', '-Werror', '-Wno-pointer-to-int-cast', *flags, *definitions,
                 '-I', str(cls.target), str(ROOT / 'tests/menu_cd_transfer.c'), '-o', str(binary)],
                capture_output=True, text=True, timeout=60)
            (cls.target / f'{kind}-compile.log').write_text(result.stdout + result.stderr)
            if result.returncode:
                raise RuntimeError(result.stderr)
            cls.binaries[kind] = binary

    @classmethod
    def mcu_binary(cls):
        if 'mcu' in cls.binaries:
            return cls.binaries['mcu']
        # Reuse the existing extractor for actual public MCU GETDEL/DataEnd.
        mcu_bounds.CDBoundsTests.setUpClass()
        source = ROOT / 'tests/menu_cd_transfer_mcu.c'
        binary = cls.target / 'mcu'
        command = [*shlex.split(os.environ.get('CC', 'cc')), '-std=gnu11', '-g',
                   '-Wall', '-Wextra', '-Werror', '-Wno-pointer-to-int-cast',
                   '-Wno-unused-variable', '-Wno-parentheses', *cls.flags,
                   '-DTEST_MCU_COUNTS', '-I', str(cls.target),
                   '-I', str(mcu_bounds.CDBoundsTests.target),
                   str(ROOT / 'tests/menu_cd_transfer.c'), str(source), '-o', str(binary)]
        result = subprocess.run(command, capture_output=True, text=True, timeout=60)
        (cls.target / 'mcu-compile.log').write_text(result.stdout + result.stderr)
        if result.returncode:
            raise RuntimeError(result.stderr)
        (cls.target / 'mcu-command.json').write_text(json.dumps(command, indent=2) + '\n')
        inputs = [ROOT / 'tests/menu_cd_transfer.c',
                  ROOT / 'tests/cdc_bounds.c', ROOT / 'tests/cdc_copy.c',
                  ROOT / 'tests/test_menu_cd_transfer.py',
                  ROOT / 'tests/test_cdc_bounds.py', source,
                  cls.target / 'transfers.inc', cls.target / 'timing.inc']
        inputs += [mcu_bounds.CDBoundsTests.target / name for name in
                   ('bounds.inc', 'copy.inc', 'types.h')]
        (cls.target / 'mcu-inputs.json').write_text(json.dumps(
            {str(path): hashlib.sha256(path.read_bytes()).hexdigest() for path in inputs},
            indent=2) + '\n')
        cls.binaries['mcu'] = binary
        return binary

    def scenario(self, name, kind='transfers'):
        if kind == 'mcu': self.mcu_binary()
        result = subprocess.run([str(self.binaries[kind]), name], capture_output=True,
                                text=True, timeout=30,
                                env={**os.environ, 'UBSAN_OPTIONS': 'halt_on_error=1'})
        (self.target / f'{name}.log').write_text(result.stdout + result.stderr)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_fifo_copy_preserves_alignment_and_byte_extent(self):
        self.scenario('copy')

    def test_toc_uses_longwords_and_releases_the_transfer(self):
        self.scenario('toc')

    def test_reads_preserve_partial_tails_and_form2_slicing(self):
        self.scenario('read')

    def test_reader_accepts_actual_mcu_fifo_and_data_end_counts(self):
        self.scenario('read', 'mcu')

    def test_mcu_partial_count_and_strict_comparison_control(self):
        self.scenario('mcu-count', 'mcu')
        selected = (self.target / 'mcu-count.log').read_text()
        self.assertIn('result=1 produced_words=1024 consumed_words=2', selected)

        # Recreate only the old exact-count comparison in copied menu source.
        code = (self.target / 'transfers.inc').read_bytes()
        guard = b'words < (bytes + 1)/2 || words > 1162'
        self.assertEqual(code.count(guard), 1)
        inverse = self.target / 'strict-count'
        inverse.mkdir()
        altered = code.replace(guard, b'words != (bytes + 1)/2 || words > 1162', 1)
        (inverse / 'transfers.inc').write_bytes(altered)
        binary = inverse / 'mcu-strict'
        command = [*shlex.split(os.environ.get('CC', 'cc')), '-std=gnu11', '-g',
                   '-Wall', '-Wextra', '-Werror', '-Wno-pointer-to-int-cast',
                   '-Wno-unused-variable', '-Wno-parentheses', *self.flags,
                   '-DTEST_MCU_COUNTS', '-DTEST_MCU_STRICT_COUNT',
                   '-I', str(inverse), '-I', str(self.target),
                   '-I', str(mcu_bounds.CDBoundsTests.target),
                   str(ROOT / 'tests/menu_cd_transfer.c'),
                   str(ROOT / 'tests/menu_cd_transfer_mcu.c'), '-o', str(binary)]
        compiled = subprocess.run(command, capture_output=True, text=True, timeout=60)
        (inverse / 'compile.log').write_text(compiled.stdout + compiled.stderr)
        self.assertEqual(compiled.returncode, 0, compiled.stdout + compiled.stderr)
        result = subprocess.run([str(binary), 'mcu-count'], capture_output=True,
                                text=True, timeout=30,
                                env={**os.environ, 'UBSAN_OPTIONS': 'halt_on_error=1'})
        (inverse / 'result.log').write_text(result.stdout + result.stderr)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('result=-1 produced_words=1024 consumed_words=2', result.stdout)
        (inverse / 'inputs.json').write_text(json.dumps({
            'transfers.inc': hashlib.sha256(altered).hexdigest(),
            'command': command}, indent=2) + '\n')

    def test_reader_propagates_all_command_failures(self):
        self.scenario('errors')

    def test_reader_accepts_only_bounded_completion_counts(self):
        self.scenario('counts')

    def test_reader_admission_and_size_arithmetic(self):
        self.scenario('admission')

    def test_file_information_bounds_and_cleanup(self):
        self.scenario('files')

    def test_music_hook_requires_complete_preload(self):
        self.scenario('hooks')

    def test_music_hook_accepts_actual_mcu_partial_tail_count(self):
        self.scenario('hooks', 'mcu')

    def test_empty_sector_wait_exits_terminal_states_and_preserves_partial_output(self):
        self.scenario('terminal')

    def test_stalled_sector_wait_expires_and_preserves_partial_output(self):
        self.scenario('stalled')

    def test_incremental_reads_get_a_fresh_deadline_for_each_empty_episode(self):
        self.scenario('progress')

    def test_query_error_while_waiting_preserves_partial_output(self):
        self.scenario('query-error')

    def test_accepted_data_ready_timeout_ends_once(self):
        self.scenario('cleanup', 'commands')

    def test_failed_data_end_preserves_readiness_and_output(self):
        self.scenario('end-errors', 'commands')

    def test_successful_data_end_acknowledges_readiness_and_returns_count(self):
        self.scenario('end-success', 'commands')

    def test_data_end_timeout_preserves_late_readiness(self):
        self.scenario('late-ready', 'commands')

    def test_other_commands_skip_transfer_cleanup(self):
        self.scenario('ordinary', 'commands')

    def test_busy_command_preserves_registers_events_and_response(self):
        self.scenario('busy-command', 'commands')

    def test_late_reply_allows_admission_after_timeout(self):
        self.scenario('timeout-retry', 'commands')

    def test_file_read_clears_stale_efls_without_waiting_for_completion(self):
        self.scenario('file-admission', 'commands')

    def test_refused_file_read_leaves_efls_and_registers_intact(self):
        self.scenario('file-refusal', 'commands')

    def test_fresh_efls_survives_fast_reply_and_command_errors(self):
        self.scenario('file-completion', 'commands')


if __name__ == '__main__':
    unittest.main()
