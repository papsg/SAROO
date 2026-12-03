"""Selected save-input predicate against independent SH-2 address oracles.

Adapted from paps-g d9ac2b5de2245ea7bd85b284586d4041c5a89653.
This checks numeric address admission, not physical cache or linker placement.
"""

import os
from pathlib import Path
import shlex
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "tests/build/save-input-bounds"
PRELUDE = """#include <stdint.h>
#include <stdio.h>
#include <inttypes.h>
typedef uint32_t u32;
typedef struct { uint16_t unit_id, partition; } BUPCFG;
static int use_sys_bup;
#define BUP_MEM_ADDR 0x220a4000u
#define TMPBUFF_ADDR 0x220c7000u
#define SJ_WRITE_BYTES 65536u
#define backup_state (*(uint8_t (*)[2100])0x02013400u)
"""
PROTECTED = ((0x020a4000, 0x020d7100), (0x02013400, 0x02013c34))


def valid_span(address, size):
    physical = address & 0x1fffffff
    end = physical + size
    return int(not size or (address != 0 and end <= 0x20000000 and
               all(end <= low or physical >= high for low, high in PROTECTED)))


def valid_init(mode, lib, work, cfg):
    spans = [(work, 8312 if mode else 44, 4), (cfg, 12, 2)]
    if mode:
        spans.append((lib, 16384, 4))
    intervals = [(address & 0x1fffffff, (address & 0x1fffffff) + size)
                 for address, size, _ in spans]
    valid = all(address and address % align == 0 and valid_span(address, size)
                for address, size, align in spans)
    return int(valid and all(end <= other_start or start >= other_end
               for i, (start, end) in enumerate(intervals)
               for other_start, other_end in intervals[i + 1:]))


class SaveInputBoundsTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        BUILD.mkdir(parents=True, exist_ok=True)
        cls.work = tempfile.TemporaryDirectory(prefix="case-", dir=BUILD)
        cls.addClassCleanup(cls.work.cleanup)
        target = Path(cls.work.name)
        raw = (ROOT / "Firm_Saturn/save_runtime.c").read_text()
        start = raw.index("#ifndef JOURNAL_INPUT_ADDRESS")
        end = raw.index("static int journal_read(", start)
        source = raw[start:end]
        init_start = raw.index("static int journal_init_input(")
        init_end = raw.index("\n}\n", init_start) + 3
        source += raw[init_start:init_end]
        source += """
int main(int argc, char **argv) {
    uintptr_t a, b, c; uint32_t size; int mode;
    if (argc == 2 && argv[1][0] == 's') {
        while (scanf("%" SCNxPTR " %" SCNu32, &a, &size) == 2)
            printf("%d\\n", journal_input_span((void *)a, size));
    } else {
        while (scanf("%d %" SCNxPTR " %" SCNxPTR " %" SCNxPTR,
                     &mode, &a, &b, &c) == 4) {
            use_sys_bup = mode;
            printf("%d\\n", journal_init_input((void *)a, (void *)b, (void *)c));
        }
    }
    return 0;
}
"""
        override = ("#define JOURNAL_INPUT_ADDRESS(pointer) ((uintptr_t)(pointer))\n"
                    if os.environ.get("SAROO_TEST_INPUT_NO_ALIASES") else "")
        (target / "test.c").write_text(PRELUDE + override + source)
        profile = os.environ.get("SAROO_SAVE_INPUT_PROFILE", "sanitizer")
        if profile not in ("sanitizer", "release"):
            raise ValueError("unknown profile")
        flags = (["-O1", "-fsanitize=address,undefined", "-fno-omit-frame-pointer"]
                 if profile == "sanitizer" else ["-O2"])
        cls.binary = target / "test"
        command = [*shlex.split(os.environ.get("CC", "cc")), "-std=c11", "-g",
                   "-Wall", "-Wextra", "-Werror", *flags,
                   str(target / "test.c"), "-o", str(cls.binary)]
        result = subprocess.run(command, capture_output=True, timeout=30)
        (BUILD / f"{profile}.compile.log").write_bytes(result.stdout + result.stderr)
        if result.returncode:
            raise RuntimeError(result.stderr.decode(errors="replace"))

    def check(self, mode, cases, expected):
        if mode == "span":
            input_text = "".join(f"{address:x} {size}\n" for address, size in cases)
        else:
            input_text = "".join(f"{mode_value} {lib:x} {work:x} {cfg:x}\n"
                                 for mode_value, lib, work, cfg in cases)
        result = subprocess.run([str(self.binary), mode], input=input_text,
                                text=True, capture_output=True, timeout=15,
                                env={**os.environ, "UBSAN_OPTIONS": "halt_on_error=1",
                                     "ASAN_OPTIONS": "detect_leaks=0"})
        self.assertEqual(result.returncode, 0, result.stderr)
        actual = [int(line) for line in result.stdout.splitlines()]
        self.assertEqual(len(actual), len(cases))
        mismatches = [(case, want, got) for case, want, got in
                      zip(cases, expected, actual) if want != got]
        if mismatches:
            self.fail(f"{len(mismatches)} mismatches: {mismatches[:12]}")

    def test_cached_uncached_aliases_and_boundaries(self):
        starts = {0, 1, 0x00200000, 0x06000000, 0x02400000, 0x02480000,
                  0x02600000, 0x02680000, 0x027fffff, 0x02800000, 0x1fffffff}
        for start, end in PROTECTED:
            for boundary in (start, end):
                for delta in (-490496, -65536, -1008, -36, -1, 0, 1,
                              35, 1007, 65535):
                    starts.add(boundary + delta)
        sizes = (0, 1, 2, 11, 32, 36, 960, 961, 1008, 65536, 490496, 0xffffffff)
        cases = [(address | alias, size) for address in sorted(starts)
                 for alias in (0, 0x20000000) for size in sizes]
        self.check("span", cases, [valid_span(*case) for case in cases])

    def test_initializer_aliases_and_adjacent_extents(self):
        cases = []
        for mode in (0, 1):
            sizes = (16384 if mode else 0, 8312 if mode else 44, 12)
            origins = (0x06010000, 0x06001000, 0x06004000)
            layouts = {origins}
            for field in range(3):
                for other in range(3):
                    if field == other:
                        continue
                    for offset in (-sizes[field], -2, 0, 2, sizes[other] - 2,
                                   sizes[other]):
                        values = list(origins)
                        values[field] = origins[other] + offset
                        layouts.add(tuple(values))
                for address in (0, 1, 0x02013400, 0x020a4000, 0x020c7000,
                                0x1ffffffc, 0xfffffffc):
                    values = list(origins)
                    values[field] = address
                    layouts.add(tuple(values))
            for values in sorted(layouts):
                for aliases in range(8):
                    cases.append((mode, *(value | (0x20000000 if aliases & (1 << i)
                                                     else 0)
                                          for i, value in enumerate(values))))
        self.check("init", cases, [valid_init(*case) for case in cases])


if __name__ == "__main__":
    unittest.main()
