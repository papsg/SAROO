# Optional FatFs enumeration workspace

Adapted from paps-g private commit `49a1c53d` (AUD-RES-033). The original
contribution identified that `f_readdir` needs either the FAT long-name
workspace or the exFAT entry-set workspace for one mounted volume, not both
at once. This public port changes only that function's local storage when
`FF_USE_LFN == 2 && FF_FS_EXFAT`. Both FatFs pointers refer to the same
aligned union, and the same volume-grant, rewind, output, failure and
directory-advance paths remain in place. Pathname operations still use
their separate buffers because they can need both representations.

The selected [FatFs configuration comments](../Firm_MCU/FatFS/ffconf.h)
define mode 2 as stack-backed long-name storage and state the two workspace
sizes. The [provider's macros and `f_readdir` body](../Firm_MCU/FatFS/ff.c)
define the exact capacities and use sites. At the time of this optional
trial, the standard App used `FF_USE_LFN=1`. It now uses `FF_USE_LFN=2`,
but remains FAT32-only; the `FF_FS_EXFAT` branch is still absent from its
compiled body. The optional mode remains for a future exFAT profile.

## Reproduction and result

The public parent is `c3d92a0`. The adapted
[host fixture](../tests/fatfs_enumeration_workspace.c) uses the real FatFs
implementation and a file-backed block device. It injects a workspace
probe immediately before `DIR_READ_FILE`, poisons the inactive pointer,
and checks alignment, information-object canaries, ordinary files,
long-name limits, two directory owners, reads after pathname lookups,
rewind, end-of-list, read failures, corruption refusal/fallback and
recovery. The [runner](../tests/test_fatfs_enumeration_workspace.py) copies
the source and records exact inputs and outputs in an ignored build folder.

```sh
git show c3d92a0:Firm_MCU/FatFS/ff.c > /tmp/saroo-ff-parent.c
SAROO_ENUM_SOURCE=/tmp/saroo-ff-parent.c SAROO_ENUM_EXPECT_SHARED=0 \
  SAROO_ENUM_OUTPUT=tests/build/fatfs-enum-parent \
  python3 tests/test_fatfs_enumeration_workspace.py -v
SAROO_ENUM_EXPECT_SHARED=1 \
  SAROO_ENUM_OUTPUT=tests/build/fatfs-enum-selected \
  python3 tests/test_fatfs_enumeration_workspace.py -v
```

Both runs pass three methods and their 12 formatted-media subcases. Their
12 result records are identical: 3,620 workspace checks and 122 injected
read failures in each run. An optional Cortex-M7 `-Os -fstack-usage`
compile with `SAROO_FAT32_ONLY=0`, `FF_USE_LFN=2` and
`FF_FS_REENTRANT=1` measures the direct `f_readdir` frame at 1,152
bytes in the parent and 640 bytes in the port, saving 512. This is a
direct frame measurement, not a whole-task stack bound.

The standard GNU App compile/link check succeeds with all 166 vector
slots and a 59,344-byte load image. Its flat image SHA-256 remains
`d4770c0eda8082a82c30b01b16e24350cf18c0fdb1460e987567de5aaa8c29b8`,
exactly the pre-port image. Nine existing directory/unlink methods
also pass. The GNU build is qualification only; the original MDK image
and physical Saturn behavior were not tested, and this optional exFAT
mode is not enabled in standard firmware.

## Optional exFAT synchronization workspace (audit lead 44)

Adapted from paps-g's private
`b483124c23bd33a5128981eff36aeb21306622cf`, the
[current FatFs `f_sync`](../Firm_MCU/FatFS/ff.c) uses only the raw exFAT
directory-entry buffer when `FF_USE_LFN == 2`. Synchronizing an existing
file does not decode its name. Other LFN modes keep their previous
workspace path. The selected App remains FAT32-only; the BootLoader
selects LFN1, so neither selected path enters this new branch.

For the optional App exFAT profile, a current-source Arm GNU 14.3.Rel1
`-mcpu=cortex-m7 -mthumb -Os -fstack-usage` compile measures the direct
`f_sync` frame at **1,224 bytes before and 712 after**, a 512-byte saving.
Build copies of the parent `83dbe68` and current `ff.c` with the same
`ff.h`, `ffconf.h` and `diskio.h`, defining
`SAROO_FAT32_ONLY=0` to reproduce that comparison. This is a direct
compiler frame, not a whole-task stack bound.

Five existing `FatFsSeekTests` methods pass in both ASan/UBSan and
optimized profiles: valid UTF-8 names after remount, failed directory
write, failed device sync, failed close and clean sync. Each exercises
both FAT32 and exFAT; the close case tests two failure modes. Run them
from the public root with `PYTHONPATH=tests python3 -B -m unittest -v`
and the matching `test_fatfs_seek.FatFsSeekTests.test_*` names in
[the runner](../tests/test_fatfs_seek.py), then repeat with
`SAROO_FIRMWARE_SAVE_PROFILE=release`.

Arm-GNU preprocessed App FAT32 and BootLoader exFAT sources are
byte-identical before and after the change. A fresh selected GNU App
link passes with the same 60,060-byte flat image and SHA-256
`4b5e04e4f924cc8ccdb0e343a482f637a46f24ac53a9b01ec9e361cf0ae0e8af`
as the parent. These host checks do not qualify a newly enabled exFAT
firmware profile or physical storage behavior.
