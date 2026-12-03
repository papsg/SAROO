"""Selected ROM handoff and save binding against real host FatFs files.

Adapted from paps-g's private b57a578a coupled ROM/save launch fixture.
"""

from pathlib import Path
import re
import unittest

from mcu_save_support import MCUSaveTest, ROOT
from test_menu_cdplayer import function
import test_mcu_save_launch as launch


class SelectedROMLaunchTests(MCUSaveTest):
    fixture = "owner"
    c_source = "mcu_save_rom.c"
    generic_formats = True
    extra_harnesses = ("mcu_save_selected.c", "mcu_save_launch.c", "mcu_save_rom.c",
                       "test_mcu_save_selected.py", "test_mcu_save_launch.py",
                       "test_mcu_save_rom.py")

    @classmethod
    def prepare_menu(cls, source, target):
        inputs = launch.SelectedLaunchTests.prepare_menu(source, target)
        menu = ROOT / "Firm_Saturn"
        patch = (menu / "game_patch.c").read_bytes()
        start = patch.index(b"#define ROM_IMAGE_ADDR")
        end = patch.index(b"/* Adapted from paps-g 3fafb587", start)
        code = patch[start:end]
        for name in ("jump_copy_code", "ULTRAMAN_patch", "kof95_handle"):
            code += function(patch, name)
        code = code.replace(b"TMPBUFF_ADDR", b"ROM_TEST_TMP_ADDR")
        code = code.replace(b"read_file(", b"rom_read_file(")
        code = code.replace(b"(void*)type", b"rom_jump(type)")
        code = code.replace(b"(void*)0x200000", b"copy_and_go")
        code = re.sub(rb"\*\(u(16|32)\*\)\((0x[0-9a-fA-F]+)\)",
                      rb"REG\1(\2)", code)
        (target / "rom-source.inc").write_bytes(code)
        inputs["Firm_Saturn/game_patch.c"] = patch

        loader = (menu / "game_load.c").read_bytes()
        boot = function(loader, "bios_cd_cmd")
        boot = re.sub(rb"\(u8\s*\*\)(0x[0-9a-fA-F]+)",
                      rb"((u8 *)rom_bus(\1, 1))", boot)
        boot = re.sub(rb"\(const char\s*\*\)(0x[0-9a-fA-F]+)",
                      rb"((const char *)rom_bus(\1, 1))", boot)
        boot = re.sub(rb"\*\(u(16|32)\*\)\((0x[0-9a-fA-F]+)\)",
                      rb"REG\1(\2)", boot)
        boot = boot.replace(b"(void*)0x18d2", b"rom_bios_boot")
        (target / "rom-boot.inc").write_bytes(boot)
        inputs["Firm_Saturn/game_load.c"] = loader
        return inputs

    def invoke(self, filesystem, kind, disc_type, failure):
        self.assertIn("PASS selected ROM/save", self.run_case(
            (filesystem, kind, disc_type, failure)))

    def test_complete_rom_survives_save_binding_and_copy(self):
        for filesystem in ("fat32", "exfat"):
            for kind in range(3):
                for disc_type in (0, 0x80, 2, 4, 0x82, 0x84):
                    with self.subTest(filesystem=filesystem, kind=kind,
                                      disc_type=disc_type):
                        self.invoke(filesystem, kind, disc_type, 0)

    def test_missing_or_short_rom_refuses_boot_without_artwork_damage(self):
        for filesystem in ("fat32", "exfat"):
            for failure in (1, 2):
                for kind in range(3):
                    with self.subTest(filesystem=filesystem, failure=failure,
                                      kind=kind):
                        self.invoke(filesystem, kind, 2, failure)

    def test_failed_save_recovery_cannot_boot_staged_rom(self):
        for filesystem in ("fat32", "exfat"):
            for kind in range(3):
                with self.subTest(filesystem=filesystem, kind=kind):
                    self.invoke(filesystem, kind, 2, 3)


if __name__ == "__main__":
    unittest.main()
