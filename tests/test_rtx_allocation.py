"""Run selected RTX allocation and lifetime paths on a Cortex-M7 QEMU model.

Adapted from paps-g private b483124c. A completed public GNU MCU build
supplies the pinned CMSIS headers; the providers come from current public main.
"""

import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
RTX = ROOT / 'Firm_MCU/RTE/CMSIS/RTX'


class RTXAllocationTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        name = os.environ.get('SAROO_RTX_BUILD')
        if not name:
            raise unittest.SkipTest('set SAROO_RTX_BUILD to a completed GNU MCU build')
        cls.build = Path(name).resolve(strict=True)
        cls.sdk = cls.build / 'sdk/rtos/RTX/Source'
        if not (cls.build / 'receipt.json').is_file() or not (cls.sdk / 'rtx_lib.h').is_file():
            raise AssertionError('SAROO_RTX_BUILD must be a completed public GNU MCU build')
        cls.cc = os.environ.get('SAROO_ARM_CC', 'arm-none-eabi-gcc')
        cls.qemu = os.environ.get('SAROO_ARM_QEMU', 'qemu-system-arm')
        if not shutil.which(cls.cc) or not shutil.which(cls.qemu):
            raise AssertionError('ARM GCC and qemu-system-arm are required')
        parent = ROOT / 'tests/build/rtx-allocation'
        parent.mkdir(parents=True, exist_ok=True)
        cls.target = Path(tempfile.mkdtemp(prefix='case-', dir=parent))
        kernel = (RTX / 'rtx_kernel.c').read_text()
        start = kernel.index('static osStatus_t svcRtxKernelInitialize (void) {')
        cls.initialize = kernel[start:kernel.index('\n}', start) + 2] + '\n'
        cls.includes = [cls.target, cls.build / 'Firm_MCU/RTE/CMSIS',
                        cls.build / 'Firm_MCU/RTE/_App',
                        cls.build / 'sdk/core', cls.build / 'sdk/stm32',
                        cls.build / 'sdk/rtos/Include',
                        cls.build / 'sdk/rtos/RTX/Include', cls.sdk]

    def execute(self, name, fixed, atomic, mutation=None, range_test=False):
        folder = self.target / name
        folder.mkdir()
        for part in ('thread', 'mutex', 'semaphore', 'memory', 'mempool'):
            (folder / ('selected_' + part + '.c')).write_bytes(
                (RTX / ('rtx_' + part + '.c')).read_bytes())
        (folder / 'RTX_Config.h').write_bytes(
            (ROOT / 'Firm_MCU/RTE/CMSIS/RTX_Config.h').read_bytes())
        (folder / 'kernel-initialize.inc').write_text(self.initialize)
        thread = folder / 'selected_thread.c'
        if mutation:
            source = thread.read_text()
            if mutation == 'ignore-fixed-pools':
                old = 'if ((OS_THREAD_OBJ_MEM != 0) && (osRtxInfo.mpi.thread != NULL)) {'
                self.assertIn(old, source)
                changed = source.replace(old, 'if (0) {', 1)
            elif mutation == 'leak-failed-tcb':
                start = source.index('    if (stack_mem == NULL) {')
                end = source.index('\n#if (DOMAIN_NS == 1)', start)
                part = source[start:end]
                old = '(void)osRtxMemoryPoolFree(osRtxInfo.mpi.thread, thread);'
                self.assertEqual(part.count(old), 1)
                changed = source[:start] + part.replace(old, '(void)0;') + source[end:]
            elif mutation == 'wrong-stack-owner':
                old = '(void)osRtxMemoryPoolFree(osRtxInfo.mpi.stack, thread->stack_mem);'
                self.assertEqual(source.count(old), 2)
                changed = source.replace(old,
                    '(void)osRtxMemoryFree(osRtxInfo.mem.stack, thread->stack_mem);')
            else:
                self.fail('unknown negative control')
            thread.write_text(changed)
        common = ['-mcpu=cortex-m7', '-mthumb', '-mfpu=fpv5-d16',
                  '-mfloat-abi=softfp', '-DSTM32H750xx', '-Os',
                  '-ffunction-sections', '-fdata-sections', '-fno-strict-aliasing',
                  '-std=gnu11',
                  '-Wall', '-Wextra', '-Werror', '-Wno-unused-function',
                  '-DEXCLUSIVE_ACCESS=' + str(atomic),
                  '-DTEST_FIXED_POOLS=' + str(fixed),
                  '-DTEST_ALLOCATION_RANGE=' + str(int(range_test)),
                  '-DOS_OBJ_MEM_USAGE=1']
        if fixed:
            common += ['-DOS_THREAD_OBJ_MEM=1', '-DOS_THREAD_DEF_STACK_NUM=2',
                       '-DOS_MUTEX_OBJ_MEM=1', '-DOS_SEMAPHORE_OBJ_MEM=1']
        includes = [folder, *self.includes[1:]]
        command = [self.cc, *common,
                   *(flag for path in includes for flag in ('-I', str(path))),
                   str(ROOT / 'tests/rtx_allocation.c'), str(self.sdk / 'rtx_evr.c'),
                   '-nostartfiles', '-Wl,--gc-sections',
                   '-T', str(ROOT / 'tests/rtx-allocation.ld'),
                   '-lc', '-lgcc', '-o', str(folder / 'fixture.elf')]
        (folder / 'compile-command.json').write_text(json.dumps(command, indent=2) + '\n')
        compile_result = subprocess.run(command, capture_output=True, text=True, timeout=90)
        (folder / 'compile.log').write_text(compile_result.stdout + compile_result.stderr)
        self.assertEqual(compile_result.returncode, 0, compile_result.stderr)
        command = [self.qemu, '-M', 'mps2-an500', '-nographic', '-monitor', 'none',
                   '-serial', 'none', '-semihosting-config', 'enable=on,target=native',
                   '-kernel', str(folder / 'fixture.elf')]
        (folder / 'run-command.json').write_text(json.dumps(command, indent=2) + '\n')
        run = subprocess.run(command, capture_output=True, text=True, timeout=30)
        output = run.stdout + run.stderr
        (folder / 'run.log').write_text(output)
        if mutation:
            self.assertEqual(run.returncode, 1, output)
            self.assertRegex(output, r'^FAIL line=0x[0-9a-f]+\n$')
        else:
            self.assertEqual(run.returncode, 0, output)
            match = re.fullmatch(
                r'PASS cases=(0x[0-9a-f]+) assertions=(0x[0-9a-f]+) '
                r'trace=(0x[0-9a-f]+) init=(0x[0-9a-f]+) '
                r'failed_allocs=(0x[0-9a-f]+) frees=(0x[0-9a-f]+)\n', output)
            self.assertIsNotNone(match, output)
            self.assertEqual(int(match[1], 16), 409 if range_test else (74 if fixed else 69))
        return output

    def test_selected_common_and_optional_fixed_pool_lifetimes(self):
        for fixed in (0, 1):
            outputs = []
            for atomic in (0, 1):
                with self.subTest(fixed=fixed, atomic=atomic):
                    outputs.append(self.execute(f'fixed{fixed}-atomic{atomic}', fixed, atomic))
            self.assertEqual(outputs[0], outputs[1])

    def test_fixed_pool_negative_controls(self):
        for mutation in ('ignore-fixed-pools', 'leak-failed-tcb', 'wrong-stack-owner'):
            with self.subTest(mutation=mutation):
                self.execute(mutation, 1, 1, mutation=mutation)

    def test_allocation_range_and_thread_cleanup(self):
        outputs = []
        for fixed in (0, 1):
            with self.subTest(fixed=fixed):
                outputs.append(self.execute(f'range-fixed{fixed}', fixed, 1, range_test=True))
        self.assertEqual(outputs[0], outputs[1])


if __name__ == '__main__':
    unittest.main()
