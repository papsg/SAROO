"""Verify file growth and recovery with actual public FatFs and synthetic media."""
# Adapted from paps-g 2d8ba306.
import hashlib
import os
from pathlib import Path
import re
import subprocess
import tempfile
import unittest

import test_fatfs_seek as support


class FatFsGrowthTests(unittest.TestCase):
    fixture_name = 'fatfs-growth'
    fixture_sources = ('fatfs_growth.c', 'test_fatfs_growth.py', *support.FatFsSeekTests.fixture_sources)
    setUpClass = classmethod(support.FatFsSeekTests.setUpClass.__func__)
    tearDownClass = classmethod(support.FatFsSeekTests.tearDownClass.__func__)

    def case(self, filesystem, layout, operation, fault='read', ordinal=0, close=0, fats=1,
             binary=None, expect_prefix_failure=False):
        args = list(map(str, (filesystem, layout, operation, fault, ordinal,
                              close, int(fault == 'write'), fats)))
        with tempfile.TemporaryDirectory(dir=self.target) as temporary:
            image = Path(temporary) / 'card.img'
            with image.open('wb') as stream:
                stream.truncate({'fat12': 1, 'fat16': 16}.get(filesystem, 64) * 1024**2)
            run = subprocess.run([binary or self.binary, image, *args], capture_output=True, text=True,
                                 timeout=45, env={**os.environ, 'UBSAN_OPTIONS': 'halt_on_error=1'})
        self.results.append(dict(args=args, status=run.returncode, out=run.stdout, err=run.stderr))
        if expect_prefix_failure:
            self.assertNotEqual(run.returncode, 0, run.stdout + run.stderr)
            self.assertIn('unpublished accepted seek extent:', run.stderr)
            return run
        self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
        operations = re.search(r'phase=\d+ reads=(\d+) writes=(\d+) syncs=(\d+)', run.stdout)
        recovery = re.search(r'close_reads=(\d+) close_writes=(\d+) close_syncs=(\d+)', run.stdout)
        self.assertIsNotNone(operations)
        self.assertIsNotNone(recovery)
        return tuple(map(int, operations.groups())), tuple(map(int, recovery.groups()))

    def sweep(self, filesystem, layout, operation, fats=1):
        counts, close_counts = self.case(filesystem, layout, operation, fats=fats)
        for index, fault in enumerate(('read', 'write', 'sync')):
            for ordinal in range(1, counts[index]+1):
                with self.subTest(filesystem=filesystem, layout=layout, operation=operation,
                                  fault=fault, ordinal=ordinal):
                    _, recovery = self.case(filesystem, layout, operation, fault, ordinal, fats=fats)
                for close in range(1, recovery[index]+1):
                    with self.subTest(filesystem=filesystem, layout=layout, operation=operation,
                                      fault=fault, ordinal=ordinal, close=close):
                        self.case(filesystem, layout, operation, fault, ordinal, close, fats)
        for close in range(1, close_counts[2]+1):
            self.case(filesystem, layout, operation, 'sync', close=close, fats=fats)

    def test_original_lost_allocation_witnesses(self):
        for fs, layout, failure, ordinal in (
                ('fat32', 'fragmented', 'read', 2),
                ('exfat', 'contiguous', 'write', 1)):
            with self.subTest(fs=fs, layout=layout, fault='none'):
                self.case(fs, layout, 'write')
            with self.subTest(fs=fs, layout=layout):
                self.case(fs, layout, 'write', failure, ordinal)

    def test_fragmented_write_growth(self):
        for fs in ('fat12', 'fat16', 'fat32', 'exfat'):
            self.sweep(fs, 'fragmented', 'write')

    def test_contiguous_exfat_payload_failure(self):
        for layout in ('contiguous', 'initial', 'prefix'):
            self.sweep('exfat', layout, 'write')

    def test_seek_growth_and_fat12_split_entries(self):
        self.sweep('exfat', 'fragmented', 'seek')
        self.sweep('fat12', 'split-new', 'seek')
        self.sweep('fat12', 'split-tail', 'write')
        self.sweep('fat12', 'initial-split', 'write')

    def test_mirrored_fat_recovery(self):
        self.sweep('fat32', 'fragmented', 'write', fats=2)


class Fat32AppGrowthTests(unittest.TestCase):
    generic_formats = False
    fixture_name = 'fat32-app-growth'
    fixture_sources = FatFsGrowthTests.fixture_sources
    setUpClass = classmethod(support.FatFsSeekTests.setUpClass.__func__)
    tearDownClass = classmethod(support.FatFsSeekTests.tearDownClass.__func__)
    case = FatFsGrowthTests.case
    sweep = FatFsGrowthTests.sweep

    def test_fragmented_seek_read_fault_keeps_completed_prefix(self):
        # Adapted from paps-g 495794eb: the third read faults after one
        # additional cluster is linked. Its accepted extent must survive close.
        _, healthy_close = self.case('fat32', 'fragmented', 'seek')
        self.assertIn('accepted_end=2048', self.results[-1]['out'])
        self.assertGreater(healthy_close[1], 0)
        self.assertGreater(healthy_close[2], 0)
        _, fault_close = self.case('fat32', 'fragmented', 'seek', 'read', 3)
        selected = self.results[-1]['out']
        self.assertIn('size=1536', selected)
        self.assertIn('accepted_end=1536', selected)
        self.assertIn('added=1 removed=0 orphaned=0', selected)
        self.assertGreater(fault_close[1], 0)
        self.assertGreater(fault_close[2], 0)

        # Disable only the intermediate file-size update in a copied source.
        # The other public recovery code stays selected for the inverse run.
        source = (self.target / 'FatFS/ff.c').read_bytes()
        guard = (b'if (fp->fptr > fp->obj.objsize) {\t'
                 b'/* Preserve accepted growth if the next allocation fails. */')
        self.assertEqual(source.count(guard), 1)
        altered = source.replace(guard, guard.replace(b'if (fp->fptr > fp->obj.objsize)',
                                                      b'if (0)'), 1)
        inverse_source = self.target / 'ff-without-seek-prefix.c'
        inverse_source.write_bytes(altered)
        inverse_binary = self.target / 'fat32-growth-without-seek-prefix'
        flags = ['-O2'] if os.environ.get('SAROO_FIRMWARE_SAVE_PROFILE') == 'release' else [
            '-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer']
        command = [os.environ.get('CC', 'cc'), '-std=gnu11', '-g', *flags, '-pthread',
                   '-I', str(self.target), '-I', str(self.target / 'FatFS'),
                   str(self.target / 'fatfs_growth.c'), str(inverse_source),
                   str(self.target / 'FatFS/ffunicode.c'), '-o', str(inverse_binary)]
        compiled = subprocess.run(command, capture_output=True, timeout=60)
        (self.target / 'inverse-compile.log').write_bytes(compiled.stdout + compiled.stderr)
        self.assertEqual(compiled.returncode, 0, compiled.stdout + compiled.stderr)
        self.results.append(dict(control='intermediate seek publication disabled',
            source_sha256=hashlib.sha256(altered).hexdigest(), command=command))
        inverse = self.case('fat32', 'fragmented', 'seek', 'read', 3,
                            binary=inverse_binary, expect_prefix_failure=True)
        self.assertIn('accepted_end=1536', inverse.stdout)
        self.assertIn('size=1024 end=1536', inverse.stderr)
        self.assertIn('close_reads=0 close_writes=0 close_syncs=0', inverse.stdout)

    def test_fragmented_write_rollback_and_repeated_failures(self):
        for copies in (1, 2):
            self.case('fat32', 'fragmented', 'write', 'read', 2, fats=copies)
            self.sweep('fat32', 'fragmented', 'write', fats=copies)

    def test_seek_prefix_survives_a_later_failed_allocation(self):
        for copies in (1, 2):
            self.sweep('fat32', 'prefix', 'seek', fats=copies)
