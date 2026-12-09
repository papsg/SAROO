# Stock serial-console safety follow-up

The standard SuperH menu links `sci_shell.c`, `ubr_debug.c`, and `cdblock.c`.
The manually selected `auth` console command calls `cdblock_check`; ordinary
game launch uses the separate `jhl_auth_hack` path. This port addresses ten
missing pieces of the private stock-console work. It adds no runtime probe,
USB feature, FPGA change, or game-specific integration.

| Audit lead | Original work by paps-g | Public commit | Adapted behavior |
| --- | --- | --- | --- |
| 278 | `80364f8f` | `858d6a3` | Stop the outer initialization poll on OPEN, NODISC, ERROR, and FATAL; keep RETRY live. |
| 282 | `337e5341` | `f649c0f` | Stop an unsuccessful authentication-completion wait on terminal drive status; completion still takes priority. |
| 291 | `5ef543a2` | `f69dde3` | Clear an old EFLS event only after CMOK admits the new authentication command. |
| 762 | `db774433` | `ace6a7e` | Bound and drain SCI input, bound and acknowledge the shared-buffer input, and admit at most four numeric arguments. |
| 763 | `c581f97e` | `4990b4d` | Require operands before 19 memory, jump, timer, authentication, loader, and register commands. |
| 1785 | `c04b1474` | `b9d2ab3` | Use an unsigned WTT countdown to avoid signed overflow. |
| 319 | `63e0e2b4` | `02673ba` | Name the initialization and authentication timeout phases; retain their existing deadlines and return codes. |
| 1493 | `8c0e3688` | parser follow-up | Parse full 32-bit values without signed overflow and reject malformed operands. |
| 1532 | `a772cec7` | history follow-up | Keep the saved command length unchanged while erasing the longer typed line on recall. |
| BUSY poll | `63e0e2b4` | BUSY follow-up | Apply the existing initialization deadline while the CD Block reports BUSY. |

Sega [CD Block User's Manual ST-162-062094, sections 4.1–4.3, printed
pp. 33–40](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=21)
describes the CD state family. Its [section 3.1 HIRQREQ, printed
p. 28](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=16)
describes how zero-written event bits are cleared. The 10-second no-progress
budget already in this fork is an operational choice, not a specified drive
maximum. The input bounds, argument checks, WTT arithmetic, and timeout text
are local C/console corrections; no Sega protocol requirement is attributed
to them.

## Verification

Before each change, an exact-source host case failed on the preceding public
head: terminal replies continued polling, a refused authentication command
cleared EFLS, oversized input crossed a 128-byte destination, a fifth numeric
argument wrote beyond four slots, a missing WTT operand used stale storage,
an `INT_MIN` WTT count overflowed under UBSan, timeout paths omitted their
phase text, the numeric parser overflowed on a valid full-width value, and
repeated history recall replaced a five-byte saved command with eight bytes,
and repeated BUSY replies bypassed the initialization deadline.
Corrected cases and valid controls pass under ASan/UBSan:

```sh
python3 -B -m unittest discover -s tests -p test_menu_cd_queries.py -v
python3 -B -m unittest discover -s tests -p test_menu_cd_auth_event.py -v
python3 -B -m unittest discover -s tests -p test_menu_shell_bounds.py -v
python3 -B -m unittest discover -s tests -p test_menu_shell_arity.py -v
```

The standard `make -C tests check-menu-safety` gate also passes. Its unrelated
Icarus Verilog and linked-overlay checks skip when their optional tools/ELF
inputs are absent.

The isolated standard menu build at `02673ba` succeeds using the pinned local
Yaul toolchain. Its complete image is 488,770 bytes, with 97,592 code/data
bytes, 9,540 BSS bytes, a reserved 16,384-byte stack and 7,556 bytes of
body margin. Rebuild without network or hardware access with:

```sh
tools/target/debug/firmware-build menu --repo "$PWD" --out tests/build/NEW-MENU-OUTPUT
```

The source tests do not establish physical UART, optical-drive timing, or game
qualification. The private SH-2 comparison reported byte-identical selected
images for the WTT type change, so no target countdown timing change is claimed.
The BUSY test checks ordinary and wrapping timer values. Optical-drive timing
remains unqualified without hardware testing.
