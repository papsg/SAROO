"""Actual shared-memory commands on public FatFs with sparse synthetic media."""
# Adapted from paps-g 52ba5498. No private preparer or runtime diagnostics.
import hashlib
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import tempfile
import unittest
from mcu_save_support import make_fat32
from file_buffer_source import transfer_buffer_source

ROOT = Path(__file__).resolve().parents[1]


def protocol_definitions(header):
    return b'\n'.join(re.findall(rb'^#define (?:SSCMD_\w+|(?:SAVE|FILE|MENU)_ACK_VERSION|ARCHIVE_IO_VERSION|BIN_DIRECTORY_VERSION)\s+\S+',
                                 header, re.M)) + b'\n'


def command_dispatch(raw):
    if b'switch(save_cmd){' in raw:
        start = raw.index(b'u32 save_cmd = ')
        end = raw.index(b'switch(save_cmd){', start) + len(b'switch(save_cmd){')
        return raw[start:end]
    return b'switch(cmd) {'


def extract_command_source(raw):
    helper=b''
    if b'int ss_file_transfer(' in raw:
        start=raw.rfind(b'\n',0,raw.index(b'int ss_file_transfer('))+1
        helper=raw[start:raw.index(b'\n}',start)+2]+b'\n'
    start=raw.index(b'\tcase SSCMD_FILERD:')
    cases=raw[start:raw.index(b'\tcase SSCMD_SSAVE:',start)]
    if b'goto save_reply;' in cases:
        reply = raw.index(b'    save_reply:', start)
        cases += raw[reply:raw.index(b'\tcase SSCMD_STARTUP:', reply)]
    locals_ = b'u32 cmd = SS_CMD; ' + (b'int retv; ' if helper else b'')
    code = (helper + b'\nstatic void command(void) { ' + locals_
            + command_dispatch(raw) + b'\n' + cases + b'\n} }\n')
    code,replacements=re.subn(rb'\(u8\s*\*\)\s*\(\(baddr\s*&\s*0x00ffffff\)\s*\|\s*0x61000000\)',b'(test_shared+(baddr & 0x00ffffff))',code)
    assert replacements==(0 if b'file_buffer_io(' in helper else 1 if helper else 2)
    return code


class FileTransferTests(unittest.TestCase):
    generic_formats = False
    @classmethod
    def setUpClass(cls):
        source = Path(os.environ.get('SAROO_FILE_TRANSFER_SOURCE', ROOT/'Firm_MCU/Saturn/saturn_main.c'))
        raw = source.read_bytes()
        build=ROOT/'tests/build/file-transfer'; build.mkdir(parents=True,exist_ok=True)
        cls.target=Path(tempfile.mkdtemp(prefix='case-',dir=build)); cls.results=[]
        (cls.target/'file-transfer.inc').write_bytes(extract_command_source(raw))
        c_source = getattr(cls, 'c_source', 'file_transfer.c')
        if c_source != 'file_transfer.c':
            publish = re.search(rb'^[ \t]*\*\(u32\*\)\(SYSINFO_ADDR\+0x18\) = ARCHIVE_IO_VERSION;', raw, re.M)
            (cls.target/'archive-publish.inc').write_bytes(publish[0] if publish else b'')
        header=(ROOT/'Firm_MCU/Saturn/cdc.h').read_bytes()
        addresses=dict(re.findall(rb'#define\s+(TMPBUFF_ADDR|FIRM_ADDR)\s+(0x[0-9a-fA-F]+)',header))
        assert addresses=={b'TMPBUFF_ADDR':b'0x610c7000',b'FIRM_ADDR':b'0x61000000'}
        (cls.target/'log.inc').write_bytes(b'\n'.join(line for line in header.splitlines()
            if line.startswith((b'#define _INFO ', b'#define SSLOG('))) + b'\n'
            + protocol_definitions(header))
        cls.tags = (0, 32) if b'= FILE_ACK_VERSION;' in raw else (0,)
        module = (ROOT/'Firm_MCU/Saturn/saturn_utils.c').read_bytes()
        (cls.target/'file-buffer.inc').write_bytes(transfer_buffer_source(raw, module))
        inputs={'Saturn/saturn_main.c':raw,'Saturn/cdc.h':header,'Saturn/saturn_utils.c':module}
        fatfs=cls.target/'FatFS';fatfs.mkdir()
        for name in ('ff.c','ff.h','ffconf.h','ffunicode.c','diskio.h'):
            blob=(ROOT/'Firm_MCU/FatFS'/name).read_bytes();(fatfs/name).write_bytes(blob);inputs['FatFS/'+name]=blob
        fixture_sources = ['file_transfer.c', 'test_file_transfer.py', 'mcu_save_support.py',
                           'file_buffer_source.py']
        if c_source != 'file_transfer.c':
            fixture_sources += [c_source, 'test_save_owner_protocol.py']
        for name in fixture_sources:
            blob=(ROOT/'tests'/name).read_bytes();(cls.target/name).write_bytes(blob);inputs['tests/'+name]=blob
        for name,blob in inputs.items():
            target=cls.target/'inputs'/name;target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(blob)
        (cls.target/'inputs.json').write_text(json.dumps({n:hashlib.sha256(b).hexdigest() for n,b in inputs.items()},indent=2)+'\n')
        flags=['-O2'] if os.environ.get('SAROO_FILE_PROFILE')=='release' else ['-O1','-fsanitize=address,undefined','-fno-omit-frame-pointer']
        if getattr(cls, 'generic_formats', False):
            flags.append('-DSAROO_FAT32_ONLY=0')
        cls.binary=cls.target/'file-transfer'
        args=[*shlex.split(os.environ.get('CC','cc')),'-std=gnu11','-g','-Wall','-Wextra','-Werror','-pthread',*flags,'-I',str(cls.target),'-I',str(fatfs),str(cls.target/c_source),str(fatfs/'ff.c'),str(fatfs/'ffunicode.c'),'-o',str(cls.binary)]
        result=subprocess.run(args,capture_output=True,timeout=60)
        (cls.target/'compile.log').write_bytes(result.stdout+result.stderr)
        (cls.target/'command.json').write_text(json.dumps(args,indent=2)+'\n');result.check_returncode()

    @classmethod
    def tearDownClass(cls):
        (cls.target/'results.json').write_text(json.dumps(cls.results,indent=2)+'\n')

    def invoke(self, mode, fault='none', logging=True):
        for tag in self.tags:
            with self.subTest(tag=tag), tempfile.TemporaryDirectory(dir=self.target) as tmp:
                card = Path(tmp)/'card.img'
                make_fat32(card)
                result = subprocess.run([str(self.binary), str(card), mode, fault,
                                         str(int(logging)), str(tag)], capture_output=True, timeout=20,
                                        env={**os.environ, 'UBSAN_OPTIONS': 'halt_on_error=1'})
                self.results.append(dict(mode=mode, fault=fault, logging=logging, tag=tag,
                                         returncode=result.returncode,
                                         stdout=result.stdout.decode(errors='replace'),
                                         stderr=result.stderr.decode(errors='replace')))
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertIn(b'pass', result.stdout)

    def test_bounds_reject_before_open_and_preserve_targets(self):
        for mode in ('read-cross-window','write-cross-window','read-wrap-size','write-wrap-size',
                     'read-request','write-request','read-request-last','write-zero-request',
                     'read-cross-request','write-cross-request','read-name-no-nul','write-name-no-nul'):
            with self.subTest(mode=mode):self.invoke('bounds-'+mode)

    def test_exact_request_window_and_name_boundaries_remain_valid(self):
        for mode in ('read-before-request','write-before-request','read-bounce','write-bounce',
                     'read-end-exact','write-end-exact','read-name-limit','write-name-limit'):
            with self.subTest(mode=mode):self.invoke('bounds-'+mode)

    def test_whole_file_extents_remain_wide_until_checked(self):
        extremes = ('whole-wide-wrap', 'whole-wide-zero') if self.generic_formats else (
            'whole-uint32-max', 'whole-uint32-high')
        for mode in ('whole-cross-window', 'whole-cross-request', *extremes,
                     'whole-end-exact', 'whole-tail', 'whole-eof', 'whole-beyond'):
            with self.subTest(mode=mode):self.invoke('bounds-'+mode)

    def test_reads_preserve_whole_file_eof_and_partial_count_semantics(self):
        for mode in ('read','read-whole','read-eof','read-beyond','read-empty'):
            with self.subTest(mode=mode):self.invoke(mode)
        self.invoke('read','short')

    def test_writes_preserve_overwrite_create_extend_and_zero_length_semantics(self):
        for mode in ('write','write-create','write-negative','write-extend','write-zero'):
            with self.subTest(mode=mode):self.invoke(mode)
        self.invoke('write','short')

    def test_open_failure_clears_count_without_seek_transfer_or_close(self):
        for mode in ('read','write'):
            with self.subTest(mode=mode):self.invoke(mode,'open')

    def test_seek_errors_stop_data_transfer_and_close_once(self):
        for mode in ('read','write'):
            for fault in ('seek','seek-close','disk-seek'):
                with self.subTest(mode=mode,fault=fault):self.invoke(mode,fault)
        self.invoke('write','short-seek')

    def test_real_allocation_exhaustion_cannot_write_at_clipped_offset(self):
        self.invoke('write-extend','full-seek')

    def test_transfer_errors_keep_partial_counts_and_first_error(self):
        for mode in ('read','write'):
            for fault in ('transfer','partial-error','transfer-close'):
                with self.subTest(mode=mode,fault=fault):self.invoke(mode,fault)

    def test_close_failure_reaches_the_saturn_command_result(self):
        for mode in ('read','write'):
            with self.subTest(mode=mode):self.invoke(mode,'close')

    def test_real_disk_write_failure_during_close_is_not_success(self):
        self.invoke('write','disk-close')

    def test_existing_log_mask_and_text_remain(self):
        self.invoke('read',logging=False);self.invoke('write',logging=False)


class GenericFileExtentTests(unittest.TestCase):
    generic_formats = True
    setUpClass = classmethod(FileTransferTests.setUpClass.__func__)
    tearDownClass = classmethod(FileTransferTests.tearDownClass.__func__)
    invoke = FileTransferTests.invoke

    def test_64_bit_file_sizes_are_checked_before_narrowing(self):
        for mode in ('whole-wide-wrap', 'whole-wide-zero'):
            self.invoke('bounds-' + mode)


if __name__=='__main__':unittest.main()
