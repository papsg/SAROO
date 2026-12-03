# Resource and layout follow-ups from private development

These direct-source ports bring five independently reviewed source differences
from paps-g's private development into this fork. The original SAROO baseline
remains credited to tpunix and its contributors. Each change was validated on
public `main` before its commit. Target builds and host fixtures are not Saturn
hardware qualification. No USB stack, diagnostic firmware, CDON recipe or
private build framework is included.

| Audit lead | Public main commit(s) | Private source |
| --- | --- | --- |
| 3 | [`0a29227`](https://github.com/papsg/SAROO/commit/0a29227eef4ddfa8233e46fe4dc525b9d3697174) | paps-g `ec0c0e93` |
| 5 | [`fbb82d8`](https://github.com/papsg/SAROO/commit/fbb82d8561fc2f33de2893cb928c9465a9c17a6a), [`5fbf354`](https://github.com/papsg/SAROO/commit/5fbf354f6e503e0d40835758be23dacbccbf40e6) | paps-g `d5cb72ea` |
| 16 | [`d3236e1`](https://github.com/papsg/SAROO/commit/d3236e1734a60b8aba214666c96b6935ea26c244) | paps-g `80364f8f` |
| 17 | [`7e86251`](https://github.com/papsg/SAROO/commit/7e862517cf08ca5dc988170df6ac41fc8b427c07) | paps-g `0b8d2172` |
| 37 | [`d6882b2`](https://github.com/papsg/SAROO/commit/d6882b2770cedfb21af700e7c8371fce84f642df) | paps-g `39a45215` plus later layout updates |

## Audit lead 3: reuse the cover header's ID field

Adapted from paps-g private commit `ec0c0e930f145296e5b0f0d07c29a813c528e195`.
The [original v0.8 cover lookup](https://github.com/tpunix/SAROO/blob/ba387b083bb9d2a001ae6a22a24d6e6785e515bd/Firm_MCU/Saturn/saturn_utils.c)
used a separate 17-byte game ID array. The current routine already owns a
256-byte, normalized Saturn disc header. It now uses the 16-byte ID field in
that buffer and hashes the complete 64-byte title slice before writing the ID
terminator at their shared boundary. It then applies the existing `V`/space
normalization and cover lookup. Cover identity and cache behavior are unchanged.
This is a SAROO artwork-index representation change; it does not implement a
new Sega CD command.

Validation at public parent `a080b4523eacdd89c9e88bbbfcd7ed464c22e1f0`:
`PYTHONPATH=tests python3 -B -m unittest test_mcu_save_cover test_cover_hash -q`
passes 17 methods. The FPGA80-guarded GNU MCU App image loads 62,480 bytes,
12 fewer than the matched 62,492-byte parent, with DTCM span 51,416 bytes and
`load_cover` direct frame 568 bytes unchanged. The selected header/cache tests
and target build do not qualify display timing or physical media.

## Audit lead 5: compact save state and transfer call

Adapted from paps-g private commit `d5cb72eab9a04d9a6c3366e18e90abed7710998d`.
The [existing recovery port](SAVE-CD-RESET-OWNERSHIP.md) already handles latched
FatFs errors through the next ordinary request. This change retains that
behavior while grouping the two `FIL` objects and three bounded indices, and
using a private four-argument transfer helper. Slot indices are at most 4095;
MEMS window indices are below 8064. All fit `unsigned short`. The helper uses
a negative signed length to denote a write and unsigned subtraction to recover
its magnitude, avoiding signed negation overflow. Its largest internal transfer
is the 512×240 cover image plus 1,024 header bytes; the exported save-archive
request is already limited to 65,536 bytes. No file format or external API
changes. The [FatFs result contract](https://elm-chan.org/fsw/ff/doc/rc.html)
and failed-close ownership rules remain those of the existing recovery port.

Validation at public parent `0a29227eef4ddfa8233e46fe4dc525b9d3697174`:
`PYTHONPATH=tests python3 -B -m unittest test_mcu_save_reopen test_mcu_save_api test_mcu_save_cover test_mcu_save_owner test_mcu_save_header test_mems_resize -q`
passes 46 methods. The FPGA80-guarded GNU MCU App image loads 62,376 bytes,
104 fewer than this parent. DTCM span stays 51,416 bytes; direct frames for
`save_io`, `load_savefile`, and `load_cover` are 40, 48, and 552 bytes. The
private historical patch also factored validation helpers; those are separate
source-shape choices. The host tests do not model physical SD recovery latency.

### Complete-slot count follow-up

The same private commit computed the complete slot count once before scanning
the directory. On the current public archive, `(i + 1) * 65536 > size` is
equivalent to `i >= size / 65536` for the bounded slot indices and file size.
The follow-up passes 23 focused recovery/API/header methods and links at
62,372 MCU bytes, four fewer than its parent. `load_savefile`'s direct frame
falls from 48 to 40 bytes; DTCM remains unchanged.

The old private `save_size` and `save_header` forms are not copied: they would
reject MEMS files with opaque trailers, which the current public archive
accepts, and would compare only 15 bytes of the current 16-byte slot signature.
Keeping the public checks preserves these later, independently ported rules.

## Audit lead 16: reuse the menu CD count slot

Adapted from paps-g private commit `80364f8ff7f80ff12fb49a624d02fdba17c10c4f`.
`cdc_read_sector` already rejects negative and zero sizes before requesting
sectors. It now expresses the positive ceiling and remaining count as unsigned
values and reuses one `int` slot for GetSectorNumber and DataEnd. The existing
terminal-status test, bounded empty-buffer deadline, consumed-word check and
Form 2 upper bound stay in place. Sega [ST-162-062094 §4.1, printed pp. 33–35](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=21)
distinguishes active retry from terminal drive errors; [§8.2.6 No. 6.2,
printed p. 92](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=80)
describes GetSectorNumber. This source change does not alter those protocol
rules.

Validation at public parent `5fbf354f6e503e0d40835758be23dacbccbf40e6`:
`PYTHONPATH=tests python3 -B -m unittest test_menu_cd_transfer test_menu_cd_queries -q`
passes 39 methods. The pinned SH-2 menu build retains 97,160 code/data bytes
and 7,988 bytes of body margin; the reader's direct compiler frame falls
44→40 bytes. No runtime throughput or physical CD timing is established.

## Audit lead 17: share CD position decoding

Adapted from paps-g private commit `0b8d21723122169f5934f7d2b64513968aa110cb`.
The public firmware had already ported the file-range marker, its disjoint-bit
assertion and the resulting PLAY/SEEK behavior. This follow-up consolidates
NOCHG, FAD-length ceilings and INDEX boundary selection into the common
`drive_position` parser. Invalid media returns a sentinel before any track
pointer is formed. File-work numeric bounds and their disc-default logical
range remain distinct. Sega [ST-162-062094 §6.2.3(3), printed p. 53](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=41)
defines the default playback range after file access, and [§8.2.2 No. 2.1,
printed p. 82](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=70)
describes PLAY positions. The existing public [CD playback state record](CD-PLAYBACK-STATE.md#use-the-disc-playback-range-after-file-access)
covers the previously ported behavior.

Validation at public parent `d3236e1734a60b8aba214666c96b6935ea26c244`:
`PYTHONPATH=tests python3 -B -m unittest test_cdc_drive test_cdc_play_continuity -q`
passes 79 methods, one skipped; `SAROO_CDC_PROFILE=release` passes 60 drive
methods, one skipped. The FPGA80-guarded GNU MCU image loads 62,348 bytes,
24 fewer than its parent. DTCM span remains 51,416 bytes. The direct
`drive_position` frame rises 12→16 bytes; execution time and game playback
were not measured.

## Audit lead 37: assert the current ARM CD state layout

Adapted from paps-g private commit `39a452154c9aa10b651fd86c43823e3e7da72153`
and its later layout updates. The private final `CDBLOCK` size was 5,052 bytes;
this fork's selected ARM structure is 5,056 bytes after its independent CD
state changes. The compile-time guard therefore uses the current 5,056-byte
value and applies only to the 32-bit pointer layout. The existing `TRACK_INFO`
and `SUBINDEX_TABLE` guards remain separate. This is a SAROO internal memory
layout invariant, not a Sega command specification.

Validation at public parent `7e862517cf08ca5dc988170df6ac41fc8b427c07`:
`PYTHONPATH=tests python3 -B -m unittest test_cd_pacing_timer test_cdc_play_continuity -q`
passes 30 methods. The FPGA80-guarded GNU MCU App build passes with the same
62,348-byte flat image SHA-256 as its parent; DTCM stays 51,416 bytes.
An isolated 5,052-byte negative control fails the ARM compile with the intended
static-assertion error. The guard is a compile check, not a runtime or hardware
test.

## Final build profiles

After all five ports, the standard GNU MCU App links at 59,920 bytes with
5,616 ITCM bytes free and a 50,392-byte DTCM data/BSS span. The separate
FPGA80-guarded App links at 62,348 bytes with 3,188 ITCM bytes free and a
51,416-byte DTCM span. The SH-2 menu still links at 97,160 code/data bytes.
These are compiler/link and focused host checks; installation and hardware
acceptance are separate.
