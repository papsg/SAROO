# Private-to-public port completeness follow-ups

These entries close thirty-four selected gaps and identify one duplicate from
the private development history.
The purpose of this ledger is to show what was ported into public `main`,
including test-only changes. It does not rank findings by whether a current
hardware failure has been observed. Original SAROO work remains credited to
its contributors; the private changes below were made by paps-g. The commit
IDs in the private column identify development provenance, not public GitHub
commits.

| Audit lead | Private source | Public commit | Ported behavior |
| --- | --- | --- | --- |
| 4 | `d5cb72ea` | [`67749e5`](https://github.com/papsg/SAROO/commit/67749e5) | The coupled backup/FatFs fixture checks recovery on the next ordinary request, without a test-only file reopen. |
| 6 | `74999ab0` | [`f35c6b7`](https://github.com/papsg/SAROO/commit/f35c6b7) | The same coupled fixture carries tagged save commands and replies through actual FatFs failure/retry cases. |
| 7 | `11836b8c` | [`61e15c3`](https://github.com/papsg/SAROO/commit/61e15c3) | Pair five 64-byte title-hash boundary patterns with actual cover lookup, image display and cache reuse on FatFs media. |
| 8 | `3c773b0d` | [`6fbe3b5`](https://github.com/papsg/SAROO/commit/6fbe3b5) | Independently inspect complete SJR1 record bytes beyond the C decoder and CRC checks. |
| 9 | `6ff1e686` / `d4847f56` | [`37909b3`](https://github.com/papsg/SAROO/commit/37909b3) | Restart real FatFs/SJR1 operations at ordered whole-sector cuts and verify complete old or new archives. |
| 10 | `e4fe5cff` | [`fdee486`](https://github.com/papsg/SAROO/commit/fdee486) | Exercise all public backup entries while a transport owns the command lease, and route actual menu formatting through its owned output. |
| 11 | `d2a451fe` | [`33c9796`](https://github.com/papsg/SAROO/commit/33c9796), [`0aecb46`](https://github.com/papsg/SAROO/commit/0aecb46) | Test eight selected save-session scenarios against the actual MCU file owner and FatFs on FAT32/exFAT, including null/empty revocation, initializer admission, legacy capability and key aliases. |
| 12 | `139fd48f` | [`9470128`](https://github.com/papsg/SAROO/commit/9470128) | Couple the selected menu channel, command gate, MCU dispatcher and foreground loop for rapid selection and progress under busy/error conditions. |
| 14 | `5b7729cc` | [`ef8d90e`](https://github.com/papsg/SAROO/commit/ef8d90e) | Couple the selected menu launch channel and save session to the actual MCU disc loader, save owner and FatFs for launch, refusal and recovery cases. |
| 15 | `b57a578a` | [`73e7585`](https://github.com/papsg/SAROO/commit/73e7585) | Pair real FatFs ROM staging and save binding with the selected BIOS launch, late copy and companion callbacks. |
| 18 | `0b8d2172` | [`5109b25`](https://github.com/papsg/SAROO/commit/5109b252dc2c2ac83f9758bcd442d3c2cb7873a3) | Compile-time admission for the retained file-range marker. |
| 20 | `b4ba2dbf3` | [`9391405`](https://github.com/papsg/SAROO/commit/9391405fe161f2e50a9f96e99c09f13f66a3fc5a) | The CD file-end test accepts EFLS without requiring PEND. |
| 27 | `afb17879` | [`b64aa34`](https://github.com/papsg/SAROO/commit/b64aa34) | Exercise the bounded menu preview drain with two previews, partial progress, timer wrap, completion priority and idle/foreign ownership. |
| 30 | `6b728c6d` | [`0978859`](https://github.com/papsg/SAROO/commit/0978859) | Sweep resolved archive identity through every first-sector directory position and later cluster positions. |
| 34 | `d9ac2b5d` | [`1baf73a`](https://github.com/papsg/SAROO/commit/1baf73a), [`7244869`](https://github.com/papsg/SAROO/commit/7244869) | Check numeric address aliases and protected metadata/payload input refusal across ready, recovery and pending journal states. |
| 35 | `cb2f9716` | [`d791f6e`](https://github.com/papsg/SAROO/commit/d791f6e), [`8c39e7c`](https://github.com/papsg/SAROO/commit/8c39e7c) | Cover the full selected backup API argument matrix in the direct-source binding, then verify each guard class, pending recovery and complete directory capacity through the real MCU archive owner and FatFs. |
| 36 | `bc592d82` | [`0bbf76b`](https://github.com/papsg/SAROO/commit/0bbf76b) | Sweep actual console/save request bodies through every reply word and check nested diagnostic-fault quarantine. |
| 38 | `dfa2f1d1` | [`cd67b05`](https://github.com/papsg/SAROO/commit/cd67b05) | Combine the selected MCU handler and Saturn command gate across reset cut points and inherited requests. |
| 48 | `b483124c` / AUD-RES-019 | [`2300cde`](https://github.com/papsg/SAROO/commit/2300cded240641a4239959998865be9a88068072) | Register deferred thread-flag processing at its existing ISR producer, not at every thread creation. |
| 49 | `b483124c` / AUD-RES-023 | [`4af6042`](https://github.com/papsg/SAROO/commit/4af6042958366713f03ca46b97e3c5651f6f921e) | Gate six empty RTX timeout events in the GNU App, with recorder and custom-hook refusal. |
| 50 | `8da2769d` / AUD-MCU-029 | [`a5b3324`](https://github.com/papsg/SAROO/commit/a5b3324c2792ab77d27d059d74f6964c9417311f) | Preserve the exFAT short-FAT cross-owner write witness and its valid and guard-disabled controls. |
| 51 | `495794eb` / MCU-FS-006 | [`e5f585e`](https://github.com/papsg/SAROO/commit/e5f585e7d9888ee4b79d90dce37c728f057847d2) | Assert that a completed FAT32 seek prefix survives a later read failure and close, with a source-local inverse control. |
| 52 | `482d27d8` / SATURN-CD-004 | [`bcca664`](https://github.com/papsg/SAROO/commit/bcca664c50cae56706ea9beeffa90569c8b53550) | Couple the actual menu reader and Kaitei preload to selected MCU GETDEL/DataEnd and FIFO words, with a strict-count inverse control. |
| 53 | `d30feb38` / SSR-026 | [`ed872c4`](https://github.com/papsg/SAROO/commit/ed872c439a0528f47d15f9adeb7dfe93df2bb922) | Extend the public first-file compiler fixture with mapped attribute/interleave/root layouts and malformed-source refusals. |
| 54 | `99cc7e7e` / SSR-035 | [`4a75b46`](https://github.com/papsg/SAROO/commit/4a75b4674235343c47bd2b3a0abcd82aee46746f) | Compare the selected SD sector wrapper with an independent transfer/copy event oracle across the historical matrix. |
| 55 | `7b490a72` / SSR-036 | [`44a424f`](https://github.com/papsg/SAROO/commit/44a424f) | Exercise the selected full CD worker and command handoff against fragmented FAT32, including an old-phase inverse control. |
| 56 | `0dce8f0c` / SSR-102 | [`c0a94a2`](https://github.com/papsg/SAROO/commit/c0a94a2) | Sweep every early-NUL position in the browser MEMS name identity test, with equal-padding and divergent-padding cases. |
| 57 | `99d0b565` / SSR-107 | Covered by [lead 51](https://github.com/papsg/SAROO/commit/e5f585e7d9888ee4b79d90dce37c728f057847d2) | The accepted seek extent and source-local old-growth inverse are already in the public growth fixture; no duplicate port. |
| 58 | `20c97a9d` / SSR-158 | [`eaacf50`](https://github.com/papsg/SAROO/commit/eaacf50) | Compare the full guarded menu framebuffer after actual multi-glyph rendering with supplementary characters and explicit fallback squares. |
| 59 | `14edd9cd` / SSR-165 | [`ecf3764`](https://github.com/papsg/SAROO/commit/ecf3764) | Bound the five-gigabyte exFAT seek fixture while checking every ordered zero sector, marker and neighbor. |
| 69 | `32afb69a` / SSR-045 | [`648caff`](https://github.com/papsg/SAROO/commit/648caff) | Check save-tool listing counts against independent allocation bitmaps and stored free counts, including legacy 129-byte and 65,280-byte boundaries. |
| 63 | `e7ed50b6` | [`f863631`](https://github.com/papsg/SAROO/commit/f8636319197f072b6e4dc00643422c27800a60d1) | MCU `%s` formatting scans only bytes that can affect output or right alignment. |
| 65 | `33b51a8c` | [`ed9dd8e`](https://github.com/papsg/SAROO/commit/ed9dd8e3661f40435d6305bec9698b5d266fa8ee) | CD-player handoff resets nine UBC registers through the existing volatile register definitions. |
| 66 | `33b51a8c` | [`64f386a`](https://github.com/papsg/SAROO/commit/64f386a1d6c86fa40f5a465bae71c4ec18875fde) | The same handoff zeros the divider control through a volatile 32-bit register definition. |
| 67 | `807567a7` / SSR-095 | [`be522ba`](https://github.com/papsg/SAROO/commit/be522ba87333cd1f758db79688baae08fe1cbe54), [`32986bf`](https://github.com/papsg/SAROO/commit/32986bf5b57812c65e938089314f89a4f0dfba79) | Failed-close retry and the combined startup/disc/save regression are ported. |

## Lead 4: ordinary backup request recovers a latched MEMS file

Adapted from paps-g's private `d5cb72ea` test change. The public MCU already
has the file reopen and archive identity check. Its old coupled API test
instead reopened the file directly in the harness after an injected disk
error, leaving that ordinary request path untested. The fixture now writes
only the two `SaroMems` signature words in canonical archive byte order when
crossing from the host's Saturn API representation to MCU storage. It converts
those words back after a file reload; the rest of the backup structures keep
the existing host representation. A failed header write restores the menu's
pending header bytes.

The updated test injects both a read error and a write error, then requires
the next ordinary backup call to recover while retaining the pending payload
and neighboring save. It makes no direct file close/open call. The [Sega Backup
Library §§2.1–2.3](https://antime.kapsi.fi/sega/files/ST-162-R1-092994.pdf)
describes the game-facing backup calls; `SaroMems` byte order and this host
transport seam are SAROO-specific, not Sega requirements.

Run `python3 -B -m unittest discover -s tests -p test_mcu_save_api.py -v` and
repeat with `SAROO_FIRMWARE_SAVE_PROFILE=release`. All seven coupled methods
pass in both ASan/UBSan and optimized O2 profiles. All 19 related disc/save
session methods pass under ASan/UBSan. In an ignored build copy, suppressing
the bridge makes both injected cases fail; separately changing the extracted
MCU `save_ready` to refuse a latched disk error makes the write case fail at
the next ordinary write and the read case at the next ordinary read. This
checks that the new assertion depends on automatic recovery. It is a host
test, not a physical Saturn or power-loss qualification. Tagged command
coverage follows separately in lead 6.

## Lead 6: tagged save acknowledgments across actual FatFs failures

Adapted from paps-g's private `74999ab0` after the lead 4 signature bridge.
The coupled API fixture now strips the SAROO acknowledgment bit when
dispatching an MCU save command, then returns that bit with the command
result. Tagged cases assert that every request really carried the bit; the
original untagged cases assert its absence. A single shared test definition
replaces the duplicate in the disc/session fixture. The selected firmware
already implements this acknowledgment protocol; the change is to host tests
only. See [save-generation and command completion](SAVE-GENERATION-RECOVERY.md)
for the production protocol and its separate source-connected checks. The
tag bit is SAROO protocol, not a Sega backup-library requirement.

The new method covers 14 combinations: both backup devices, three commit or
delete cases with write and synchronization failures, and MEMS read/write
recovery after a latched disk error. Before the test transport was adapted,
all 14 tagged cases failed at its legacy opcode assertion before the requested
failure/retry scenario. With the adaptation, all eight coupled API methods
pass under ASan/UBSan
and at O2, including the existing untagged cases. All 19 related disc/save
methods pass; the four executable acknowledgment methods also pass, while the
optional RTL method is skipped when Icarus Verilog is unavailable. Run
`python3 -B -m unittest discover -s tests -p test_mcu_save_api.py -v` and
repeat with `SAROO_FIRMWARE_SAVE_PROFILE=release`; run the related suites
with `test_mcu_save_disc.py` and `test_save_ack.py` as the `-p` patterns.

The coupled fixture models the command transport and still compiles the
compatibility backup path; separate tests cover the standard generation
decoder and journal binding. These host results do not qualify physical
transport timing, power loss or Saturn behavior.

## Lead 7: full title hash through artwork lookup and cache

Adapted from paps-g's private `11836b8c93ea36c8463f974220967f21bb2532f3`.
The public firmware already hashes the complete 64-byte disc-IP title for
cover matching, and the standalone hash fixture checks its arithmetic. The
missing coupled case now writes each expected hash into a cover index on
synthetic FatFs media, asks the selected cover reader to match five title
patterns, checks the decoded image and displayed pixels, then requests the
same cover again. The second request must reuse the cached result without
another file read or disc-IP lookup. Existing malformed-header tests provide
the nonmatching control. This port changes no firmware behavior.

Run `python3 -B -m unittest discover -s tests -p test_mcu_save_cover.py -v`
and repeat with `SAROO_FIRMWARE_SAVE_PROFILE=release`. All thirteen integration
methods pass, including the new method's five cases, in both profiles. The
standalone four-method hash suite
also passes in both profiles with `-p test_cover_hash.py`. These checks use
host-generated media and do not qualify physical SD, display timing or Saturn
behavior. The title hash and cover index are SAROO-specific; Sega has no
applicable specification for this lookup.

## Lead 8: independent complete SJR1 wire oracle

Adapted from paps-g's private `3c773b0d`. The selected public journal core
and its C tests already validate the SJR1 record through the production
decoder. The public Python oracle checked header metadata and independent CRCs
but did not inspect the remaining bytes. It now verifies the reserved header
region, all 485 descriptors across four output modes, distinct and expected
archive offsets, record lengths, every payload byte and the exact record end.
These checks read the emitted bytes independently of the C decoder. SJR1 is
a SAROO journal format defined by [the source contract](../Firm_Saturn/save_journal.h);
there is no Sega manual rule for its private byte layout.

Run `python3 -B -m unittest discover -s tests -p test_save_journal_core.py -v`:
all three methods pass under ASan/UBSan. The focused wire method also passes
at O2 with `SAROO_SAVE_JOURNAL_PROFILE=release`. This ports test-oracle depth,
not a firmware change or physical power-cut qualification.

## Lead 9: real-FatFs ordered-sector interruptions

Adapted from paps-g's private `6ff1e686082560d5e64c087ac85ab4a4404fc826`
and `d4847f56c97bb4b13d5cd3fde7ac660c1673a3c6`. The new test links the
selected [SJR1 record core](../Firm_Saturn/save_journal.c) and
[FatFs](../Firm_MCU/FatFS/ff.c) to a host file-backed sector device. Each
interruption exits the process immediately after a whole 512-byte sector is
persisted. A new process mounts the same FAT32 image, recovers the journal and
checks that the primary archive is entirely old or entirely new while a
neighboring file remains byte-for-byte intact. An independently parked active
journal also undergoes recovery cuts and retries. The fixture bounds each
journal read to `SJ_REPLAY_BYTES` and includes no-cut publication/recovery
controls.

Device 0 tests all 278 publication and 131 recovery sector cut points. The
larger device 1 tests 146 of 2,047 publication sectors and 73 of 979 recovery
sectors, including each traced I/O boundary and regular interior samples.
Both methods pass ASan/UBSan and O2. Run
`python3 -B -m unittest discover -s tests -p test_save_journal_sectorcuts.py -v`
and repeat with `SAROO_SAVE_SECTORCUT_PROFILE=release`. This is a host
whole-sector durability model for SAROO's private journal protocol. It does
not simulate torn sectors, SD-controller caches, physical power removal or a
Saturn game's save API.

## Lead 18: retained file-range marker

The file-range fix from paps-g's private `0b8d2172` was already present in
public firmware, but its compile-time guard was omitted. The guard requires
`PLAY_RANGE_FILE` to fit in the `u8` endpoint-state field and avoid its low four
bits, which encode the two retained endpoint types. This preserves the
representation used to implement the disc-default range after file access;
see the [Sega CD Communication Interface, §6.2.3(3)](https://docs.exodusemulator.com/Archives/SSDDV25/segahtml/prgg/sysg/cdif/hon/p06_10.htm).
The selected marker remains `0x10`; this port changes no firmware behavior.

The source-connected CD drive fixture passes 58 methods (one optional Icarus
method skipped), and the play-continuity fixture passes 19 methods under
ASan/UBSan. Compiling the extracted definition and assertion accepts `0x10`
and rejects both an overlapping `0x04` and an out-of-byte `0x100`. The GNU
MCU App links at 60,276 load bytes with 5,260 ITCM bytes free, unchanged from
the preceding public build. These are host/build checks, not Saturn tests.

## Lead 20: CD file-end assertion

The corrected assertion follows the [Sega CD Communication Interface,
§6.2.2(5)](https://docs.exodusemulator.com/Archives/SSDDV25/segahtml/prgg/sysg/cdif/hon/p06_10.htm)
and [§8.2.8, CDC_ReadFile](https://docs.exodusemulator.com/Archives/SSDDV25/segahtml/prgg/sysg/cdif/hon/p08_18.htm):
EFLS marks file completion. PEND remains observed by the fixture but is not
required for that event. All 13 XA test methods pass. The no-PEND valid
control passes; the no-EFLS control fails as expected. This port changes a
test, not firmware behavior.

## Lead 48: RTX thread-flag callback registration

The private AUD-RES-019 work by paps-g (`b483124c`) removed the thread-flag
callback assignment from every successful thread creation. Public
`isrRtxThreadFlagsSet` already registers that callback before it reserves a
deferred queue slot, with a compiler barrier before publication. Removing the
constructor assignment therefore preserves callback delivery when a caller
uses the ISR thread-flag API, while allowing a normal image with no such
caller to omit the callback. The underlying provider is Arm's
[CMSIS-RTX 5.5.1 thread implementation](https://github.com/ARM-software/CMSIS_5/blob/b5f0603d6a584d1724d952fd8b0737458b90d62b/CMSIS/RTOS2/RTX/Source/rtx_thread.c);
the source adaptation remains credited to paps-g.

The selected QEMU thread-flag contract passed before and after this change.
After the change it also passed the normal scenario, the paired scenario with
atomic mode 0, and the paired scenario with LTO and atomic mode 1. The paired
LTO run reported 32 cases, zero lost wakeups, 16 refusals, 16 valid controls
and 16 retries. These runs cover the selected callback, queue and waiter paths
on a Cortex-M7 model; they do not measure physical interrupt latency.
The GNU App load falls 60,276→60,148 bytes, with static DTCM unchanged at
50,392 bytes. `osRtxThreadPostProcess` is absent from the normal link, while
it remains available in the QEMU contract that calls the API. The original
MDK build and Saturn behavior were not exercised here.

## Lead 49: RTX empty timeout events

Paps-g's private AUD-RES-023 build policy (`b483124c`) selects six existing
per-event gates in the normal GNU App: event-flags wait, mutex acquire,
semaphore acquire, memory-pool allocation, message-queue get and message-queue
put timeouts. In this selected profile the hooks are the weak empty functions
from Arm's [CMSIS-RTX 5.5.1 event provider](https://github.com/ARM-software/CMSIS_5/blob/b5f0603d6a584d1724d952fd8b0737458b90d62b/CMSIS/RTOS2/RTX/Source/rtx_evr.c).
The gates eliminate argument-preparation and predecessor-list walks whose
results were discarded. The remaining timeout, delay and waiter behavior is
retained. Other RTX events, fault reporting and the MDK event configuration
remain unchanged.

The GNU builder preprocesses its actual staged RTE/config headers and refuses
Event Recorder or a missing gate. Its LTO-aware `gcc-nm` scan covers every
selected object before link and refuses any definition of the six omitted
hooks, whether strong or weak. The selected configuration passed; command-line
and header-enabled recorder controls and all six missing-gate controls failed
as intended. The prelink test compiled 12 strong/weak LTO hooks and confirmed
that each was refused; an unrelated symbol was accepted.

The source-connected host fixture compiles the actual selected RTX list,
timeout and tick functions with gates on, gates off and custom hooks active.
Six methods pass under ASan/UBSan: 1,074 timeout/waiter cases per configuration,
plus disabled and enabled round-robin controls. Completion/result traces match
across the three configurations, and custom hooks see their attached owners.
The existing four RTX startup/tick profile methods also pass. The GNU App
load falls 60,148→60,060 bytes (88 saved), with 5,476 ITCM bytes free and
50,392 static DTCM bytes unchanged. The linked tick handler falls from 208 to
100 bytes. Historical private and pinned-public savings differ
because their surrounding firmware is different. These are build and host
results, not a measured interrupt-latency gain or Saturn qualification.
Scoped Clippy for the firmware-build binary passes. The repository-wide
all-targets warning gate still stops in the existing `cpufeatures_contract`
test's deprecated `u8::max_value` macro expansion; this port does not alter
that unrelated test.

## Lead 50: exFAT FAT/heap overlap write witness

Paps-g's private AUD-MCU-029 case (`8da2769d`) showed why a short exFAT FAT
must be refused before a filesystem mount is published. The public
[geometry guard](https://github.com/papsg/SAROO/commit/3fb78c7) already checks
that the declared FAT holds every cluster entry and ends before the cluster
heap. The missing port was the cross-owner write test. The
[Microsoft exFAT specification, §2 Table 3 and §§3.1.6–3.1.9](https://learn.microsoft.com/en-us/windows/win32/fileio/exfat-specification)
defines those distinct FAT and heap extents and their boot-sector fields.

The source-connected public fixture now makes a formatted exFAT image with an
empty target and a neighboring file. Its valid control writes 1,025 bytes to
the target, remounts and reads both files back. The malformed case moves the
cluster heap, declares a one-sector FAT for 8,192 clusters, and makes the
neighbor's sector also serve as the missing FAT sector for the target's
fragmented allocation. The selected source refuses that mount after 13 reads,
with zero writes and zero changed neighbor bytes. A temporary test build that
disables only the two relevant geometry checks mounts the same image and
changes eight neighbor bytes in eight device writes. This inverse build is
created under ignored `tests/build`; no production source is edited.

Run `python3 -B -m unittest discover -s tests -p test_fatfs_seek.py -v`.
All 30 fixture methods pass under ASan/UBSan. The new three-control method also
passes with `SAROO_FIRMWARE_SAVE_PROFILE=release` (optimized O2). This ports
evidence and test coverage, not another firmware change: the standard MCU App
is FAT32-only, while this test deliberately enables optional generic exFAT.
The generated host image and guard-disabled inverse establish a source-layer
corruption path and its refusal, not physical SD-card or Saturn qualification.

## Lead 51: interrupted FAT32 seek prefix

Paps-g's private MCU-FS-006 fixture (`495794eb`) included a third-read fault
after a fragmented writable seek had linked one new cluster. Public firmware
already publishes each completed prefix in `f_lseek`; the public growth fixture
did not compare that accepted file position with the size persisted at close.
The [FatFs `f_lseek` contract](https://elm-chan.org/fsw/ff/doc/lseek.html)
describes writable seek as file expansion, and the
[`f_close` contract](https://elm-chan.org/fsw/ff/doc/close.html) requires changed
cached file information to be written back.

The public source-connected fixture now records `f_tell` at the operation
boundary and requires the remounted file size to include that accepted extent.
Its healthy FAT32 control expands 1,024→2,048 bytes. With the third read
faulted, the selected source returns a disk error after accepting 1,536 bytes;
close performs one read, two writes and one sync, and the remounted file size,
raw chain and free count agree. A temporary build that disables only the
intermediate file-size update retains the 1,536-byte file position but
publishes only 1,024 bytes. It performs no close I/O and fails the new extent
assertion. The inverse source exists only under ignored `tests/build`; no
production source is edited.

Run `python3 -B -m unittest discover -s tests -p test_fatfs_growth.py -v`.
All eight fixture methods pass under ASan/UBSan. The new healthy, faulted and
inverse controls also pass at O2 with `SAROO_FIRMWARE_SAVE_PROFILE=release`.
This is a test-only port of the private witness, not a new firmware change.
It qualifies the host block-device behavior of the selected FatFs source,
not SD-card fault timing or a Saturn game.

## Lead 52: coupled menu and MCU sector transfer

Paps-g's private SATURN-CD-004 bridge (`482d27d8`) paired the menu's
`cdc_read_sector` and Kaitei preload with MCU GETDEL/DataEnd. Public firmware
already contains the bounded menu completion check and the MCU's later
produced-word count rule, but its tests exercised those owners separately.
This test-only port couples the selected public source bodies and reads the
words generated by the MCU FIFO. Sega describes the [GETDEL operation in
ST-162-062094, §8.2.6](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=81)
and the [DataEnd count in §8.2.1, function 1.10](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=69).

The combined fixture covers ordinary short/full reads, 2,048-byte and
2,324-byte sector payloads, four output alignments, and Kaitei's partial
preload and return path. It checks payload bytes, destination guards, FIFO
consumption, block ownership and the reported word count. For a one-byte
request, the menu consumes one longword while the MCU reports all 1,024
produced words; the selected menu accepts that count. A copied-source inverse
restores the old exact-count comparison and rejects the same valid transfer.
The inverse is built only under ignored `tests/build`.

Run `python3 -B -m unittest discover -s tests -p test_menu_cd_transfer.py -v`:
all 25 methods pass under ASan/UBSan. The three new coupled methods also pass
with `SAROO_MENU_CD_PROFILE=release` at O2, and three adjacent MCU producer-count
methods pass under ASan/UBSan. These host checks do not qualify Saturn timing,
physical FIFO service or game playback. No firmware source or installed image
changed in this port.

## Lead 53: first-file ISO layout regression depth

Paps-g's private SSR-026 fixture (`d30feb38`) tested more ISO layouts than
the public Rust first-file compiler's checked-in suite. The selected public
compiler already maps extended attributes and interleaved file units to
logical file bytes; this port adds the omitted test inputs. The layout rules
are in [ECMA-119 second edition §§6.4.3.4–6.4.3.5](https://ecma-international.org/wp-content/uploads/ECMA-119_2nd_edition_december_1987.pdf),
and directory record fields are in [§§9.1.2, 9.1.7–9.1.8 and 9.1.12](https://ecma-international.org/wp-content/uploads/ECMA-119_2nd_edition_december_1987.pdf).

The public fixture now verifies seven valid physical layouts through the
compiler and stream decoder, including a root extended-attribute sector,
different unit/gap combinations, the logical edit offset and the true final
data sector. It also refuses truncated physical data, writes into an
attribute or gap sector, unsupported unit/flag combinations and malformed
volume or directory fields. All 12 overlay-guard methods pass under
ASan/UBSan; the four focused layout/refusal methods pass at O2. Run
`python3 -B -m unittest discover -s tests -p test_sector_overlay_guard.py -v`.
This changes tests only. The generated discs are host fixtures, not original
game images or Saturn playback qualification.

## Lead 54: SD sector event comparison matrix

Paps-g's private SSR-035 fixture (`99cc7e7e`) compared historical and current
SD sector entry points. The public [selected wrapper](../Firm_MCU/Main/sdio_h7.c)
already has the intended direct/bounce transfer behavior, but its maintained
tests covered fewer combinations. The public adaptation extracts that selected
wrapper and compares it with an independent transfer/copy event oracle; it
does not import private patch reversal or a historical binary.

The fixture checks 11,020 read/write admission, address, count and failure
sequences, 48 unaligned bounce progress cases and 18 whole-request refusals.
It checks command block, extent, buffer, copy order, return code and absence
of transfer side effects on refusal. Temporary copied-source controls prove
that a wrong bounce-sector increment and stale-RCA admission both trip the
new assertions. All five methods pass under ASan/UBSan and at O2; the
adjacent selected SD payload/copy test also passes. Run
`python3 -B -m unittest discover -s tests -p test_sd_sector_matrix.py -v`.
The source extraction changes only the MCU address cast for host modeling.
This verifies wrapper events, not DMA payloads, card programming status,
physical removal timing or Saturn behavior. Production code is unchanged.

## Lead 55: full-worker startup request handoff

Paps-g's private SSR-036 witness (`7b490a72`) exercises a command that
supersedes an earlier timed-out request while the CD worker reads a fragmented
file. The selected public worker already derives its startup phase from the
acknowledged request, but its checked-in tests did not run this whole-worker
schedule through actual FatFs. The [Sega CD Communication Interface manual,
printed pages 33 and 36](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=33)
describes later-command priority and the PLAY state; [printed page
38](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=38) describes
resuming after buffer pressure clears.

The adapted fixture extracts the entire selected worker, command arms,
reader, filter and block/report dependencies. A 64 MiB synthetic FAT32 image
has two matching FATs and a validated 1 MiB file scattered over 2,048
clusters. The runtime opens it read-only, verifies the full file and its
chain, then checks twenty delivered sectors byte for byte. It tests seven
command schedules. A copied-source inverse restores the old captured-startup
phase; the delayed replacement after capture then admits the same data but
reports SEEK and repeats a 30,000-microsecond modeled startup delay. Its six
other schedule controls pass. The current worker passes all seven schedules.

Run `python3 -B -m unittest discover -s tests -p test_cdc_startup_request.py -v`.
Both methods pass under ASan/UBSan and at O2; all nineteen adjacent CD play
continuity methods pass under ASan/UBSan. The 100 Hz clock and FAT completion
times are authored host boundaries, not measured card or RTOS latency. This
port changes tests only and does not qualify Saturn playback.

## Lead 56: complete browser MEMS name identity matrix

The browser codec already compares all eleven stored name bytes. This ports
paps-g's omitted private SSR-102 matrix (`0dce8f0c`) into the public Node
suite. For each early-NUL position 1–10 and for zero-byte and 961-byte saves,
matching fields reopen and export byte-identically. For positions 1–9, a
one-byte mismatch after NUL rejects the whole archive while preserving the
input Blob. That is 20 accepted and 18 rejected cases.

The [Sega System Library User's Guide, Backup Library §2.1, printed p. 42
(PDF p. 47)](https://antime.kapsi.fi/sega/files/ST-162-R1-092994.pdf#page=47)
describes the eleven-character public backup name. It does not
define private MEMS padding. The exact stored-field rule comes from SAROO's
menu validator and its archive admission contract. Run
`python3 -B -m unittest discover -s tests -p test_web_save.py -v`:
all five public methods pass, including all 24 Node codec subtests and native
interchange. This is a test-only port, not an interactive browser or Saturn
test.

## Lead 57: growth controls already ported

Paps-g's private SSR-107 follow-up (`99d0b565`) added an assertion that a
partially accepted writable seek cannot be forgotten at close, plus an
old-growth inverse. The [lead 51 port](https://github.com/papsg/SAROO/commit/e5f585e7d9888ee4b79d90dce37c728f057847d2)
already records `f_tell`, checks the remounted extent and builds a copied
source with only the completed-prefix update removed. The healthy control,
third-read fault and inverse all remain present. All eight current growth
methods pass under ASan/UBSan. This audit lead is a duplicate of that public
test port; no additional code change is warranted.

## Lead 58: complete menu frame for supplementary labels

Paps-g's private SSR-158 case (`20c97a9d`) rendered a label containing two
supplementary characters and compared the entire framebuffer with a label
containing two explicit fallback squares. The public decoder, font lookup and
raster tests already covered those parts separately. The adapted test now
extracts the selected `menu_draw_string` and `fb_draw_font` functions as well,
then compares every byte of the guarded frame after both actual draws.
It also checks that supplementary lookups return the square while an ordinary
Latin `A` remains distinct. [RFC 3629 §§3–4](https://www.rfc-editor.org/rfc/rfc3629#section-3)
defines four-byte UTF-8 scalars; the fallback square is SAROO display policy.

Run `python3 -B -m unittest discover -s tests -p test_menu_utf8.py -v`:
all four methods pass under ASan/UBSan, including the full-frame check and
independent decoder corpus. This is host rendering equivalence, not a Saturn
display or gameplay qualification. Production code is unchanged.

## Lead 59: bounded wide exFAT seek fixture

Paps-g's private SSR-165 follow-up (`14edd9cd`) avoided physically writing a
five-gigabyte known-zero gap in the host test. The public fixture now checks
every byte of each supplied zero sector, requires contiguous ordered coverage
of all 10,485,760 sectors, and acknowledges those transfers without filling
the sparse host image. It still performs actual metadata, nonzero marker and
neighbor-file I/O. The Python test also limits allocated host storage to
16 MiB. The [FatFs `f_lseek` contract](https://elm-chan.org/fsw/ff/doc/lseek.html)
describes writable seek expansion; the [Microsoft exFAT specification,
§7.6.5](https://learn.microsoft.com/en-us/windows/win32/fileio/exfat-specification)
requires reads beyond ValidDataLength to return zeroes.

Run `python3 -B -m unittest test_fatfs_seek.FatFsSeekTests.test_actual_seek_read_write_preserves_wide_offsets_and_neighbors -v`
from `tests`. It passes under ASan/UBSan: the selected run reported
10,485,760 modeled zero sectors, 11 marker positions and 880,640 physically
allocated host bytes. The same wide test and both fragmented FAT32/exFAT
controls pass at O2. This bounds and deepens a host test; it does not measure
SD throughput or qualify Saturn behavior. Firmware source is unchanged.

## Lead 69: independent save-tool listing geometry

Paps-g's private SSR-045 test (`32afb69a`) compared listing counts with the
archive's allocation bitmap and stored free count. The public host tool's
slot-aware listing correction was already present, but its checked-in mixed
archive test used only formula-derived expected counts. The adapted test now
counts bits independently for native and old-format slots, subtracts their
two or one reserved blocks, checks the stored free count and parses the exact
CLI listing result. It adds the 129-byte legacy transition and a separate
65,280-byte legacy save that consumes every block. All cases export their
complete payloads without changing the archive.

The [Sega System Library User's Guide, Backup Library §§2.1–2.3](https://antime.kapsi.fi/sega/files/ST-162-R1-092994.pdf)
defines the device-facing backup API and geometry fields. SAROO's two private
slot layouts and their bitmap accounting are project formats, not rules from
that Sega guide. Run
`python3 -B -m unittest discover -s tests -p test_savetool_slots.py -v`:
all eleven methods pass under ASan/UBSan. The two focused listing methods
also pass with the public CLI compiled at O2. A copied-source inverse that
restores the old 128-byte listing formula reports nine blocks for a native
992-byte save whose bitmap requires eighteen; its legacy 992-byte control
still reports nine. The inverse stays under ignored `tests/build`. This port
changes tests only; it does not qualify physical save storage or Saturn use.

## Lead 63: bounded MCU string scan

The `%s` formatter now limits its length search to the remaining output
capacity, or the requested field width when right alignment needs more
information. Seven App and BootLoader host methods pass under ASan/UBSan.
Against the prior source, a bounded nonterminated prefix triggers ASan while
valid alignment remains correct. The offline GNU MCU App build links and
passes resource checks: 60,260 image-load bytes and 5,276 ITCM bytes free.
This is a selected source optimization, with no Sega hardware rule involved.

## Leads 65–66: CD-player SH-2 register writes

The nine UBC stores and the divider-control store use the repository's
existing volatile register macros. Addresses, access widths and order follow
the [Hitachi SH7604 Hardware Manual, Table 6.1 and §10.1.3 Table
10.1](https://antime.kapsi.fi/sega/files/sh7604.pdf). Twelve focused
clock/reset host methods pass. The isolated SH-2 menu build links and its
disassembly retains all nine UBC stores and the 32-bit divider store. Its
488,770-byte image is byte-identical before and after the divider macro
change. The standard builder could not retrieve its pinned Yaul image, so
this isolated build used a cached image with the same recorded image ID.
Neither host checks nor this build qualify the handoff on a Saturn.

## Lead 67: menu startup disc ownership

The private SSR-095 fix clears a previous game's pending swap after a
successful startup handoff, before catalog services. Public `unload_disc`
already clears the pending index, including for explicit stop. Public startup
now saves the pending index after a successful pause and restores it only if
`unload_disc` reports a close error. The ordinary unloader and tray paths
retain their existing behavior. This is the project's session-ownership
contract, not a Sega register requirement.

The actual menu command body passes 13 host methods under ASan/UBSan; its
optional Icarus Verilog method was skipped because Icarus is unavailable.
The new case covers untagged/tagged pause failure, close failure, successful
retry and explicit stop. The pre-change source fails specifically at pending
request preservation after close failure. The completed coupled fixture now
extracts the actual STARTUP arm, pause/worker, unloader, image and PCM loaders,
automatic swap, save state and FatFs. Its 12 added media-backed cases cover
four music selections, six reader states and two failed handoffs with retry.
They verify that card reinsertion does not reload the retired swap, a pending
save remains intact and a later explicit disc selection still works. All 19
coupled methods pass under ASan/UBSan and optimized O2; 17 CD-directory methods
also pass. Replacing the STARTUP arm with the pre-port source fails the
close-error case. Removing the generic unloader's successful retirement fails
all four music cases.

The offline GNU MCU App build for the runtime fix links and passes resource
checks: 60,276 image-load bytes and 5,260 ITCM bytes free. The command fixture
models the generic unloader; the coupled fixture executes its actual body.
Catalog/artwork services, track-index conversion, MMIO, reader scheduling and
card presence remain host seams. Card timing, concurrent worker interleavings
and Saturn behavior remain untested.

These ports were made without USB or new CDON work, runtime diagnostics,
device operations, or changes to the private repository.

## Lead 27: bounded preview-drain regression coverage

Adapted from paps-g's private `afb178795f24d04cb7eb51cda0ac752f228e5401`
channel fixture. Public production already has the bounded admission and
completion rules in `Firm_Saturn/menu_channel.c`; this adds the omitted
modeled-peer test cases. It checks two queued previews and both no-progress
and one-completion stalls across ordinary and wrapping timer values, then
requires polling and an explicit retry to finish. Separate cases establish
that observed completion wins at the deadline and that idle or foreign-owned
admission does not read the timer. These are SAROO's command-channel rules,
not a Sega hardware timing claim.

Run `python3 -B -m unittest discover -s tests -p test_menu_channel_core.py -v`
and repeat with `SAROO_MENU_CHANNEL_PROFILE=release`. All six methods pass in
ASan/UBSan and O2 builds. The earlier external unbounded-admission control
fails the stalled case; its evidence remains in the audit archive. This test
models the peer completion and host timer. MCU dispatch, hardware timing and
game behavior are outside its scope.

## Lead 30: archive owner identity across directory positions

Adapted from paps-g's private `6b728c6d9322186e94651fd249d411668dfc3833`
matrix. Public production already refuses a named write to either open
primary archive. The paired menu/MCU/FatFs fixture previously tested the
ordinary placement and one directory crossing. It now places 0–15 other
entries before each archive and also tests placements 42, 43 and 85. For each
placement it tries three path spellings and three offsets against both archive
owners on FAT32 and exFAT images. That adds 684 refused writes; the existing
ordinary-placement case contributes 36, matching the private 720-case
position matrix. Each refusal checks that both archives remain intact.

Run `python3 -B -m unittest discover -s tests -p test_mcu_save_menu_owner.py -v`
and repeat the new method with `SAROO_FIRMWARE_SAVE_PROFILE=release`. All ten
methods pass under ASan/UBSan; the new position method passes at O2. The
resolved-file owner rule is SAROO-specific. These synthetic host volumes do
not qualify physical SD durability, concurrency or game behavior.

## Lead 34: save-input address and protected-write matrix

Adapted from paps-g's private `d9ac2b5de2245ea7bd85b284586d4041c5a89653`.
The selected public predicate already guards save workspaces and backup state.
The new checked-in test compiles that actual predicate from
`Firm_Saturn/save_runtime.c`, then compares cached and uncached address pairs,
reserved-range edges, overflow sizes and initializer output overlaps with
independent numeric oracles. Sega's [SCU User's Manual, ST-097-R5-072694,
§1.2, Figures 1.3 and 1.5, printed pages 4 and 6](https://antime.kapsi.fi/sega/files/ST-097-R5-072694.pdf#page=20)
shows the cache-through aliases; SAROO's protected ranges are project-specific.

Both test methods pass under ASan/UBSan and O2. Disabling address-alias
normalization in a test-only compile causes 229 numeric cases to fail.
The direct-source backup binding additionally tries both metadata and payload
inputs at seven protected locations on both devices in ready, recovery and
pending states: 84 cases. It checks the result, complete in-memory state,
journal and primary write counts, and both persistent archive snapshots.
Two private-control payload cases and the existing ordinary write/recovery
controls also pass. Run
`python3 -B -m unittest discover -s tests -p test_save_input_bounds.py -v`
and `python3 -B -m unittest discover -s tests -p test_save_journal_binding.py -v`;
repeat with `SAROO_SAVE_INPUT_PROFILE=release` and
`SAROO_SAVE_JOURNAL_PROFILE=release`. The two numeric methods and six binding
methods pass ASan/UBSan and O2. These are host address and storage models,
not physical cache, target linker, SD or Saturn qualification.

## Lead 35: selected backup API ownership matrix (partial)

Adapted from paps-g's private `cb2f97165af7984d5066ca4789962ece0c1f0e99`.
The direct-source selected `game_save.c` binding now checks 224 combinations
of device, ready/pending state, protected storage location and API operation.
It distinguishes name/output refusal before recovery from read/verify payload
refusal after recovery, and checks persistent archives and a valid pending
save. Valid controls cover fixed eleven-byte names, byte-aligned reads,
zero-length saves, error precedence and complete 510/448-entry directory
capacities. Initializer tests cover protected, unaligned, overlapping,
adjacent and reversed storage for both virtual and BIOS modes. The only
fixed-address adaptations map Saturn RAM locations to host allocations;
production backup logic is compiled unchanged.

The coupled follow-up runs the same selected Saturn backup source with the
actual MCU primary-file functions and FatFs. Its 88 filesystem/operation cases
cover protected names, outputs and payloads on both devices in ready/pending
states; invalid initializer targets preserve a pending archive; and complete
510/448-entry directories survive primary-owner reload on FAT32 and exFAT.
Early refusals leave caller buffers and file I/O unchanged. Late payload refusals
may first replay a pending durable record, which is checked by reading the
recovered save. The coupled cases sample each guard class; the direct-source
suite retains the exhaustive address/operation matrix.

Run `python3 -B -m unittest discover -s tests -p test_save_journal_binding.py -v`
and repeat with `SAROO_SAVE_JOURNAL_PROFILE=release`. All eleven direct-binding
methods pass under ASan/UBSan and O2. Run
`python3 -B -m unittest discover -s tests -p test_mcu_save_selected.py -v`
and repeat with `SAROO_FIRMWARE_SAVE_PROFILE=release`. All fifteen coupled and
inherited owner methods pass in both profiles. The [Sega Backup Library §§2.1–2.3](https://antime.kapsi.fi/sega/files/ST-162-R1-092994.pdf)
defines the game-facing API. Protected SAROO workspaces and journal recovery
are project-specific. The exFAT cases use a host-only enabled FatFs format;
standard firmware remains FAT32-only. No physical bus, SD or Saturn
qualification is claimed.

## Lead 36: selected command reply and diagnostic-fault cases

Adapted from paps-g's private `bc592d82c926e3eef34a72200dff59c4995b1c0d`.
The public gate, console and save command handlers already contain the
correction. This checked-in fixture compiles the selected `command_gate.c` and
extracts the actual `stm32_puts` and `save_command` request bodies. It supplies
every 16-bit reply for three console capability arrangements and both save
tags: 327,680 cases. It checks the sent command and argument, successful
legacy and tagged replies, and sticky refusal after an uncertain response.
The 32-bit console-buffer local is widened only in the host copy; the test
models the FPGA reply and SH-2 TAS/MMIO. A separate direct-source backup
binding case raises a fault from an owned read diagnostic and requires later
backup commands to remain quarantined. The [Sega Backup Library §§2.1–2.3](https://antime.kapsi.fi/sega/files/ST-162-R1-092994.pdf)
defines the game-facing calls; the command lease and reply tags are SAROO
protocol, not Sega requirements.

Run `python3 -B -m unittest discover -s tests -p test_command_reply_io.py -v`
and `python3 -B -m unittest discover -s tests -p test_save_journal_binding.py -v`.
Repeat with `SAROO_COMMAND_REPLY_PROFILE=release` and
`SAROO_SAVE_JOURNAL_PROFILE=release`. The reply matrix passes both profiles;
all four binding methods pass both profiles. These host checks do not qualify
physical reset timing, cache coherency or a Saturn game.

## Lead 11: selected save-session admission and key aliases

Adapted from paps-g's private `d2a451fe7a040bf82ad51951fff784b926eb2b86`.
The selected `game_save.c` and `save_runtime.c` now run together against the
existing host archive and journal transport. Six cases check that an unselected
or revoked game cannot access device 0, while cartridge backup remains usable.
The pending case loses a durable journal reply, revokes the game key, then
recovers its save on a fresh selection. Two cases pass a new game key stored
inside a recovery workspace or backup shadow; recovery overwrites those
buffers, so the test verifies that the next identity was copied before recovery
and that both games retain their own save. An empty key returns to an
unselected device 0. Caller outputs and write counts stay unchanged on refused
operations. The [Sega Backup Library §§2.1–2.3](https://antime.kapsi.fi/sega/files/ST-162-R1-092994.pdf)
defines the game-facing operations; game selection and the SJR1 journal are
SAROO-specific.

The follow-up fixture compiles the selected Saturn backup binding, menu
transport, actual MCU primary-file functions and FatFs. It exercises the
original eight session cases on each of FAT32 and exFAT: unselected, empty,
null, pending null, initializer, legacy capability and two overwritten-key
aliases. Refused calls preserve caller outputs, the complete backup shadow,
pending state and file-write counts. Cartridge-only save operations remain
available while internal backup is unselected. The initializer test observes
that the unselected internal shadow is not scanned; a selected damaged-signature
case verifies the observation hook can detect a scan. The test adapts only fixed
SH-2 addresses, save-opcode mailbox dispatch and this scan counter. It records
the unmodified firmware inputs in its generated input manifest.

Run `python3 -B -m unittest discover -s tests -p test_save_journal_binding.py -v`
and repeat with `SAROO_SAVE_JOURNAL_PROFILE=release`. The eleven direct binding
methods pass under ASan/UBSan and O2. Run
`python3 -B -m unittest discover -s tests -p test_mcu_save_selected.py -v`
and repeat with `SAROO_FIRMWARE_SAVE_PROFILE=release`. Its two session methods cover
the sixteen coupled filesystem/session combinations; the ten inherited
menu-owner methods pass in both profiles. These are host tests, not physical SD,
power-loss, bus-timing or Saturn game qualification.

## Lead 12: integrated menu channel and foreground progress

Adapted from paps-g's private `139fd48f31ed937533dffbcb25a49774ea9bb0ff`.
The new fixture compiles the selected menu channel and gate with the actual
MCU `ss_cmd_handle` and the current `menu_run` body. One case queues one
in-flight selection, replaces its pending selection one thousand times, then
checks the first and final selections complete before a disc command. Another
case runs the foreground loop with three idle input intervals and verifies
input handling, GIF timer calls and drawing while the peer completes, returns
an invalid reply, or a foreign owner releases the command lease. The host
substitutes the bus register, atomic lock primitive and MCU service bodies;
it does not change the selected production code. The earlier public
channel-core suite supplies exhaustive reply-domain and bounded-drain cases;
the separate MCU reset suite covers inherited commands.

Run `python3 -B -m unittest discover -s tests -p test_menu_channel_integrated.py -v`
and `python3 -B -m unittest discover -s tests -p test_menu_channel_core.py -v`;
repeat with `SAROO_MENU_INTEGRATED_PROFILE=release` and
`SAROO_MENU_CHANNEL_PROFILE=release`. All two integrated and six core methods
pass under ASan/UBSan and O2. Sega's [SH7604 Hardware Manual §8.4.4,
printed page 221](https://antime.kapsi.fi/sega/files/sh7604.pdf#page=237)
describes the target TAS instruction; menu command ownership and selection
coalescing are SAROO-specific. These tests do not establish physical bus
timing or Saturn UI acceptance. The private flat catalog test was not copied
because current public selection uses the browser; its separate browser
fixtures remain the control for that path.

## Lead 14: selected media launch across save-session ownership

Adapted from paps-g's private `5b7729cc058dd6afaec1358a72bd2c0f2f448122`.
The new coupled host fixture runs the selected `menu_channel.c`,
`menu_launch.c`, `game_save.c`, `save_runtime.c` and MCU `load_disc` and
`load_savefile` bodies with real FatFs archive files. It writes a synthetic
Saturn IP header into a host ISO file so the selected `get_gameid` reads and
publishes the full game key. The host substitutes the command peer, disc
parser and fixed Saturn addresses. The companion MCU-handler and menu-channel
fixtures separately exercise their selected command bodies; this fixture
checks the resulting launch/save boundary on real filesystem data.

The 28 FAT32/exFAT cases cover game, audio, stop and physical save selection;
failed load and failed slot lookup with retry; busy and missing-capability
refusal; both devices' pending-write refusal; and both devices' pending commit,
including write failure and retry. They check save identity, the unselected
state after non-game or failed loads, unchanged archives on refused actions,
and unchanged opposite-device archive bytes after a pending commit. The
[Sega Backup Library §§2.1–2.3](https://antime.kapsi.fi/sega/files/ST-162-R1-092994.pdf)
describes the game-facing backup calls; SAROO launch ownership and FatFs archive
layout are private firmware contracts.

Run `python3 -B -m unittest discover -s tests -p test_mcu_save_launch.py -v`
and repeat with `SAROO_FIRMWARE_SAVE_PROFILE=release`. All four methods and
28 subcases pass under ASan/UBSan and optimized O2. The existing selected
save-session suite passes all 15 discovered methods under ASan/UBSan.
The source and generated-input manifests keep the test publicly reproducible.
These are host filesystem and modeled-command results, not Saturn bus timing,
physical SD behavior or hardware save qualification.

## Lead 15: companion ROM lifetime across save binding

Adapted from paps-g's private `b57a578ae5d9bd380ee4853926c6121f79890f0c`.
The coupled host fixture reads a generated 2 MiB companion ROM from FatFs
through the selected menu file transport, then runs the selected
`prepare_game_rom`, `bios_cd_cmd`, `jump_copy_code`, `ULTRAMAN_patch` and
`kof95_handle` bodies alongside the lead 14 menu/save/MCU fixture. The ROM
source, save request and late copy share their actual relative cartridge
addresses in the host arena. The test checks every staged byte immediately
before the late copy, every destination byte afterward, and the untouched
artwork region. BIOS/CD services, final jumps, bus addresses and the command
peer are modeled. The optional CDON ROM path returns its ordinary fallback;
no new CDON recipe is included.

There are 54 FAT32/exFAT cases: three companion IDs across six disc/backup
modes with complete ROMs, three IDs with missing or one-byte-short files, and
three IDs whose save recovery fails after a complete ROM stage. The last
cases must refuse boot, retain the staged ROM, and recover the pending save
on a fresh selection without changing a neighboring slot. The missing and
short cases preserve both complete archives. The [Sega Backup Library
§§2.1–2.3](https://antime.kapsi.fi/sega/files/ST-162-R1-092994.pdf)
describes the game-facing save operations; companion ROM placement and the
SAROO handoff are firmware-specific.

Run `python3 -B -m unittest discover -s tests -p test_mcu_save_rom.py -v`
and repeat with `SAROO_FIRMWARE_SAVE_PROFILE=release`. All three methods and
54 subcases pass under ASan/UBSan and optimized O2. The separate seven-method
ROM admission suite and four-method coupled launch suite pass under ASan/UBSan.
This test-only port does not establish physical cartridge timing, SD behavior,
BIOS execution or Saturn game compatibility.

## Lead 38: integrated MCU-handler reset cut points

Adapted from paps-g's private `dfa2f1d1054fe24b3b09e3e33f08e80f35fa7fd1`.
The checked-in fixture compiles the selected MCU `ss_cmd_handle` and Saturn
`command_gate.c` together. It models a CPU reset while an MCU request remains
active and tests eighteen handler service points, the interval before MCU
command capture, an active file write, the first new-client admission, and an
interrupt racing with a new publication. It requires the old request and its
argument/payload to remain owned until the handler retires it. Sega's
[SH7604 Hardware Manual §8.4.4, printed page 221](https://antime.kapsi.fi/sega/files/sh7604.pdf#page=237)
documents `TAS.B`, which the target gate uses for its byte lease. The retained
FPGA command across a Saturn front-panel reset is the SAROO hardware contract
being tested; the manual citation does not establish that behavior.

Run `python3 -B -m unittest discover -s tests -p test_menu_command_restart.py -v`
and repeat with `SAROO_COMMAND_RESTART_PROFILE=release`. All five methods
pass under ASan/UBSan and O2. The host models bus scheduling and TAS/MMIO; it
does not qualify physical reset timing or a Saturn game.

## Lead 10: nested backup admission and owned menu formatting

Adapted from paps-g's private `e4fe5cffb6de7d7550ce1fb0baea31d6fdd8da4e`
fixtures. The selected public command gate and backup wrappers already
implement lease ownership. The direct-source journal binding now attempts
all eight public backup operations, save initialization, save command and
journal start/selection from each owned file or archive transport boundary.
Each attempt must refuse without modifying caller buffers, save state or
persisted storage, including publication and replay failure paths. A separate
fixture compiles the actual selected `Firm_Saturn/printk.c` formatting body
and checks ordinary versus lease-owned output, a busy transport, truncation
and console output. These are SAROO ownership rules; the [Sega Backup Library
§§2.1–2.3](https://antime.kapsi.fi/sega/files/ST-162-R1-092994.pdf) defines
the game-facing calls, not this cartridge command lease.

Run `python3 -B -m unittest discover -s tests -p test_save_journal_binding.py -v`
and `python3 -B -m unittest discover -s tests -p test_menu_command_printk.py -v`.
Repeat the first with `SAROO_SAVE_JOURNAL_PROFILE=release` and the second with
`SAROO_MENU_PRINTK_PROFILE=release`. All three binding methods and the formatter
method pass under ASan/UBSan and O2; the three gate-core and one transport
binding method pass under ASan/UBSan. The journal fixture models the transport
and storage. The formatter fixture models STM32 output, and neither test
qualifies physical bus timing, resets, or a game.
