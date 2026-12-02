"""Run the selected menu formatter through ordinary and owned output routes."""

import os
from pathlib import Path
import shlex
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "tests/build/menu-command-printk"


class MenuCommandPrintkTests(unittest.TestCase):
    def test_owned_formatter_routes_and_capacity(self):
        BUILD.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(prefix="case-", dir=BUILD) as temporary:
            work = Path(temporary)
            source = (ROOT / "Firm_Saturn/printk.c").read_text()
            assert source.count("#include \"main.h\"") == 1
            assert source.count("int vsnprintf(") == 1
            assert source.count("int snprintf(") == 1
            assert source.count("int command_printk(") == 1
            source = source.replace("vsnprintf", "vsnprintk").replace("snprintf", "snprintk")
            (work / "printk.inc").write_text(source)
            (work / "main.h").write_text("#include <string.h>\n")
            profile = os.environ.get("SAROO_MENU_PRINTK_PROFILE", "sanitizer")
            if profile not in ("sanitizer", "release"):
                raise ValueError("unknown profile")
            flags = (["-O1", "-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
                     if profile == "sanitizer" else ["-O2"])
            binary = work / "test"
            command = [*shlex.split(os.environ.get("CC", "cc")), "-std=gnu11", "-g",
                       "-Wall", "-Wextra", "-Werror", "-DSAROO_SAVE_GENERATION",
                       *flags, "-I", str(work), str(ROOT / "tests/menu_command_printk.c"),
                       "-o", str(binary)]
            result = subprocess.run(command, capture_output=True, timeout=60)
            self.assertEqual(result.returncode, 0, result.stderr.decode(errors="replace"))
            result = subprocess.run([str(binary)], capture_output=True, text=True,
                                    timeout=10, env={**os.environ,
                                                     "UBSAN_OPTIONS": "halt_on_error=1",
                                                     "ASAN_OPTIONS": "detect_leaks=0"})
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn("PASS owned menu formatter", result.stdout)


if __name__ == "__main__":
    unittest.main()
