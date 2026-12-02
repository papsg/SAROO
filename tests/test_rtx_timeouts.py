"""Compare the selected RTX timeout gates with the same source ungated."""
# Adapted from paps-g b483124c; host test only, never linked into firmware.
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


def function(source, name):
    match = re.search(r'^.*\b' + name + r' \([^\n]*\) \{', source, re.M)
    if match is None:
        raise AssertionError('Missing selected RTX function: ' + name)
    return source[match.start():source.index('\n}', match.start()) + 2] + '\n'


class RTXTimeoutTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        sdk_name = os.environ.get('SAROO_RTX_SDK')
        if not sdk_name:
            raise unittest.SkipTest('set SAROO_RTX_SDK to the CMSIS/RTOS2 directory')
        sdk = Path(sdk_name).resolve()
        source = sdk / 'RTX/Source'
        selected = ROOT / 'Firm_MCU/RTE/CMSIS/RTX'
        if not (source / 'rtx_evr.c').is_file():
            raise AssertionError('SAROO_RTX_SDK lacks the RTX source provider')
        builder = (ROOT / 'tools/crates/firmware-build/src/mcu.rs').read_text()
        gates = re.search(r'const RTX_TIMEOUT_GATES: \[&str; 6\] = \[(.*?)\];', builder, re.S)
        if gates is None:
            raise AssertionError('Selected timeout gate list changed')
        flags = re.findall(r'"(-DEVR_RTX_[A-Z_]+_TIMEOUT_DISABLE)"', gates[1])
        if len(flags) != 6 or len(set(flags)) != 6:
            raise AssertionError('Selected timeout gate set is incomplete')

        build = ROOT / 'tests/build/rtx-timeouts'
        build.mkdir(parents=True, exist_ok=True)
        cls.target = Path(tempfile.mkdtemp(prefix='case-', dir=build))
        (cls.target / 'RTX_Config.h').write_bytes(
            (ROOT / 'Firm_MCU/RTE/CMSIS/RTX_Config.h').read_bytes())
        (cls.target / 'cmsis_compiler.h').write_text(
            '#define __WEAK __attribute__((weak))\n')
        helpers = ''.join(function((selected / 'rtx_lib.h').read_text(), name) for name in (
            'osRtxThreadObject', 'osRtxKernelGetState', 'osRtxThreadGetRunning'))
        thread = (selected / 'rtx_thread.c').read_text()
        start = thread.index('#if (!defined(EVR_RTX_DISABLE)')
        end = thread.index('\n#endif', start) + len('\n#endif')
        root = thread[start:end] + '\n'
        names = ('osRtxThreadListPut', 'osRtxThreadListGet', 'osRtxThreadListRemove',
                 'osRtxThreadReadyPut', 'osRtxThreadDelayInsert', 'osRtxThreadDelayRemove',
                 'osRtxThreadDelayTick', 'osRtxThreadBlock', 'osRtxThreadSwitch',
                 'osRtxThreadDispatch', 'osRtxThreadWaitExit', 'svcRtxThreadYield')
        system = (selected / 'rtx_system.c').read_text()
        body = helpers + root + ''.join(function(thread, name) for name in names)
        body += function(system, 'osRtxTick_Handler')
        (cls.target / 'kernel-functions.inc').write_text(body)
        includes = [cls.target, sdk / 'Include', sdk / 'RTX/Include', source,
                    ROOT / 'Firm_MCU/RTE/CMSIS']
        common = [*shlex.split(os.environ.get('CC', 'cc')), '-std=c11', '-O2', '-g',
                  '-Wall', '-Wextra', '-Werror', '-fno-strict-aliasing',
                  '-fsanitize=address,undefined', '-fno-omit-frame-pointer',
                  *(f'-I{path}' for path in includes)]
        cls.binaries = {}
        cls.robin_binaries = {}
        for variant in ('baseline', 'selected', 'custom',
                        'baseline-robin', 'selected-robin'):
            kind = variant.split('-')[0]
            robin = int(variant.endswith('-robin'))
            binary = cls.target / variant
            command = [*common, *(flags if kind == 'selected' else []),
                       f'-DOS_ROBIN_ENABLE={robin}', '-DTEST_TICK_PUBLICATION=1',
                       f'-DTEST_CUSTOM_HOOKS={int(kind == "custom")}',
                       str(ROOT / 'tests/rtx_timeouts.c'), str(source / 'rtx_evr.c'),
                       '-o', str(binary)]
            result = subprocess.run(command, capture_output=True, text=True, timeout=60)
            (cls.target / (variant + '-command.json')).write_text(json.dumps(command, indent=2))
            (cls.target / (variant + '-compile.log')).write_text(result.stdout + result.stderr)
            if result.returncode:
                raise AssertionError(result.stdout + result.stderr)
            (cls.robin_binaries if robin else cls.binaries)[kind] = binary

    def compare(self, name, count):
        observations = {}
        for variant, binary in self.binaries.items():
            result = subprocess.run([str(binary), name], capture_output=True, text=True,
                                    timeout=15, env={**os.environ, 'UBSAN_OPTIONS': 'halt_on_error=1'})
            (self.target / (variant + '-' + name + '.log')).write_text(result.stdout + result.stderr)
            self.assertEqual(result.returncode, 0, variant + ': ' + result.stdout + result.stderr)
            match = re.fullmatch(r'pass cases=(\d+) trace=([0-9a-f]+) hooks=(\d+)\n', result.stdout)
            self.assertIsNotNone(match, result.stdout)
            self.assertEqual(int(match[1]), count)
            self.assertEqual(int(match[3]) > 0, variant == 'custom')
            observations[variant] = match.groups()[:2]
        self.assertEqual(observations['baseline'], observations['selected'])
        self.assertEqual(observations['baseline'], observations['custom'])

    def test_waiter_lists_and_indefinite_waits(self):
        self.compare('lists', 1032)

    def test_simultaneous_expiration_and_clock_wrap(self):
        self.compare('simultaneous', 4)

    def test_release_on_both_sides_of_timeout(self):
        self.compare('release', 36)

    def test_yield_and_locked_kernel(self):
        self.compare('scheduling', 2)

    def round_robin(self, enabled):
        observations = {}
        for variant, binary in (self.robin_binaries if enabled else self.binaries).items():
            if variant == 'custom':
                continue
            result = subprocess.run([str(binary), 'round-robin'], capture_output=True, text=True,
                                    timeout=15, env={**os.environ, 'UBSAN_OPTIONS': 'halt_on_error=1'})
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            match = re.fullmatch(r'pass cases=(\d+) trace=([0-9a-f]+) hooks=0\n', result.stdout)
            self.assertIsNotNone(match, result.stdout)
            self.assertEqual(int(match[1]), 80 if enabled else 20)
            observations[variant] = match.groups()[:2]
        self.assertEqual(observations['baseline'], observations['selected'])

    def test_disabled_round_robin(self):
        self.round_robin(False)

    def test_enabled_round_robin(self):
        self.round_robin(True)


if __name__ == '__main__':
    unittest.main()
