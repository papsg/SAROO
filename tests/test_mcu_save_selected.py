"""Selected backup session against actual MCU primary owners and FatFs.

Adapted from paps-g's private d2a451fe session regression.
"""

from pathlib import Path
import unittest

from mcu_save_support import MCUSaveTest, ROOT
from test_mcu_save_menu_owner import MenuSaveOwnerTests


class SelectedSaveSessionTests(MCUSaveTest):
    fixture = "owner"
    c_source = "mcu_save_selected.c"
    generic_formats = True
    extra_harnesses = ("mcu_save_selected.c", "test_mcu_save_selected.py")

    @classmethod
    def prepare_menu(cls, source, target):
        inputs = MenuSaveOwnerTests.prepare_menu(source, target)
        menu = ROOT / "Firm_Saturn"
        names = ("save_runtime.c", "save_runtime.h", "save_journal_plan.c",
                 "save_journal.c", "save_journal.h", "save_launch.c",
                 "save_launch.h", "command_gate.c", "command_gate.h",
                 "menu_channel.c", "menu_channel.h", "menu_launch.c",
                 "crc32.c")
        for name in names:
            data = (menu / name).read_bytes()
            (target / name).write_bytes(data)
            inputs["Firm_Saturn/" + name] = data

        game_save = (menu / "game_save.c").read_bytes()
        old_work = b"#define BUP_WORK_ADDR 0x06000354"
        assert game_save.count(b"0x06000c20") == 1
        assert game_save.count(old_work) == 1
        inputs["Firm_Saturn/game_save.c"] = game_save
        blank_entry = b"static int backup_blank(int dev)\n{\n"
        assert game_save.count(blank_entry) == 1
        (target / "game_save.c").write_bytes(
            game_save.replace(b"0x06000c20", b"((uintptr_t)test_game_id)")
                     .replace(old_work,
                              b"extern u32 test_work_pointer;\n"
                              b"#define BUP_WORK_ADDR ((uintptr_t)&test_work_pointer)")
                     .replace(blank_entry, blank_entry +
                              b"    selected_blank_inspections[dev]++;\n"))

        stub = (ROOT / "tests/firmware-save-stubs/main.h").read_text()
        stub = stub.replace("#define SS_ARG test_arg", "#define SS_ARG mcu_argument")
        stub = stub.replace("#define SS_CMD (*test_command())",
                            "#define SS_CMD (*command_register())")
        stub = stub.replace("#define printk(...) ((void)0)",
                            "int printk(char *fmt, ...);\n"
                            "int command_printk(char *fmt, ...);\n"
                            "int command_memcmp(void *, void *, int);")
        for line in ("#define menu_command_wait() 0\n", "#define SSCMD_SSAVE 9\n",
                     "#define SSCMD_LMEMS 11\n", "#define SSCMD_SMEMS 12\n",
                     "#define SSCMD_SAVE_ACK 0x0020\n"):
            assert line in stub
            stub = stub.replace(line, "")
        stub = ("#ifndef SELECTED_SAVE_TEST_MAIN_H\n"
                "#define SELECTED_SAVE_TEST_MAIN_H\n" + stub +
                "\n#define JOURNAL_INPUT_ADDRESS(pointer) ((uintptr_t)(pointer))\n"
                "#endif\n")
        (target / "main.h").write_text(stub)
        (target / "smpc.h").write_bytes(
            (ROOT / "tests/firmware-save-stubs/smpc.h").read_bytes())
        (target / "crc").mkdir(exist_ok=True)
        (target / "crc/main.h").write_text(
            "typedef unsigned int u32; typedef unsigned char u8;\n")
        inputs["tests/firmware-save-stubs/main.h"] = (
            ROOT / "tests/firmware-save-stubs/main.h").read_bytes()
        inputs["tests/firmware-save-stubs/smpc.h"] = (
            ROOT / "tests/firmware-save-stubs/smpc.h").read_bytes()
        return inputs

    def test_unselected_empty_and_null_session_admission(self):
        for filesystem in ("fat32", "exfat"):
            for kind in ("unselected", "empty", "null", "null-pending", "init", "legacy"):
                with self.subTest(filesystem=filesystem, kind=kind):
                    self.assertIn("PASS selected real-FatFs session",
                                  self.run_case((filesystem, kind)))

    def test_recovery_copies_keys_from_overwritten_buffers(self):
        for filesystem in ("fat32", "exfat"):
            for kind in ("workspace", "shadow"):
                with self.subTest(filesystem=filesystem, kind=kind):
                    self.assertIn("PASS selected real-FatFs session",
                                  self.run_case((filesystem, kind)))

    def test_protected_api_inputs_with_real_archive_owner(self):
        for filesystem in ("fat32", "exfat"):
            for dev in (0, 1):
                for state in ("ready", "pending"):
                    for where in ("work", "shadow"):
                        for operation in ("stat", "dir", "read", "verify"):
                            with self.subTest(filesystem=filesystem, dev=dev,
                                              state=state, where=where, operation=operation):
                                self.assertIn("PASS selected real-FatFs session",
                                              self.run_case((filesystem, "api", dev,
                                                             state, where, operation)))
                    with self.subTest(filesystem=filesystem, dev=dev,
                                      state=state, operation="delete-name"):
                        self.assertIn("PASS selected real-FatFs session",
                                      self.run_case((filesystem, "api", dev, state,
                                                     "work", "delete-name")))

    def test_invalid_initializer_keeps_pending_archive_recoverable(self):
        for filesystem in ("fat32", "exfat"):
            for dev in (0, 1):
                for where in ("work", "shadow", "overlap"):
                    with self.subTest(filesystem=filesystem, dev=dev, where=where):
                        self.assertIn("PASS selected real-FatFs session",
                                      self.run_case((filesystem, "api", dev,
                                                     "pending", where, "init")))

    def test_complete_directory_capacity_survives_primary_owner(self):
        for filesystem in ("fat32", "exfat"):
            for dev in (0, 1):
                with self.subTest(filesystem=filesystem, dev=dev):
                    self.assertIn("PASS selected real-FatFs session",
                                  self.run_case((filesystem, "directory", dev)))


if __name__ == "__main__":
    unittest.main()
