"""Run timed-out request interleavings through current drive and worker code."""
# Adapted from private paps-g c6dc9847, with the current public pause helper.
import os
from pathlib import Path
import shlex
import subprocess
import tempfile
import unittest

import test_cdc_drive as drive


class CDPausePublicationTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        drive.CDDriveTests.setUpClass()
        target=drive.CDDriveTests.target
        cls.target=Path(tempfile.mkdtemp(prefix='publication-',dir=target.parent))
        harness=(drive.ROOT/'tests/cdc_drive.c').read_bytes()
        (cls.target/'drive-harness.inc').write_bytes(harness[:harness.index(b'int main(')])
        worker=(target/'pause-worker.inc').read_bytes()
        signature=b'static int acknowledge_drive_request(void)\n{\n'
        assert worker.count(signature)==1
        worker=worker.replace(signature,signature+b'    publication_boundary(1);\n')
        old=b'cdb.play_type = 0;'
        assert worker.count(old)==1
        worker=worker.replace(old,old+b' publication_boundary(2);')
        (cls.target/'pause-worker.inc').write_bytes(worker)
        cls.binary=cls.target/'pause-publication'
        flags=(['-O1','-fsanitize=thread','-fno-omit-frame-pointer']
               if os.environ.get('SAROO_CDC_PAUSE_TSAN')=='1' else
               ['-O2'] if os.environ.get('SAROO_CDC_PROFILE')=='release' else
               ['-O1','-fsanitize=address,undefined','-fno-omit-frame-pointer'])
        command=[*shlex.split(os.environ.get('CC','cc')),'-std=gnu11','-g',
                 '-Wall','-Wextra','-Werror','-Wno-unused-variable',
                 '-Wno-unused-function','-Wno-unused-label','-pthread',
                 *flags,'-I',str(cls.target),'-I',str(target),
                 '-I',str(drive.ROOT/'Firm_MCU/FatFS'),'-I',str(drive.ROOT/'tests'),
                 str(drive.ROOT/'tests/cdc_pause_publication.c'),
                 '-I',str(drive.OVERLAY.parent),str(drive.OVERLAY),
                 '-o',str(cls.binary)]
        compile=subprocess.run(command,capture_output=True,text=True,timeout=60)
        (cls.target/'compile.log').write_text(compile.stdout+compile.stderr)
        if compile.returncode:raise RuntimeError(compile.stderr)

    def case(self,number):
        run=subprocess.run([str(self.binary),str(number)],capture_output=True,
                           text=True,timeout=30,
                           env={**os.environ,'UBSAN_OPTIONS':'halt_on_error=1',
                                'TSAN_OPTIONS':'halt_on_error=1'})
        self.assertEqual(run.returncode,0,run.stdout+run.stderr)
        self.assertIn('pass:',run.stdout)

    def test_six_replaced_timed_out_requests_use_current_pause_decision(self):self.case(0)
    def test_twenty_four_idle_publication_and_late_ack_sequences(self):self.case(1)


if __name__=='__main__':unittest.main()
