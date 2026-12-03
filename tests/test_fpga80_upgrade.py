#!/usr/bin/env python3
"""Fault-inject the real MCU80 transition source without touching hardware."""
import argparse
import hashlib
from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[1]
EXTENT = 31 * 4096
REVERSE = bytes(int(f"{value:08b}"[::-1], 2) for value in range(256))


def digest(data):
    return hashlib.sha256(data).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rbf", type=Path, help="also verify the pinned FPGA80 RBF")
    args = parser.parse_args()
    fixtures = [("synthetic", bytes((i * 31 + 7) & 255 for i in range(4097)))]
    if args.rbf:
        fixtures.append(("pinned", args.rbf.read_bytes()))
    with tempfile.TemporaryDirectory(prefix="saroo-fpga80-upgrade-") as temp:
        directory = Path(temp)
        for name, data in fixtures:
            assert 0 < len(data) <= EXTENT
            raw_hash = digest(data)
            flash_hash = digest(data.translate(REVERSE) + b"\xff" * (EXTENT - len(data)))
            fixture = directory / f"{name}.rbf"
            fixture.write_bytes(data)
            binary = directory / name
            defines = []
            if name == "synthetic":
                defines = [
                    f"-DFPGA80_RBF_BYTES={len(data)}u",
                    f'-DFPGA80_RBF_SHA256="{raw_hash}"',
                    f'-DFPGA80_FLASH_SHA256="{flash_hash}"',
                ]
            else:
                assert len(data) == 124910
                assert raw_hash == "4f15561b843ed7c25745d798f983f20dc076c08ce093906e5658d86de58981bc"
                assert flash_hash == "6701d6e4ab85ebdc2f7b62cdc26641f7eaff06dc5df4a5ab2d085f858c0fa2ce"
            subprocess.run(
                ["cc", "-std=c11", "-O1", "-g", "-Wall", "-Wextra", "-Werror",
                 "-fsanitize=address,undefined", "-fno-omit-frame-pointer", *defines,
                 str(ROOT / "tests/fpga80_upgrade_faults.c"), "-o", str(binary)],
                check=True,
            )
            subprocess.run([str(binary), str(fixture)], check=True)
            print(f"{name}: raw={raw_hash} encoded={flash_hash}")
        spi_binary = directory / "spi"
        subprocess.run(
            ["cc", "-std=c11", "-O1", "-g", "-Wall", "-Wextra", "-Werror",
             "-fsanitize=address,undefined", "-fno-omit-frame-pointer",
             str(ROOT / "tests/fpga80_upgrade_spi.c"), "-o", str(spi_binary)],
            check=True,
        )
        subprocess.run([str(spi_binary)], check=True)


if __name__ == "__main__":
    main()
