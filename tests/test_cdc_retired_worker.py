"""Exercise queued wakes and final-reader command preemption."""
# Adapted from private paps-g 218dcb45 against current public source.
import os
from pathlib import Path
import shlex
import subprocess
import tempfile
import unittest

import test_cdc_drive as drive


def function(raw, signature):
    start=raw.index(signature)
    return raw[start:raw.index(b'\n}',start)+2]+b'\n'


class CDRetiredWorkerTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        drive.CDDriveTests.setUpClass()
        source=drive.ROOT/'Firm_MCU/Saturn'
        main=(source/'saturn_main.c').read_bytes()
        target=drive.CDDriveTests.target
        cls.target=Path(tempfile.mkdtemp(prefix='retired-',dir=target.parent))
        harness=(drive.ROOT/'tests/cdc_drive.c').read_bytes()
        (cls.target/'drive-harness.inc').write_bytes(harness[:harness.index(b'int main(')])
        (cls.target/'sector-input.inc').write_bytes(function(main,b'int get_sector('))
        start=main.index(b'        /* A queued wake can outlive its reader.')
        end=main.index(b'\n\t\tif(cdb.play_type!=PLAYTYPE_FILE',start)
        startup=main[start:end]
        start=main.index(b'_play_end:\n')
        end=main.index(b'\n_idle_wait:',start)
        terminal=main[start:end]
        old=b'cdb.play_type = 0;'
        assert terminal.count(old)==1
        terminal=terminal.replace(old,b'cdb.play_type = 0; completion_yield();')
        worker=(b'static int retired_worker_step(int finish) {\n'
                b'if (finish) goto _play_end;\n'+startup+b'\nreturn 1;\n'+terminal+
                b'\n_idle_wait: idle_logs++; goto _restart_wait;\n'
                b'_restart_wait: return 0;\n_restart_nowait: return 2;\n'
                b'_play_checkpoint: abort();\n_read_error: abort();\n'
                b'_scan_reader: abort();\n_delay_error: abort();\n}\n')
        (cls.target/'retired-worker.inc').write_bytes(worker)
        cls.binary=cls.target/'retired-worker'
        flags=['-O2'] if os.environ.get('SAROO_CDC_PROFILE')=='release' else [
            '-O1','-fsanitize=address,undefined','-fno-omit-frame-pointer']
        command=[*shlex.split(os.environ.get('CC','cc')),'-std=gnu11','-g',
                 '-Wall','-Wextra','-Werror','-Wno-unused-variable',
                 '-Wno-unused-function','-Wno-unused-label','-Wno-sign-compare',
                 *flags,'-I',str(cls.target),'-I',str(target),
                 '-I',str(drive.ROOT/'Firm_MCU/FatFS'),'-I',str(drive.ROOT/'tests'),
                 str(drive.ROOT/'tests/cdc_retired_worker.c'),
                 '-I',str(drive.OVERLAY.parent),str(drive.OVERLAY),
                 '-o',str(cls.binary)]
        result=subprocess.run(command,capture_output=True,text=True,timeout=60)
        (cls.target/'compile.log').write_text(result.stdout+result.stderr)
        if result.returncode: raise RuntimeError(result.stderr)

    def case(self,number):
        run=subprocess.run([str(self.binary),str(number)],capture_output=True,
                           text=True,timeout=30,
                           env={**os.environ,'UBSAN_OPTIONS':'halt_on_error=1'})
        self.assertEqual(run.returncode,0,run.stdout+run.stderr)
        self.assertIn('pass:',run.stdout)

    def test_twelve_queued_pause_wakes_preserve_settled_state(self):self.case(0)
    def test_all_idle_statuses_preserve_state_and_next_play_starts(self):self.case(1)
    def test_four_final_reader_preemptions_preserve_new_command(self):self.case(2)


if __name__=='__main__':unittest.main()
