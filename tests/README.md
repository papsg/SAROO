# Host regressions

The [menu startup retry checks](../doc/MENU-STARTUP-RETRY.md) cover a completed
MCU error followed by A retry and the reset-only fault/capability controls.

Run the menu language regression with a C99 compiler supporting AddressSanitizer
and UndefinedBehaviorSanitizer:

```
make -C tests check-language
```

The test includes the actual `Firm_Saturn/language.c`, supplying only fixed-width
platform types and the standard string library. It checks all fourteen existing
language IDs and twenty labels, copied lookup keys, repeated initialization,
language cycling and an unknown-label control. The v0.8 source fails during
hash-table initialization under the sanitizers.

The bounds correction originates in
[calebshub's original PR #377](https://github.com/tpunix/SAROO/pull/377).
The accompanying array-element count preserves the fourteen-entry count on SH-2
and lets the same module run on a 64-bit host. This portability change is not a
separate claim of a Saturn defect. Tests do not qualify physical menu behavior.

## FPGA interrupt clear regression

Install Icarus Verilog (`iverilog` and `vvp`) alongside the Rust toolchain.
`make -C tests check-host-tools` includes the FPGA checks. Run them alone with:

```sh
cargo test --locked --manifest-path tools/Cargo.toml -p firmware-build --test hirq
```

The Rust test extracts the actual HIRQ declarations/always block unchanged from
`FPGA/SSMaster.v`. The independent per-bit Verilog oracle checks simultaneous
MCU/Saturn clears, same/different bits, multibit masks, Saturn clear priority
over a simultaneous MCU set,
invalid decodes, hold and asynchronous reset. Unique source/testbench hash
receipts, generated wrappers, compiler output and simulator logs remain under
`tests/build/fpga-hirq`; no runtime probe or hardware access is involved.

Reproduce the original FPGA05 clear/clear and set/clear failures:

```sh
mkdir -p tests/build
git show ba387b083bb9d2a001ae6a22a24d6e6785e515bd:FPGA/SSMaster.v > tests/build/hirq-before.v
SAROO_FPGA_HIRQ_SOURCE="$PWD/tests/build/hirq-before.v" \
  cargo test --locked --manifest-path tools/Cargo.toml -p firmware-build --test hirq
```

The baseline fails both methods with the current FPGA80 oracle; each output
identifies the failed collision. The original FPGA05-only correction and its
earlier valid controls remain recorded in public commit `bd4dc09`. See the
[contract, citations, attribution and qualification limits](../doc/CD-DRIVE-SAFETY.md#fpga-hirq-001-combine-simultaneous-clears-on-the-original-fpga).
Host RTL checks do not qualify physical bus strobes, crossings or games.

## Failed directory creation and immediate unmount

```sh
PYTHONPATH=tests python3 -B -m unittest -v test_fatfs_mkdir_rollback
SAROO_FIRMWARE_SAVE_PROFILE=release PYTHONPATH=tests \
  python3 -B -m unittest -v test_fatfs_mkdir_rollback
```

This compiles the actual public FatFs against independently generated FAT12,
FAT16 and FAT32 images and a synchronous file-backed block adapter. The copied
generic configuration uses stack LFN storage with its volume mutex; selected
FAT32 keeps its static LFN/nonreentrant configuration. Neither changes firmware
features. Each case preserves source hashes, logs, commands and its final image
under `tests/build/fatfs-mkdir-rollback`. Independent raw walks check both FATs,
cluster ownership, directory chains and neighboring data without trusting FSInfo.

To reproduce the defect, copy the five `Firm_MCU/FatFS` source/header inputs from
public parent `91bd560` into a separate directory and set `SAROO_FATFS_DIR` to
that copy. The 60 failed-cleanup cases must fail; 12 healthy/lookup controls
remain valid. See [the cleanup contract and limits](../doc/FATFS-SD-SAFETY.md#ssr-107-retain-a-failed-child-directory-until-cleanup-is-synchronized).
These are host block-error tests, not physical SD or Saturn qualification.
