"""Source-connected console/save request and fault response matrix.

Adapted from paps-g bc592d82c926e3eef34a72200dff59c4995b1c0d.
"""

import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "tests/build/command-reply-io"


def selected_bodies():
    menu = (ROOT / "Firm_Saturn/main.c").read_bytes()
    start = menu.index(b"#ifdef SAROO_SAVE_GENERATION\n/* Callers already holding the command lease")
    end = menu.index(b"\n\n/**********************************************************/", start)
    console = menu[start:end]
    # Only this target u32 local needs widening for a 64-bit host pointer.
    anchor = b"u32 stm32_base = TMPBUFF_ADDR;"
    assert console.count(anchor) == 1
    console = console.replace(anchor, b"uintptr_t stm32_base = TMPBUFF_ADDR;")

    backup = (ROOT / "Firm_Saturn/game_save.c").read_bytes()
    start = backup.index(b"/* The capability is latched at menu entry.")
    end = backup.index(b"\nstatic int bup_update(", start)
    owned = backup[start:end]
    start = backup.rindex(b"int save_command(int cmd, int arg)\n{")
    end = backup.index(b"\n}", start) + 2
    wrapper = backup[start:end]
    assert b"return command_leave() ? result : BUP_BROKEN;" in wrapper
    return console + b"\n" + owned + b"\n" + wrapper + b"\n"


class CommandReplyIoTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        BUILD.mkdir(parents=True, exist_ok=True)
        cls.work = tempfile.TemporaryDirectory(prefix="case-", dir=BUILD)
        cls.addClassCleanup(cls.work.cleanup)
        target = Path(cls.work.name)
        (target / "selected.inc").write_bytes(selected_bodies())
        shutil.copyfile(ROOT / "Firm_Saturn/command_gate.c", target / "command_gate.c")
        profile = os.environ.get("SAROO_COMMAND_REPLY_PROFILE", "sanitizer")
        if profile not in ("sanitizer", "release"):
            raise ValueError("unknown profile")
        flags = (["-O1", "-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
                 if profile == "sanitizer" else ["-O2"])
        cls.binary = target / "test"
        command = [*shlex.split(os.environ.get("CC", "cc")), "-std=gnu11", "-g",
                   "-Wall", "-Wextra", "-Werror", "-Wno-empty-body", *flags,
                   "-I", str(target), str(ROOT / "tests/command_reply_io.c"),
                   "-o", str(cls.binary)]
        result = subprocess.run(command, capture_output=True, timeout=60)
        (BUILD / f"{profile}.compile.log").write_bytes(result.stdout + result.stderr)
        if result.returncode:
            raise RuntimeError(result.stderr.decode(errors="replace"))

    def test_actual_console_and_save_request_bodies_all_replies(self):
        result = subprocess.run([str(self.binary)], capture_output=True,
                                text=True, timeout=60,
                                env={**os.environ, "ASAN_OPTIONS": "detect_leaks=0",
                                     "UBSAN_OPTIONS": "halt_on_error=1"})
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("327680 cases", result.stdout)


if __name__ == "__main__":
    unittest.main()
