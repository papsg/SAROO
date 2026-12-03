"""Selected menu launch and MCU save owner on real host FatFs media.

Adapted from paps-g's private 5b7729cc coupled launch regression. Disc
parsing, timing, and the command peer are host boundaries, not Saturn evidence.
"""

import unittest

from mcu_save_support import MCUSaveTest, ROOT
import test_mcu_save_selected as selected


class SelectedLaunchTests(MCUSaveTest):
    fixture = "owner"
    c_source = "mcu_save_launch.c"
    generic_formats = True
    extra_harnesses = ("mcu_save_selected.c", "mcu_save_launch.c",
                       "test_mcu_save_launch.py", "test_mcu_save_selected.py")

    @classmethod
    def prepare_menu(cls, source, target):
        inputs = selected.SelectedSaveSessionTests.prepare_menu(source, target)
        disc = (source / "cdimg.c").read_bytes()
        start = disc.index(b"int load_disc(")
        end = disc.index(b"\nint get_disc_ip(", start)
        (target / "load-disc.inc").write_bytes(
            b"#define SD_OVERLAY_REQUEST 0x8000u\n" + disc[start:end])
        inputs["Saturn/cdimg.c"] = disc
        return inputs

    def launch(self, kind, filesystem="fat32"):
        self.assertIn("PASS selected launch", self.run_case((filesystem, kind)))

    def test_game_audio_stop_and_physical_save(self):
        for filesystem in ("fat32", "exfat"):
            for kind in ("game", "audio", "stop", "physical"):
                with self.subTest(filesystem=filesystem, kind=kind):
                    self.launch(kind, filesystem)

    def test_failed_load_and_lookup_retry(self):
        for filesystem in ("fat32", "exfat"):
            for kind in ("failed", "lookup-failure"):
                with self.subTest(filesystem=filesystem, kind=kind):
                    self.launch(kind, filesystem)

    def test_busy_capabilities_and_pending_writes_refuse_launch(self):
        for filesystem in ("fat32", "exfat"):
            for kind in ("busy", "capability", "pending-write0", "pending-write1"):
                with self.subTest(filesystem=filesystem, kind=kind):
                    self.launch(kind, filesystem)

    def test_pending_commits_and_retries(self):
        for filesystem in ("fat32", "exfat"):
            for kind in ("pending-commit0", "pending-commit1",
                         "pending-commit-failure0", "pending-commit-failure1"):
                with self.subTest(filesystem=filesystem, kind=kind):
                    self.launch(kind, filesystem)


if __name__ == "__main__":
    unittest.main()
