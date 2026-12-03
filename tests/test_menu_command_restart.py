"""Actual MCU handler and selected Saturn gate across host reset cut points.

Adapted from paps-g dfa2f1d1054fe24b3b09e3e33f08e80f35fa7fd1.
"""

import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest

from test_file_transfer import protocol_definitions


ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "tests/build/menu-command-restart"


class MenuCommandRestartTests(unittest.TestCase):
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
        (target / "protocol.h").write_bytes(protocol_definitions(header) +
                                             f"#define HAS_BIN_DIRECTORY {int(directory)}\n".encode())
        fixture = (ROOT / "tests/menu_command_completion.c").read_bytes()
        fixture = fixture[:fixture.index(b"static unsigned menu_ticks;")]
        old = b"#define SS_CMD command_value"
        assert fixture.count(old) == 1
        fixture = fixture.replace(old, b"static u16 *mcu_wire(void);\n#define SS_CMD (*mcu_wire())")
        old = b"#define SSLOG(...) ((void)0)"
        assert fixture.count(old) == 1
        fixture = fixture.replace(old, b"static void late_log(void);\n#define SSLOG(...) late_log()")
        old = b"static void event("
        assert fixture.count(old) == 1
        fixture = fixture.replace(old, b"static void restart_probe(unsigned);\nstatic void event(")
        old = b"    events[count++] = id;"
        assert fixture.count(old) == 1
        fixture = fixture.replace(old, old + b"\n    restart_probe(id);")
        (target / "restart-mcu.inc").write_bytes(fixture)
        shutil.copyfile(ROOT / "Firm_Saturn/command_gate.c", target / "command_gate.c")
        profile = os.environ.get("SAROO_COMMAND_RESTART_PROFILE", "sanitizer")
        if profile not in ("sanitizer", "release"):
            raise ValueError("unknown profile")
        flags = (["-O1", "-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
                 if profile == "sanitizer" else ["-O2"])
        cls.binary = target / "test"
        command = [*shlex.split(os.environ.get("CC", "cc")), "-std=gnu11", "-g",
                   "-Wall", "-Wextra", "-Werror", "-Wno-unused-function",
                   "-Wno-unused-variable", "-DHAS_BOOT_GUARD=1", *flags,
                   "-I", str(target), str(ROOT / "tests/menu_command_restart.c"),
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
        self.assertIn("PASS", result.stdout)

    def test_mid_handler_reset_cuts(self):
        self.invoke("active")

    def test_reset_before_mcu_capture(self):
        self.invoke("capture")

    def test_reset_during_file_write(self):
        self.invoke("write")

    def test_retained_startup_request_blocks_new_client(self):
        self.invoke("phases")

    def test_late_interrupt_and_new_publication_order(self):
        self.invoke("late")


if __name__ == "__main__":
    unittest.main()
