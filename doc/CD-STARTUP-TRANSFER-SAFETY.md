# CD startup, transfer and save metadata safety

## Stop the stock disc console on failed setup or stalled progress

Adapted from paps-g `63e0e2b4`, `544f2b10` and `56980390` (audit entries
24, 26 and 76). The stock serial-console authentication and status loops
now return `-3` after ten seconds without completion. That limit is a SAROO
operational policy; it is not a Sega optical-drive maximum. The console's
CD-block check stops at the first failed abort, initialize, DataEnd or
selector-reset command. Its file-test and `cd_cmd` routes stop before
displaying a TOC if initialization or GetTOC fails. Successful command order
and the normal game-launch path are unchanged.

Sega defines the drive states and command-result handling in [CD Communication
Interface ST-162-062094, §4.1, printed pp. 33–35](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=21)
and [§8.2.1, functions 1.7 and 1.10, printed pp. 78–81](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=66).
Run `python3 tests/test_menu_cd_queries.py` to exercise the extracted
production functions with setup failures, successful controls, stalled waits
and counter wrap. The SuperH menu also builds with the pinned local Yaul
image. These host checks do not qualify physical-drive timing.

## Read subcode safely after a drive stop

Adapted from paps-g `555eb231` (MCU-CDC-018) for the public v0.8-derived
firmware. A seek to home reports track `0xff`. The preceding
[`dc5e079` implementation](https://github.com/papsg/SAROO/blob/dc5e0798b4992b4afb59641581da2daf5ebda615/Firm_MCU/Saturn/saturn_cdc.c)
used that byte to index the track table. It also signaled data-ready for
unsupported subcode types without starting a transfer.

Sega permits Q queries in every drive state and defines the invalid report
after a seek to home. Q carries ten bytes and R–W carries one twelve-word
pack. [CD Communication Interface User's Manual (CD Part), §§4.2–4.3,
archive page 4 of 19](https://docs.exodusemulator.com/Archives/SSDDV25/segahtml/prgg/sysg/cdif/hon/p04_10.htm),
[§§7.2.4–7.2.5, archive page 8 of 19](https://docs.exodusemulator.com/Archives/SSDDV25/segahtml/prgg/sysg/cdif/hon/p07_11.htm).

The MCU uses the existing checked track lookup. With no valid track it
returns `0xffffff` in the relative-position field and retains the other
report fields. Q and available R–W requests publish one transfer after
forming the reply. An active transfer or empty R–W queue still returns
WAIT. An idle unsupported request returns REJECT without signaling data-ready.

```sh
python3 -B -m unittest discover -s tests -p test_cdc_drive.py -k subcode -v
SAROO_CDC_PROFILE=release python3 -B -m unittest discover -s tests -p test_cdc_drive.py -k subcode -v
make -C tests check-cdc-command-buffer
```

Run the first command with `SAROO_CDC_DRIVE_DIR` pointing at the parent
commit's `Firm_MCU/Saturn` source to reproduce the failures. The parent
fails the stop transition, track validation and unsupported-type checks.
It passes the valid-payload control. The port passes all four under
ASan/UBSan and O2, including all track bytes for every table capacity
from 1 through 99, all type bytes with busy and empty ownership controls,
and 6,144 valid Q payloads. The full CD group passes 163 methods, including
1,179,648 complete replies in the register fixture.

The [GNU MCU App build](../tools/README.md#original-mcu-app-compilelink-check)
loads 63,212 bytes with 2,324 bytes of ITCM space and 60,216 bytes of
static DTCM. The tracked build inputs match the verified source. FIFO start
and scheduling are modeled in the host fixtures. Physical report timing,
multisession subcode and the original MDK build remain unqualified.

## Propagate CD query and authentication failures

Adapted from paps-g `544f2b10` (SATURN-CD-002). A CMOK timeout can
return before `cdc_cmd` fills its response. A WAIT or REJECT response
also carries a command error. Twelve menu queries now return that error
before reading the response or assigning caller outputs. Status and
hardware-info queries retain their optional output pointers. Existing
callers that consumed query values unconditionally now check the result.
Sega defines WAIT and REJECT as distinct from an accepted command and
describes report validity separately from command success. [CD Communication
Interface User's Manual (CD Part), §7.2.5(2), (4), archive page 8 of 19](https://docs.exodusemulator.com/Archives/SSDDV25/segahtml/prgg/sysg/cdif/hon/p07_11.htm#no5_0).

Disc authentication checks sector-size setup before calling the existing
relocated routine. After setup succeeds, it attempts to restore normal
sector size on success, status failure, or a report that the drive is
open or empty. It preserves the first error and returns a cleanup error
when the earlier steps succeed. The ordinary device-authentication wrapper
also returns command and status-query failures. The authentication command
sequence and successful query decoding follow the existing public firmware.

```sh
python3 -B -m unittest discover -s tests -p 'test_menu_cd*.py' -v
SAROO_MENU_CD_PROFILE=release python3 -B -m unittest discover -s tests -p 'test_menu_cd*.py' -v
```

Set `SAROO_MENU_CD_SOURCE` to the preceding commit's `Firm_Saturn`
directory for the baseline. Four of the five query methods fail there
and the valid-decoding control passes. All 13 CD query and player methods
pass in both profiles. The fixtures include 3,072 valid decode
combinations, distinct command failures and cleanup precedence. They
script CD responses and model the relocated call.

The [SuperH menu build](../tools/README.md#isolated-firmware-qualification)
links 80,452 code/data bytes, up from 80,308, and 9,240 BSS bytes into the
488,770-byte padded image. Hardware authentication, recovery from a
failed size command and the duration of the existing waits remain unqualified.

## Refresh comment and language on save overwrite

Adapted from paps-g `d00d9efe` (SATURN-SAVE-007). The save writer updated
date and payload on an overwrite but set the comment and language only
on creation. It now copies all ten comment bytes and the requested
language on every admitted write, including a matching retry. Directory
link creation remains conditional. Sega defines both fields in the
directory input and describes overwriting through the `BUP_Write` flag.
[System Library User's Guide, ST-162-R1-092994, Backup Library §2.1,
printed p. 42](https://antime.kapsi.fi/sega/files/ST-162-R1-092994.pdf#page=47),
[§2.3 function No. 5, printed p. 45](https://antime.kapsi.fi/sega/files/ST-162-R1-092994.pdf#page=50).

The Policenauts report supplied a relevant comment change from
`Autosave  ` to `Autosave10`. The fixtures use generated data with
that comment shape. The report remains open and the game’s disc change
remains unqualified. [Upstream issue #71](https://github.com/tpunix/SAROO/issues/71).

```sh
make -C tests check-firmware-save
python3 -B -m unittest discover -s tests -p test_mcu_save_api.py -v
```

Repeat both commands with `SAROO_FIRMWARE_SAVE_PROFILE=release`. Use
`SAROO_GAME_SAVE_SOURCE` to run either fixture against the preceding
`game_save.c`. The parent fails 23 overwrite cases and ten
matching retries with changed metadata. Eleven rejected writes leave
both archive images untouched on the parent and port. The port covers
both backup devices, same-size and resized writes, full and padded
comments, neighboring records and preservation of every other byte on
metadata-only writes. The coupled fixture uses the public MCU and FatFs
code with scripted I/O failures. It verifies a retry through the
existing pending-write path.

The SH-2 build retains 80,452 code/data bytes, 9,240 BSS bytes, and
a 44-byte direct `write_pending` frame. Physical backup timing,
power-loss recovery and the reported game transition remain unqualified.

## Bound CD transfers and preserve failures

Adapted from paps-g `4f7cd16b` (SATURN-CD-003). The preceding reader
rounded 405 bytes to 408 and could store a longword at an unaligned
address. It also returned the requested size after failed setup,
Get/Delete or DataEnd commands. The port copies the exact requested
extent, retaining the aligned bulk path and using the 16-bit FIFO for
tails or unaligned destinations. It propagates the first failed command.
If a reply requests a transfer and DRDY times out, the command layer
attempts DataEnd once and returns the original timeout. [Sega CD
Communication Interface, ST-162-062094, DATATRNS, printed p. 27](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=15),
[§3.4, printed p. 32](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=20).

Size mode zero can yield 2,048-byte or 2,324-byte sectors. The reader
keeps the existing 2,048-byte slice per sector and checks the full word
count produced by the public SAROO CD block, including after a partial
final copy. File information accepts one complete 12-byte record for a
single file or at most 254 complete records for an all-files request.
The public function still returns zero on success, and an all-files
caller supplies storage for 254 records. The existing enumeration path
uses the received count. [Sega §8.2.1 No. 1.10, printed p. 81](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=69),
[§8.2.7 Nos. 7.1 and 7.4, printed pp. 95–96](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=83),
[§8.2.8 No. 8.4, printed p. 100](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=88).

The existing Kaitei Daisensou music hook copies data only after the
entire preload succeeds. A failed preload or a new hook installation
clears validity. [Original byte reader](https://github.com/tpunix/SAROO/commit/e39289ae99472913891384786e535d121e301ae1),
[original music hooks](https://github.com/tpunix/SAROO/commit/8928b7da7311edb65b7b2d0e9fd1989cc25c4202).

```sh
python3 -B -m unittest discover -s tests -p 'test_menu_cd*.py' -v
SAROO_MENU_CD_PROFILE=release python3 -B -m unittest discover -s tests -p 'test_menu_cd*.py' -v
```

The preceding source fails eight of nine transfer methods, including
the end sentinel in the 405-byte case. The ordinary command control
passes. Use `SAROO_MENU_CD_SOURCE` to reproduce against that source.
The port passes all 22 transfer, query and player methods under
ASan/UBSan and O2. The transfer fixture covers four alignments, both
sector layouts, every 16-bit file-info word count, error precedence
and the music preload lifetime.

The SH-2 menu links 80,756 code/data bytes (+304) and 9,244 BSS
bytes (+4). The padded image stays at 488,770 bytes. Failed reads can
already have written some destination bytes. Physical FIFO behavior,
disc timing and game music remain unqualified.

## Stop CD startup after failed initialization

Adapted from the production loader portion of paps-g `56980390`
(SATURN-CD-003). The loader preserves the existing order of Abort File,
DataEnd, selector reset, sector-size setup and hardware query. It now
returns the first error. The direct boot entry stops before reading the
initial program or preparing its ROM. The physical CD-player callback
uses its existing failure result and clears its stage so a later call
starts initialization again. The callback also clears its stage when
it observes OPEN or NODISC, preventing a new disc from inheriting
the previous disc's authentication progress.

Sega distinguishes those two drive states and documents hardware info
and DataEnd as separate commands with return codes. The public loader
retains its existing sequence and queries hardware info for its side
effect, using the optional output from the query contract above.
[Sega ST-162-062094, §4.1 Table 4.1, printed p. 33](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=21),
[§8.2.1 Nos. 1.4 and 1.10, printed pp. 77 and 81](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=65),
[original physical player callback](https://github.com/tpunix/SAROO/commit/a7f540030a54ed34bb892780f7de61c574cf43c0).

```sh
python3 -B -m unittest discover -s tests -p 'test_menu_cd*.py' -v
SAROO_MENU_CD_PROFILE=release python3 -B -m unittest discover -s tests -p 'test_menu_cd*.py' -v
```

The preceding source fails four of the six startup methods. Both
successful-path controls pass. Use `SAROO_MENU_CD_SOURCE` to select
that source. The port passes all 28 CD methods under ASan/UBSan and
O2, including 90 failed boot combinations across launch types and
save modes, 15 player initialization failures, and 36 open or empty
drive transitions. The fixtures also retain the authentication and IP
read retry counts and the non-game player fallback.

The SH-2 menu links 80,772 code/data bytes (+16) and 9,244 BSS bytes.
Physical BIOS transitions, real drive timing and game boot remain
unqualified.

## Gate BIOS handoff on executable request admission

Adapted from paps-g `d3d124d3` (SATURN-CD-003). The direct boot path
now checks the directory change and its completion before requesting
the executable. It checks admission of the asynchronous file read
before copying final BIOS metadata, setting the entry pointer and
installing the execution hooks. Each failure returns the original
command error. The successful command arguments, controller
suspend/resume pair and BIOS return value are preserved. [Sega
ST-162-062094, §8.2.8 Nos. 8.1 and 8.5, printed pp. 99–100](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=87),
[original boot integration](https://github.com/tpunix/SAROO/commit/a7f540030a54ed34bb892780f7de61c574cf43c0).

```sh
python3 -B -m unittest discover -s tests -p 'test_menu_cd*.py' -v
SAROO_MENU_CD_PROFILE=release python3 -B -m unittest discover -s tests -p 'test_menu_cd*.py' -v
python3 -B -m unittest discover -s tests -p test_menu_rom.py -v
```

Use `SAROO_MENU_CD_SOURCE` to run the handoff fixture against the
preceding source. The parent fails three of the five handoff methods.
Its healthy handoff and early-failure controls pass. The complete
boot-caller fixture runs the actual directory and file-read wrappers,
checks 120 earlier failure combinations and 36 late failures, and
checks publication and a successful retry. It maps RAM and models
the CD and BIOS calls. All 33 CD methods pass under ASan/UBSan and O2,
and all five companion-ROM methods pass.

The SH-2 menu links 80,788 code/data bytes (+16) and 9,244 BSS bytes.
Earlier IP, ROM and save preparation may already have run when a
late command fails. The checks cover admission, with physical BIOS
execution, asynchronous read completion and hardware recovery still
unqualified.
