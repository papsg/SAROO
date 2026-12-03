"""Join actual sector input, reader completion, and worker error exit."""
# Adapted from paps-g c3bfa9ef; selected public source, no device operation.
import os
from pathlib import Path
import re
import shlex
import subprocess
import tempfile
import unittest

from test_cdc_sector_input import ROOT, reader_source


def function(raw, signature):
    start = raw.index(signature)
    return raw[start:raw.index(b'\n}', start) + 2] + b'\n'


class CDInputPreemptionTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        source = ROOT / 'Firm_MCU/Saturn'
        main = (source / 'saturn_main.c').read_bytes()
        cdc = (source / 'saturn_cdc.c').read_bytes()
        header = (source / 'cdc.h').read_bytes()
        original = (ROOT / 'tests/cdc_sector_input.c').read_bytes()
        harness = original[:original.index(b'static void seek_errors(')]
        old = (b'static inline __attribute__((unused)) int disable_irq(void) { return 0; }\n'
               b'static inline __attribute__((unused)) void restore_irq(int key) { assert(!key); }')
        new = (b'static int irq_depth;\nstatic void (*irq_restore_hook)(void);\n'
               b'static int disable_irq(void) { return irq_depth++; }\n'
               b'static void restore_irq(int key) {\n'
               b'    assert(irq_depth==key+1); irq_depth=key;\n'
               b'    if (!key && irq_restore_hook) {\n'
               b'        void (*hook)(void)=irq_restore_hook; irq_restore_hook=NULL; hook();\n'
               b'    }\n}\n')
        assert harness.count(old) == 1
        harness = harness.replace(old, new)
        finish = function(cdc, b'void invalidate_directory(') + function(cdc, b'int finish_read(')
        finish, count = re.subn(rb'\bHIRQ\s*=\s*HIRQ_EFLS;',
                                 b'failure_event(HIRQ_EFLS);', finish)
        assert count == 1
        start = main.index(b'_read_error:\n')
        error_exit = main[start:main.index(b'_delay_error:', start)]
        assert error_exit.count(b'finish_read(0);') == 1
        build = ROOT / 'tests/build/cdc-input-preemption'
        build.mkdir(parents=True, exist_ok=True)
        cls.target = Path(tempfile.mkdtemp(prefix='case-', dir=build))
        for name, data in {
            'sector-harness.inc': harness,
            'sector-input.inc': reader_source(main),
            'types.h': header[header.index(b'#define REG8('):header.index(b'extern CDBLOCK cdb;')],
            'log-play-end.inc': function(main, b'static __attribute__((noinline)) void log_play_end('),
            'finish-read.inc': finish,
            'read-error-exit.inc': error_exit,
        }.items():
            (cls.target / name).write_bytes(data)
        cls.binary = cls.target / 'input-preemption'
        flags = ['-O2'] if os.environ.get('SAROO_CDC_PROFILE') == 'release' else [
            '-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer']
        command = [*shlex.split(os.environ.get('CC', 'cc')), '-std=gnu11', '-g',
                   '-Wall', '-Wextra', '-Werror', '-Wno-unused-function',
                   '-Wno-unused-variable', '-Wno-unused-label', '-Wno-sign-compare',
                   *flags, '-I', str(cls.target), '-I', str(ROOT / 'tests'),
                   '-I', str(ROOT / 'Firm_MCU/FatFS'),
                   str(ROOT / 'tests/cdc_input_preemption.c'), '-o', str(cls.binary)]
        result = subprocess.run(command, capture_output=True, text=True, timeout=60)
        (cls.target / 'compile.log').write_text(result.stdout + result.stderr)
        if result.returncode:
            raise RuntimeError(result.stderr)

    def case(self, preempt):
        run = subprocess.run([str(self.binary), str(preempt)], capture_output=True,
                             text=True, timeout=30,
                             env={**os.environ, 'UBSAN_OPTIONS': 'halt_on_error=1'})
        self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
        self.assertIn('pass: 15', run.stdout)

    def test_failed_inputs_retire_once_before_any_new_reader(self):
        self.case(0)

    def test_completion_preemption_preserves_the_new_reader(self):
        self.case(1)


if __name__ == '__main__':
    unittest.main()
