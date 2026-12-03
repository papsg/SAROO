# Menu startup retry

The standard menu (`SAROO_SAVE_GENERATION=1`) now lets the player press A after
a completed `SSCMD_STARTUP` error and retries the command on the same, healthy
menu channel. Controller setup precedes this request so the retry prompt can
accept input. A successful retry clears the prompt before normal menu setup.
The optional legacy build retains its earlier startup order and reset message.

The private menu first introduced A retry in paps-g commit `139fd48f`'s
`saroo-menu-channel.patch`. This public adaptation keeps that interaction for
reported MCU operation errors, including the signed `-2` and `-12` results.
It checks the current command capability and sticky command fault separately:
an incompatible MCU/menu pair or malformed/reset-cleared reply displays a
reset instruction and does not issue another request. The private loop did
not make that distinction. A retry does not clear the command gate, alter
shared request memory, or try to renegotiate the menu protocol.

The A button is read through the existing SMPC controller collector. Its
command-window and peripheral read rules are documented in [Sega's SMPC
User's Manual ST-169-R1, printed pp. 16–18 and 49–53](https://antime.kapsi.fi/sega/files/ST-169-R1-072694.pdf).
`SSCMD_STARTUP` and the tagged completion protocol are SAROO interfaces, not
Sega commands; the manual does not specify their retry policy.

Run the selected-channel and controller checks with:

```sh
PYTHONPATH=tests python3 -B -m unittest -v \
  test_menu_channel_core test_menu_command_completion test_menu_peripherals test_menu_scsp
SAROO_MENU_CHANNEL_PROFILE=release PYTHONPATH=tests \
  python3 -B -m unittest -v test_menu_channel_core
```

The channel fixture runs the extracted production retry function against the
production command gate and channel. It supplies completed negative MCU errors,
a normal first-try success, a malformed reply, and an absent capability. It
checks request count, lease/fault state, and whether the menu waits for A.
The controller and command-completion suites check their actual selected source
paths. These are host checks; they do not establish controller feel, reset
behavior, SD recovery, or Saturn timing on a physical console.

The pinned SH-2 build links the selected menu with 97,160 code/data bytes,
9,540 BSS bytes, a 16,384-byte reserved stack and 7,988 bytes of body margin.
Its 488,770-byte image has SHA-256
`ad013b61287f1a21536657f6f214225972fc9714b8d606775ac31c7762b3f311`.
The build is a compile/link and resource check, not a hardware qualification.
