"""Fresh-process ordered-sector cuts through selected FAT32 and SJR1 sources.

Adapted from paps-g 6ff1e686 and d4847f56. Host files model whole-sector
durability only; they do not model controller caches or torn writes.
"""

import ctypes
import errno
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest

from mcu_save_support import make_fat32


ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "tests/build/save-journal-sectorcuts"


def copy_card(source, target):
    """Use a same-volume copy on write clone when the host supports it."""
    if target.exists():
        target.unlink()
    if os.uname().sysname == "Darwin":
        library = ctypes.CDLL(None, use_errno=True)
        clone = library.clonefile
        clone.argtypes = [ctypes.c_char_p, ctypes.c_char_p, ctypes.c_int]
        clone.restype = ctypes.c_int
        if clone(os.fsencode(source), os.fsencode(target), 0) == 0:
            return
        error = ctypes.get_errno()
        if error not in (errno.EXDEV, errno.ENOTSUP, errno.EINVAL):
            raise OSError(error, os.strerror(error))
    shutil.copyfile(source, target)


class SaveJournalSectorCutTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        BUILD.mkdir(parents=True, exist_ok=True)
        cls.work = tempfile.TemporaryDirectory(prefix="case-", dir=BUILD)
        cls.addClassCleanup(cls.work.cleanup)
        target = Path(cls.work.name)
        fatfs = target / "FatFS"
        fatfs.mkdir()
        for name in ("ff.c", "ff.h", "ffconf.h", "ffunicode.c", "diskio.h"):
            shutil.copyfile(ROOT / "Firm_MCU/FatFS" / name, fatfs / name)
        (target / "main.h").write_text(
            "typedef unsigned int u32; typedef unsigned char u8;\n")
        shutil.copyfile(ROOT / "Firm_Saturn/crc32.c", target / "crc32.c")
        profile = os.environ.get("SAROO_SAVE_SECTORCUT_PROFILE", "sanitizer")
        if profile not in ("sanitizer", "release"):
            raise ValueError("unknown profile")
        flags = (["-O1", "-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
                 if profile == "sanitizer" else ["-O2"])
        cls.binary = target / "test"
        command = [*shlex.split(os.environ.get("CC", "cc")), "-std=gnu11", "-g",
                   "-pthread", *flags, "-I", str(target), "-I", str(fatfs),
                   "-I", str(ROOT / "Firm_Saturn"),
                   str(ROOT / "tests/save_journal_sectorcuts.c"),
                   str(ROOT / "Firm_Saturn/save_journal.c"), str(target / "crc32.c"),
                   str(fatfs / "ff.c"), str(fatfs / "ffunicode.c"),
                   "-o", str(cls.binary)]
        result = subprocess.run(command, capture_output=True, timeout=60)
        (BUILD / f"{profile}.compile.log").write_bytes(result.stdout + result.stderr)
        if result.returncode:
            raise RuntimeError(result.stderr.decode(errors="replace"))

    def invoke(self, image, mode, device, cut=0):
        result = subprocess.run([str(self.binary), str(image), mode, str(device), str(cut)],
                                capture_output=True, text=True, timeout=45,
                                env={**os.environ, "UBSAN_OPTIONS": "halt_on_error=1",
                                     "ASAN_OPTIONS": "detect_leaks=0"})
        self.assertEqual(result.returncode, 77 if cut else 0,
                         f"{mode=} {device=} {cut=}\n{result.stdout}{result.stderr}")
        return json.loads(result.stdout.splitlines()[0]) if result.stdout else None

    def prepare(self, directory, device):
        base = directory / "base.img"
        make_fat32(base)
        self.invoke(base, "init", device)
        inspection = self.invoke(base, "inspect", device)
        self.assertEqual(inspection, {"old": 1, "new": 0})
        return base

    def cut_points(self, device, trace):
        total = trace["sectors"]
        self.assertGreater(total, 0)
        self.assertEqual(trace["boundaries"][0], 0)
        self.assertEqual(trace["boundaries"][-1], total)
        if device == 0:
            return range(1, total + 1)
        # The large archive is sampled at every I/O transition and on both
        # sides of each 64-sector interior interval. Device 0 is exhaustive.
        points = {1, total}
        for boundary in [*trace["boundaries"], *range(64, total, 64)]:
            points.update(n for n in (boundary - 1, boundary, boundary + 1)
                          if 0 < n <= total)
        self.assertLess(len(points), total)
        return sorted(points)

    def publication_sweep(self, device):
        with tempfile.TemporaryDirectory(prefix="media-", dir=BUILD) as temporary:
            directory = Path(temporary)
            base = self.prepare(directory, device)
            completed = directory / "complete.img"
            copy_card(base, completed)
            trace = self.invoke(completed, "commit", device)
            self.assertEqual(self.invoke(completed, "inspect", device),
                             {"old": 0, "new": 1})
            cut_image = directory / "cut.img"
            cuts = self.cut_points(device, trace)
            for sector in cuts:
                with self.subTest(device=device, phase="publish", cut=sector):
                    copy_card(base, cut_image)
                    self.invoke(cut_image, "commit", device, sector)
                    self.invoke(cut_image, "recover", device)
                    result = self.invoke(cut_image, "inspect", device)
                    self.assertEqual(result["old"] + result["new"], 1)
            print(f"publication device={device}: {len(cuts)} of {trace['sectors']} sectors", flush=True)

    def recovery_sweep(self, device):
        with tempfile.TemporaryDirectory(prefix="media-", dir=BUILD) as temporary:
            directory = Path(temporary)
            base = self.prepare(directory, device)
            parked = directory / "parked.img"
            copy_card(base, parked)
            self.invoke(parked, "park", device)
            completed = directory / "complete.img"
            copy_card(parked, completed)
            trace = self.invoke(completed, "recover", device)
            self.assertEqual(self.invoke(completed, "inspect", device),
                             {"old": 0, "new": 1})
            cut_image = directory / "cut.img"
            cuts = self.cut_points(device, trace)
            for sector in cuts:
                with self.subTest(device=device, phase="recover", cut=sector):
                    copy_card(parked, cut_image)
                    self.invoke(cut_image, "recover", device, sector)
                    self.invoke(cut_image, "recover", device)
                    self.assertEqual(self.invoke(cut_image, "inspect", device),
                                     {"old": 0, "new": 1})
            print(f"recovery device={device}: {len(cuts)} of {trace['sectors']} sectors", flush=True)

    def test_device0_publication_and_recovery_sector_cuts(self):
        self.publication_sweep(0)
        self.recovery_sweep(0)

    def test_device1_publication_and_recovery_sector_cuts(self):
        self.publication_sweep(1)
        self.recovery_sweep(1)


if __name__ == "__main__":
    unittest.main()
