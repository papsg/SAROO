# MCU80/FPGA80 release preparation

Public firmware downloads are planned as a matched MCU80/FPGA80 pair. This
record tracks the separate source, build and admission changes before any
installable release. It does not qualify an FPGA image for flashing or use
on a Saturn.

## FPGA build-runtime source (audit lead 40)

The [Dockerfile](../tools/fpga/Dockerfile) and
[launcher](../tools/fpga/run-quartus.sh) are direct source ports of paps-g's
private `a6f642479e2fc60c35724783108770feb5b9b8d1`. The recipe pins its
Ubuntu base, bootstrap CA package and Debian QEMU package by SHA-256. It
preserves the Debian QEMU notices in the runtime image and contains no
proprietary Quartus binaries. The
[tools guide](../tools/README.md#original-fpga-project-comparison) gives
the candidate build command and explains why rebuilding does not silently
replace the builder's accepted cached-image identity.

Validation on 3 December 2026: the two ported source files have the same
SHA-256 as their private originals; `bash -n` accepts the launcher. The
already cached, pinned amd64 image contains a byte-identical launcher, QEMU
copyright notice, package inventory and QEMU interpreter. The existing
builder still checks that image's exact ID. No new container image, FPGA fit,
firmware image or hardware result was produced by this source port.

This is a reproducibility input and build policy, not a Sega hardware
requirement. Quartus remains a caller-supplied installation governed by
[Altera's distribution terms](https://www.altera.com/downloads/fpga-development-tools/quartus-prime-lite-edition-design-software-version-25-1-linux).

## Supplemental post-fit timing review (audit lead 41)

The [timing-review script](../tools/fpga/timing-review.tcl) is a direct source
port of paps-g's private `a6f642479e2fc60c35724783108770feb5b9b8d1`.
It reports setup, hold, recovery and removal paths for every available
operating condition in a copy of a completed project. It adds no SDC exception
or external-delay assumption.

Validation on 3 December 2026: the public script's SHA-256 matches the
private source. It completed on a copied, previously built public FPGA05
project with pinned Quartus 25.1 and the cached runtime. Three operating
conditions produced twelve nonempty reports; every reported path group had
zero violations and the smallest reported slack was +0.186 ns. The copy,
complete log, reports and hash receipt are retained only in ignored
`tests/build/fpga-timing-review-20261203`. This validates the tool on that
fit, not the future FPGA80 fit or external Saturn/MCU/SDRAM timing.

## MCU ELF-to-flat-image proof (audit lead 21)

The public [MCU builder](../tools/crates/firmware-build/src/mcu.rs) now
reconstructs the entire `qualification.bin` from ELF32 ARM `PT_LOAD`
file bytes using each segment's physical load address. It compares the
zero-filled gaps as well as loaded bytes and rejects overlap, missing
extent, truncation and same-length mutations. This adapts paps-g's private
`5d39ca1492d09b80f820d34dcdbd9e6550b09ae3` retained-image check;
the public [linker script](../tools/crates/firmware-build/src/mcu-link.ld)
uses a different section order, so the private pre-text layout assertion
is not copied.

Validation on 3 December 2026: the focused test accepts a two-segment
ELF with a DTCM virtual address, ITCM load address and zero gap. It rejects
changed loaded bytes, nonzero gap bytes, a shortened image, overlapping
loads, truncated ELF data, invalid memory size and excessive header count.
All 25 firmware-build binary unit tests pass. A fresh GNU App link from
current public source succeeds with two load segments and a 60,060-byte
flat image; its receipt records `elf_flat_bytes_verified=true`. The
independent result is a host GNU build check, not an MDK binary or a
device-installed image. The broader Cargo package test also encountered
four `generic_array_hex` integration failures on the installed Rust
1.99.1 toolchain (`Formatting argument out of range`); those tests do not
exercise this MCU verifier.

The same byte proof is now available as the read-only
`firmware-build inspect-mcu-image --elf ... --image ...` command for
retained GNU App artifacts. It accepts the fresh 60,060-byte ELF/image
pair and refuses a separate same-size image with one changed load byte.
Its JSON output binds both artifact hashes. It does not independently
establish which source revision or compiler produced those artifacts;
the paired release inspector remains a separate gate.

## Conditional MCU80 startup guard (audit lead 39)

The public MCU now has an explicit `SAROO_REQUIRED_FPGA_REVISION=128` build
profile. It reads the FPGA ID and version registers before menu loading,
automatic updates or Saturn task startup. It refuses that path unless they
report `5253/1280`. The ordinary source build has no new startup check; the
`firmware-build mcu --required-fpga80` option records the requirement in its
receipt. This adapts the identity check from paps-g's private
`patches/saroo-gnu-usb.patch` without importing its USB or diagnostic code.

The guard prevents an MCU80 candidate from starting against FPGA05/06. It
does not prevent an older MCU from flashing an FPGA image and does not itself
make an FPGA80 bitstream safe to distribute. Intermediate private FPGA80
combinations failed cold boot and were rolled back. The later 24-patch
clock-retention image at private `bd0aab2e` was installed and passed scoped
boot, controller, register/cache and SD-transfer checks on one V1.38JT+R
board; private `docs/fpga-fmc-full-integration.md` and
`docs/astal-clock-reset.md` preserve those results and their limits. The
public HDL adaptation below is a different source cohort. Those private
one-board checks do not qualify a newly built public bitstream, external
timing, broad game compatibility or an unsupervised flash update.

Validation on 3 December 2026: all 25 `firmware-build` binary tests pass.
The current GNU App links both with and without `--required-fpga80`. The
ordinary 60,060-byte image is byte-identical to the pre-guard control
(SHA-256 `4b5e04e4f924cc8ccdb0e343a482f637a46f24ac53a9b01ec9e361cf0ae0e8af`).
The guarded 60,136-byte image has a different SHA-256
(`f511befe745a01debb44179dd00c7608f344906cdfa92a83fb17ab0222316175`)
and records revision 128. Its linked ARM disassembly loads both FPGA register
halfwords, compares them to `5253` and `1280`, and branches to the error LED
before the menu path when either differs. These are host build checks, not
hardware qualification.

## FPGA80 register contract and public RTL candidate (audit lead 39)

The FPGA05 public top level previously reported `1205` to the MCU and Saturn,
so the guarded MCU80 build could never start. The public source now reports
`1280` on both register paths. It also carries forward the relevant
[upstream FPGA06 register changes](https://github.com/tpunix/SAROO/blob/c31bf6192eff59533d7268dfdf6c791f11a1f7c9/FPGA/SSMaster.v):
Saturn HIRQ clear wins over a simultaneous MCU set, the FIFO read count is
20 bits with its high nibble in `FIFO_STAT[15:12]`, `ST_STAT[13]` exposes
`SS_SCLK`, and the dormant high SDRAM bank selectors follow `ST_CTRL` and
`SS_SCLK`. The public MCU's selected startup control word is `0203`, leaving
those bank selectors zero; its FIFO occupancy reads mask the high nibble.
The Saturn write bank is sampled with the existing synchronized write bundle,
and the new `SS_SCLK` capture has the same input path bound as the other bundle
members.

This adapts the installed private 24-patch FPGA80 source selected at paps-g
`bd0aab2e` and the v0.9 interface. It preserves the public tree's later
accepted reset ownership, pending Saturn write address, refresh scheduling,
read capture, FMC wait release, and cache fixes. Those later public changes
make the new public RTL and its bitstream **different** from the historically
installed private FPGA80 image (RBF SHA-256 `972de220caecbbe4b0e1b80c6874312d0b84303edd824bdab2fee94579264d3e`).
The upstream interface and paps-g corrections are credited separately from
this adaptation. Sega's [ST-162 HIRQREQ specification, §3.1 printed p. 28](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=16)
defines Saturn write-clear behavior; the exact MCU/Saturn collision priority
comes from the selected FPGA06 implementation. [ST-169 pp. 30–31](https://antime.kapsi.fi/sega/files/ST-169-R1-072694.pdf)
requires the CD block to survive a clock change, which the existing public
reset boundary retains.

The retained Icarus source archive used for host regression is paps-g's pinned
Icarus Verilog 13.0 source; it was built for this Intel Mac outside both source
repositories. The selected public and historically installed private HDL blocks
both pass the two HIRQ oracle methods. The original FPGA05 source fails both:
its simultaneous set/clear leaves `0005` instead of `0004`, and its distinct
clear/clear leaves `0001` instead of `0000`. The full-top clock/reset fixture
checks both bank selector paths and the clock status bit, as well as retained
CD state. The FMC fixture reads the `1280` version and both halves of a
20-bit FIFO count through the MCU bus; the Saturn register fixture reads the
same version through the Saturn decode.
The 46-method Python FPGA suite passed. After strengthening the FMC fixture
with the high-count register reads, its three methods passed again. Both HIRQ
methods passed for the public candidate and the selected private control.

A fresh build from 21 pinned public FPGA inputs completed map, fit, assembly,
timing analysis and conversion with no failed phase. The RBF is 124,910 bytes,
SHA-256 `4f15561b843ed7c25745d798f983f20dc076c08ce093906e5658d86de58981bc`;
it is kept as ignored build evidence, not a release asset. The fit reports
1,722 logic elements, 1,073 registers, 32,768 memory bits and 150 pins. All
39 standard constrained timing rows pass, with minimum slack +0.156 ns. A
separate copy of the completed project yields twelve setup/hold/recovery/
removal reports across three operating conditions, zero reported violations
and the same minimum slack. The compiler-input manifest remained unchanged
through the build. These are source simulation and internal fit results;
unconstrained external bus timing and this public image's behavior on a Saturn
remain unqualified.

## Read-only MCU80/menu pairing (audit lead 71)

The public `firmware-build inspect-pair` command adapts the private
`saroo-build --inspect` idea from paps-g's
`9e536dcbabfff08231f8f64a5ddbafaad2b88d06`. It checks that the ordinary
menu and the explicitly guarded MCU80 App succeeded at one clean public
source revision. It rehashes all selected source files and staged SDK inputs,
checks the MCU compiler command includes the FPGA80 guard, requires the same
reviewed overlay protocol version on both sides, reconstructs the
MCU's flat load bytes from its ELF, and repeats the menu resource check from
the retained ELF, image and font. It rejects stale or changed receipts and
relevant receipt fields and artifacts. The command only reads the supplied
build directories and source tree; its result always says `installable: false`
and reports that no FPGA image is included.
Both builds must be regenerated after any public commit, since the inspector
binds their receipts to the checkout's current revision; uncommitted selected
firmware-source changes also refuse.

The pinned Yaul Docker image was present locally by immutable image ID but
not by its old registry-qualified name. The menu builder now uses that same
immutable ID with `--pull=never`, allowing offline builds without changing the
compiler image. This is the narrow build prerequisite for exercising the
pair inspector.

Validation on 3 December 2026: all 27 binary unit tests pass. Fresh GNU App
and menu builds from public `d207ed3` pass the inspector with 169 MCU and 52
menu input pins, a 60,136-byte MCU image and 488,770-byte menu image. A stale
menu receipt, a same-size menu-image mutation, a changed revision field, a
same-size MCU-image mutation and a changed staged MCU source each refuse.
The output's artifact hashes bind that **host pair** only. The separate
FPGA80 source candidate above is not included in this inspector. Its new
image, guarded flash method, external timing and Saturn behavior remain
unqualified; this is not a downloadable firmware release.

## Read-only FPGA80 fit binding

`firmware-build inspect-pair` now accepts `--fpga FPGA_BUILD_DIR`. It rechecks
the completed five-stage fit against all 21 current public FPGA inputs and
their staged copies, the exact pinned build runtime and compiler-input
manifest, the generated QSF/SDC settings, six complete artifacts and every
reported constrained timing row. The RBF is hashed from the build directory;
both MCU and Saturn revision decode locations in the matched HDL must report
`1280`. The optional argument only adds a read-only consistency check. The
command always reports `installable: false` and creates no flash package.

Build a guarded MCU80 App and ordinary menu from the same clean public HEAD,
then pass those two build directories and a completed FPGA80 fit:

```sh
tools/target/release/firmware-build inspect-pair --repo "$PWD" \
  --mcu tests/build/MCU80-CANDIDATE --menu tests/build/MENU-CANDIDATE \
  --fpga tests/build/FPGA80-CANDIDATE
```

On 3 December 2026, a clean public `0870dbe` MCU/menu pair and the earlier
FPGA80 fit pass with 169/52/21 source pins. The guarded MCU image is 60,136
bytes with SHA-256
`f511befe745a01debb44179dd00c7608f344906cdfa92a83fb17ab0222316175`;
the menu is 488,770 bytes with SHA-256
`ad013b61287f1a21536657f6f214225972fc9714b8d606775ac31c7762b3f311`;
the RBF is 124,910 bytes with SHA-256
`4f15561b843ed7c25745d798f983f20dc076c08ce093906e5658d86de58981bc`.
The original two-artifact invocation still passes with no FPGA input.

Eight controls against a copy of that FPGA build each refuse: a same-size RBF
byte change, changed staged HDL, changed compiler manifest, missing fit phase,
false timing success, negative-zero timing slack, changed runtime identity and
changed QSF additions. The unmodified copy passes again. The controls are
reproducible by copying the fit directory, changing only the named input and
rerunning the command above; they do not modify the source checkout or
original fit. The Rust binary's 27 unit methods pass. This does not establish
external bus timing, power-cycle behavior, upgrade safety, or game support.

## Restricted FPGA80 transition candidate

The original updater reads only `/SAROO/update/SSMaster.rbf`. The guarded MCU80
App now disables that unverified updater and admits only
`/SAROO/update/SSMaster80.rbf` in a restricted boot path on MCU-visible FPGA05
or FPGA06 (`5253/1205` or `5253/1206`). Other revisions stop before menu,
game and serial-shell startup; `5253/1280` enters the ordinary guarded path.
The new filename is an operational separation from the original updater, not
a way to authenticate a file after someone renames it.

The transition stages the complete 124,910-byte RBF in otherwise unused AXI
SRAM and checks SHA-256
`4f15561b843ed7c25745d798f983f20dc076c08ce093906e5658d86de58981bc`
before unlocking flash. It bit-reverses each byte for Altera active-serial
programming, pads the 31-sector write extent with `FF` and checks that encoded
extent's SHA-256
`6701d6e4ab85ebdc2f7b62cdc26641f7eaff06dc5df4a5ab2d085f858c0fa2ce`.
The pair inspector checks these source pins against the selected completed
FPGA build. The flash path accepts only the observed SST25VF080B legacy/JEDEC
IDs and protected status `1C`. Its byte-program commands follow the
[SST25VF080B datasheet](https://ww1.microchip.com/downloads/en/DeviceDoc/20005045D.pdf).
The board-specific recovery evidence is retained outside this public tree.

The MCU reads the 128 KiB flash extent twice before mutation, hashes every
preimage sector, refuses an erased first sector, then creates, syncs and reads
back `/SAROO/update/SSMaster80.attempt`. An existing marker stops another
automatic attempt. For each changed sector it checks the original sector,
erases, checks the blank result, programs one byte per command and compares
the full sector. It compares the complete changed extent twice, checks that
the next 4 KiB stayed unchanged, restores `1C` protection and parks until a
physical power cycle. No automatic write retry follows a failure. A torn or
lost SD marker cannot replace an independent recovery method.

`tests/test_fpga80_upgrade.py` fault-injects the production transition logic
with a reproducible synthetic RBF. Passing `--rbf` additionally exercises the
exact public FPGA80 candidate. It covers SHA vectors, wrong or short files,
short reads, failed closes and marker sync/readback, unsupported revisions and
flash identities, changed/failed preimage reads, interrupted erase/program,
failed programmed-sector readback and refusal of a second attempt. The same
command also runs a byte-level SST25 model against the production SPI command
sequence, including ID, status protection, fast read, sector erase, single-byte
program and readback. These are host checks, not a physical flash qualification.

The selected board's latest record reports FPGA80 already installed, so it
cannot exercise the older-FPGA transition without first replacing a working
image. The archived independent direct-SPI recovery writer was proven on this
board, but its write admissions are pinned to historical flash images. It is
not a recovery writer for a newly read preimage or this public candidate.
Moreover, the public MCU80 build does not provide the private USB RAM-loader
transport used by that writer; a RAM-only MCU80 trial would have to preserve
the installed USB-capable firmware, or use a separate programmer. Before any
physical write, identify a compatible older-FPGA cart, verify independent
read-only access with its FPGA held in reset, save two matching complete current
flash reads, and prepare and verify a recovery writer for that exact preimage
or a working external programmer. No installation instructions or upgrade
artifact are published from this host result.
