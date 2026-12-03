"""Bounded optional checksum on the actual backup block-access source.

Adapted from paps-g private commit 3cf8b2c3 (SSR-062).  The public test
extracts direct source, with host storage/ownership facades in the C fixture.
"""

import os
from pathlib import Path
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "Firm_Saturn/game_save.c"


class MenuBackupChecksumTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        data = SOURCE.read_bytes()
        seams = (
            (b"static int get_next_block(", b"static void mbuf_mark("),
            (b"#ifdef BUP_CHECK\nstatic int chksum(",
             b"#ifdef SAROO_NATIVE_INTERNAL_BACKUP\n/* Device 0 keeps"),
            (b"static int access_data(", b"static int find_save_kind("),
        )
        bodies = []
        for start, end in seams:
            if data.count(start) != 1 or data.count(end) != 1:
                raise AssertionError("backup source seam changed")
            begin = data.index(start)
            bodies.append(data[begin:data.index(end, begin)])
        cls.work = tempfile.TemporaryDirectory(prefix="saroo-backup-checksum-")
        cls.addClassCleanup(cls.work.cleanup)
        target = Path(cls.work.name)
        (target / "checksum-actual.inc").write_bytes(b"\n".join(bodies))
        cls.binaries = {}
        for enabled in (False, True):
            binary = target / ("check-on" if enabled else "check-off")
            command = [os.environ.get("CC", "cc"), "-std=gnu11", "-O1", "-g",
                       "-Wall", "-Wextra", "-Wno-unused-function",
                       "-fsanitize=address,undefined", "-fno-omit-frame-pointer",
                       "-DSAROO_NATIVE_INTERNAL_BACKUP", "-DSAROO_SAVE_GENERATION",
                       "-I" + str(target)]
            if enabled:
                command.append("-DBUP_CHECK")
            command += [str(ROOT / "tests/menu_backup_checksum.c"), "-o", str(binary)]
            result = subprocess.run(command, capture_output=True, timeout=60)
            if result.returncode:
                raise AssertionError(result.stdout + result.stderr)
            cls.binaries[enabled] = binary

    def invoke(self, enabled, *args):
        result = subprocess.run([str(self.binaries[enabled]), *map(str, args)],
                                capture_output=True, timeout=20,
                                env={**os.environ, "UBSAN_OPTIONS": "halt_on_error=1",
                                     "ASAN_OPTIONS": "detect_leaks=0"})
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_exact_extents_and_unaligned_read_write(self):
        for enabled in (False, True):
            for extent in (0, 1, 960, 961, 962, 1024, 1025, 1026):
                for kind in (0, 2):
                    for shift in (0, 1):
                        with self.subTest(enabled=enabled, extent=extent,
                                          kind=kind, shift=shift):
                            self.invoke(enabled, extent, kind, shift)

    def test_big_endian_word_sum_with_odd_tail(self):
        self.invoke(True, "vectors")


if __name__ == "__main__":
    unittest.main()
