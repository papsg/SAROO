# Precompiled SAROO firmware

Download the [FPGA05 firmware prerelease](https://github.com/papsg/SAROO/releases/tag/firmware-public-2026-11-30-fpga05).
The files named below are inside its ZIP asset. The source repository keeps this
guide and its checksums, while GitHub serves the compiled files as release assets.

These files were built from public `main` at
`ca8e68597afa2eae6c3835035fa69b0836af8c34`. After unpacking, run
`shasum -a 256 -c SHA256SUMS` from this directory. This package contains the
MCU application and Saturn menu,
plus a separately staged FPGA configuration image. It does **not** contain an
MCU bootloader.

| File in this package | SD-card destination | Purpose |
| --- | --- | --- |
| `SAROO/mcuapp.bin` | `/SAROO/mcuapp.bin` | STM32H750 MCU application |
| `SAROO/ssfirm.bin` | `/SAROO/ssfirm.bin` | Saturn-side menu and font |
| `optional-fpga/SSMaster.rbf` | `/SAROO/update/SSMaster.rbf` | FPGA configuration-flash update input |

These paths come from the [MCU bootloader](../../Firm_MCU/Main/main.c),
[menu loader](../../Firm_MCU/Saturn/saturn_main.c), and
[FPGA updater](../../Firm_MCU/Main/spi1_fpga.c). The advertised FPGA version
is defined in the [FPGA source](../../FPGA/SSMaster.v).

The FPGA project targets the Cyclone IV E **EP4CE6F17C8** and its original
pinout and advertises FPGA version **0x1205**. Compare that version to the one
currently installed; applying this image can be a downgrade. The MCU project
targets **STM32H750VBTx**. Check the actual chips and board layout before using
these images. The MCU application requires a FAT32 SD card; the old MCU
bootloader's ability to read another format does not make
the application compatible with it.

## Install the MCU application and menu

1. Power off the Saturn. Back up the entire SD card and verify the backup,
   especially `/SAROO/SS_SAVE.BIN`, `/SAROO/SS_MEMS.BIN`, `saroocfg.txt`, and
   the existing `mcuapp.bin` and `ssfirm.bin`.
2. On the FAT32 card, copy this package's `SAROO/mcuapp.bin` and
   `SAROO/ssfirm.bin` into the card's `/SAROO/` directory. Replace only those
   two files. Keep games, saves, configuration, and the rest of the directory.
3. Safely eject the card, put it back in SAROO, and power on the Saturn. Check
   that the SAROO menu appears. If it does not, power off and restore the two
   original files from the backup.

## Optional FPGA update

The FPGA image is separate because applying it rewrites configuration flash.
First verify the target chip and pinout and have a way to restore the previous
FPGA image with a programmer if the board fails to boot. Back up the current
configuration before starting. Do not put `SSMaster.rbf` in the update folder
until those checks are complete.

With power off, copy `optional-fpga/SSMaster.rbf` to
`/SAROO/update/SSMaster.rbf` on the SD card, then safely eject it and boot.
If `auto_update` is enabled in `saroocfg.txt`, the MCU may start the update
automatically. Otherwise the menu detects the file and offers an update item.
Select it and wait for the completion message; do not interrupt power while
flash is being erased or written. Power cycle after completion. The updater
deletes `SSMaster.rbf` after reporting success. A failed FPGA update may need
external flash recovery; replacing SD files alone cannot restore it.

## Build and verification scope

The menu compiled and linked in the pinned Yaul build image. Its body, font,
entry point, and resource bounds passed the public build tool. The MCU
application compiled and linked with Arm GNU 14.3; the flat image passed
vector, memory-layout, size, and bootloader-admission checks. This GNU image
has not been compared byte-for-byte with an MDK build. The FPGA build completed
map, fit, assembly, timing analysis, and configuration conversion with Quartus
Prime Lite 25.1. See the source project's `FPGA/` directory for its pinout and
constraints.

Quartus produced a 124,191-byte RBF at SHA-256
`f64a5530d332f8dbc32c4dec4424729d4f3f89b5022bec33474552e64afd75cd`.
The install copy keeps those bytes unchanged and appends 225 `0xFF` bytes,
reaching 124,416 bytes. The original updater reads fixed 256-byte chunks but
does not check the last read count; padding makes its final read complete.
`SHA256SUMS` records the install copy's hash.

These are host build checks. This package has not been installed or qualified
on a physical Saturn or a range of SAROO board revisions. Report successful
boot and game testing separately from build success.
