"""Selected menu channel, MCU dispatcher and foreground loop on one wire."""

import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest

from test_file_transfer import protocol_definitions


ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "tests/build/menu-channel-integrated"


class MenuChannelIntegratedTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        BUILD.mkdir(parents=True, exist_ok=True)
        cls.work = tempfile.TemporaryDirectory(prefix="case-", dir=BUILD)
        cls.addClassCleanup(cls.work.cleanup)
        target = Path(cls.work.name)
        raw = (ROOT / "Firm_MCU/Saturn/saturn_main.c").read_bytes()
        header = (ROOT / "Firm_MCU/Saturn/cdc.h").read_bytes()
        start = raw.index(b"void ss_cmd_handle(void)")
        (target / "command.inc").write_bytes(raw[start:raw.index(b"\n}", start) + 2])
        directory = b"\tcase SSCMD_BINDIR:" in raw
        (target / "protocol.h").write_bytes(
            protocol_definitions(header) +
            f"#define HAS_BIN_DIRECTORY {int(directory)}\n".encode() +
            b"#define SELECT_ENTER 0x8000\n#define SELECT_EXIT 0x4000\n")
        fixture = (ROOT / "tests/menu_command_completion.c").read_bytes()
        fixture = fixture[:fixture.index(b"static unsigned menu_ticks;")]
        old = b"#define SS_CMD command_value"
        assert fixture.count(old) == 1
        fixture = fixture.replace(old,
                                  b"static u16 *mcu_wire(void);\n"
                                  b"#define SS_CMD (*mcu_wire())")
        fixture += b"\nstatic u16 *mcu_wire(void) { return &command_value; }\n"
        (target / "integrated-mcu.inc").write_bytes(fixture)
        menu = (ROOT / "Firm_Saturn/conio.c").read_bytes()
        start = menu.index(b"int menu_run(MENU_DESC *menu)")
        (target / "menu-loop.inc").write_bytes(menu[start:menu.index(b"\n}", start) + 2])
        for name in ("command_gate.c", "menu_channel.c"):
            shutil.copyfile(ROOT / "Firm_Saturn" / name, target / name)
        profile = os.environ.get("SAROO_MENU_INTEGRATED_PROFILE", "sanitizer")
        if profile not in ("sanitizer", "release"):
            raise ValueError("unknown profile")
        flags = (["-O1", "-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
                 if profile == "sanitizer" else ["-O2"])
        cls.binary = target / "test"
        command = [*shlex.split(os.environ.get("CC", "cc")), "-std=gnu11", "-g",
                   "-Wall", "-Wextra", "-Werror", "-Wno-unused-function",
                   "-Wno-unused-variable", "-DSAROO_SAVE_GENERATION", *flags,
                   "-I", str(target), str(ROOT / "tests/menu_channel_integrated.c"),
                   "-o", str(cls.binary)]
        result = subprocess.run(command, capture_output=True, timeout=60)
        (BUILD / f"{profile}.compile.log").write_bytes(result.stdout + result.stderr)
        if result.returncode:
            raise RuntimeError(result.stderr.decode(errors="replace"))

    def invoke(self, mode):
        result = subprocess.run([str(self.binary), mode], capture_output=True,
                                text=True, timeout=30,
                                env={**os.environ, "UBSAN_OPTIONS": "halt_on_error=1",
                                     "ASAN_OPTIONS": "detect_leaks=0"})
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("PASS integrated", result.stdout)

    def test_rapid_selection_retains_first_and_last_mcu_commands(self):
        self.invoke("rapid")

    def test_foreground_poll_retains_input_and_animation_work(self):
        self.invoke("foreground")


if __name__ == "__main__":
    unittest.main()
