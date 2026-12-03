# CD playback and media state

## Preserve the playback range across SEEK

Adapted from paps-g `4f123d38` (MCU-CDC-023), following the retained endpoint
work in `d78c74f` and `3a68c3d`. SEEK updates the pickup and its report. The
saved PLAY endpoints, endpoint forms and repeat history survive, so a later
PLAY with unchanged endpoints uses the previous range. The old FAD-seek path
replaced the range end with the end of the current audio track or the seek
address on a data track. The old track/index path also replaced the start.
Sega describes the lifetime of the range and repeat settings and defines
SEEK as a pickup move. [CD Communication Interface User's Manual
ST-162-062094, §4.2(3–4), printed pp. 37–38](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=25),
[§8.2.2 No. 2.2, printed p. 83](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=71).

Upstream introduced the earlier behavior for reported cases in Warriors of
Fate and Steam-Heart's. The tests exercise analogous authored CD command
sequences. Both games still require physical qualification.
[Warriors of Fate change](https://github.com/tpunix/SAROO/commit/d12cadbbc1976bd842f5f919af9ee3420027df15),
[Steam-Heart's change](https://github.com/tpunix/SAROO/commit/3268836f8f8b7e91aefc5a8fc32e322eb93399cb).

```sh
python3 -B -m unittest discover -s tests -p test_cdc_drive.py -v
SAROO_CDC_PROFILE=release make -C tests check-cdc-command-buffer
```

Set `SAROO_CDC_DRIVE_DIR` to the parent revision's `Firm_MCU/Saturn`
directory when running the drive fixture. The parent fails three methods
on range replacement and passes the bounded wait, missing-media, and
home-to-pause controls. The port passes 63 endpoint/seek combinations and
162 seek, resume and repeat sequences. Both the sanitizer and O2 runs pass
170 CD methods. The GNU MCU App loads 63,164 bytes with 2,372 bytes of ITCM
space. Physical CD timing and game playback remain unqualified.

## Report SEEK completion and status

Adapted from paps-g `13f35e65` (MCU-CDC-024/025). A successful SEEK
acknowledges with BUSY. A subsequent status query returns the settled
PAUSE or STANDBY state. An explicit seek outside the retained range raises
PEND when the repeat budget is exhausted. The handler returns that bit to
the existing dispatcher, which publishes it with CMOK and the usual SCDQ
condition. Inside-range seeks, remaining repeats, stop and pause add no
new PEND. The command never writes the event-clear register.
[ST-162-062094, §4.1(3), printed p. 33](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=21),
[§4.2(3–4), table 4.5 in the later manual](https://docs.exodusemulator.com/Archives/SSDDV25/segahtml/prgg/sysg/cdif/hon/p04_10.htm).

Run the drive fixture with `-k 'seek_'`. With `SAROO_CDC_DRIVE_DIR`
pointing at the parent, select the four new event and response methods.
The parent misses PEND in the boundary and dispatcher cases and replies
with the settled status. The no-event controls pass. The new tests cover
6,720 interval/repeat combinations, reversed bounds, both worker
acknowledgment paths with timeout and retry, and 56 status/position pairs.
Both CD profiles pass 174 methods. The GNU MCU App loads 63,196 bytes
with 2,340 bytes of ITCM space.
Physical interrupt timing and actual game waits remain unqualified.

## Continue playback through a pickup-preserving PLAY

Adapted from paps-g `b8c71ee2` (MCU-CDC-026/027/028). The disk worker can
acknowledge an update at the next read checkpoint and keep the current
sector reader, pickup and audio state. It checks for an update before
finishing the old range. A shorter range runs the ordinary end/repeat
decision at the new bounds. A file or directory reader and a PLAY that
moves the pickup use the existing pause and restart path. A paused reader
resuming midrange enters PLAY even with the seek delay configured.
[CD Communication Interface User's Manual, §4.2(3–4), table 4.5](https://docs.exodusemulator.com/Archives/SSDDV25/segahtml/prgg/sysg/cdif/hon/p04_10.htm),
[ST-162-062094, §8.2.2 No. 2.1, printed p. 82](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=70).

The port uses the public IRQ-protected idle publication for an actual pause.
An update waits for worker acknowledgment before publishing settings. The
worker checks the reader kind at acknowledgment because a read can fail
while the command waits. A timeout leaves the old range and repeat settings
in force. The public UART logger queues output without waiting for transmission,
so command publication does not block on the log between acknowledgment
and reply. The previous track-form restart and delayed status behavior were
introduced as compatibility changes. Physical game behavior remains open.
[Steam-Heart's change](https://github.com/tpunix/SAROO/commit/56f3e1d78d0ed30d06ee32d7112e8726dda2d6f8),
[Delayed PLAY change](https://github.com/tpunix/SAROO/commit/eb27380af199deeab20db35bf78ba42dee7761a6).

```sh
python3 -B -m unittest discover -s tests -p test_cdc_play_continuity.py -v
SAROO_CDC_PROFILE=release python3 -B -m unittest discover -s tests -p test_cdc_play_continuity.py -v
```

Set `SAROO_CDC_DRIVE_DIR` to the parent's `Firm_MCU/Saturn` directory to
reproduce eight failing methods and the valid delayed-start/read-error
control. The fixture runs the real disk task and command handler with
authored sectors and a host thread gate that models command-task preemption.
It covers 64 active/old-end updates, shorter ranges, repeat, delayed resume,
file/directory replacement, timeout and reader failure. Both CD profiles
pass 183 methods. The 13 disc/save handoff methods also pass. The GNU MCU App
loads 63,228 bytes with 2,308 bytes of ITCM space. Physical scheduling,
audio timing and game playback remain unqualified.

## Return the complete file-abort response

Adapted from paps-g `6deb9795` (MCU-CDC-029/030). A successful file-abort
command publishes all four response words before raising EFLS. An active
file or directory operation uses the bounded same-disc pause, which
retains read-ahead data and the host's buffered sectors and selectors.
Directory abort also clears the retained directory information. A timeout
returns WAIT and leaves EFLS for an eventual successful command.
[ST-162-062094, §8.2.8 No. 8.6, printed p. 101](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=89),
[CD Communication Interface User's Manual, §8.1, command response conventions](https://docs.exodusemulator.com/Archives/SSDDV25/segahtml/prgg/sysg/cdif/hon/p08_10.htm).

Run the drive fixture with `-k abort_file` and set `SAROO_CDC_DRIVE_DIR`
to the parent to reproduce stale reply words and cache invalidation.
The timeout and late-acknowledgment control passes on the parent and
the port. The tests check 144 reply cases, both worker pause paths,
and retained filter, buffer and cache state. Both CD profiles pass
186 methods. The GNU MCU App loads 63,228 bytes with 2,308 bytes of ITCM
space. Physical command and interrupt timing remain unqualified.

## Use the disc playback range after file access

Adapted from paps-g `0b8d2172` (MCU-CDC-031). File and directory operations
keep their numeric worker bounds and mark the retained PLAY range as the
disc default. A PLAY with unchanged endpoints then uses the first sector
and lead-out of the current disc. An explicit SEEK also uses those disc
bounds when deciding whether to raise PEND. Successful PLAY publishes the
resolved range and endpoint forms. WAIT and refusal leave file ownership
and its bounds intact. The port uses the existing position parser and one
bit in the existing endpoint byte.
[ST-162-062094, §6.2.3(3), printed p. 53](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=41),
[§8.2.2 No. 2.1, printed p. 82](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=70).

Run the drive fixture with `-k file_range` and point `SAROO_CDC_DRIVE_DIR`
at the parent to observe the wrong PLAY range, SEEK event and disc-retry
range. The failed-handoff, worker-bound and background-audio controls pass
on both revisions. The port covers 168 PLAY and 132 SEEK combinations
across active, completed, aborted and initialized file work. Both CD
profiles pass 191 methods. The GNU MCU App loads 63,276 bytes with
2,260 bytes of ITCM space. Physical game playback remains unqualified.

The 3 December test-depth follow-up adapts paps-g private `0b8d2172` without
changing production code. It fills the final packed CD INDEX slot (2047) and
checks 1,536 PLAY start/end requests across the first, middle and last tracks,
including every index byte. This exercises the INDEX resolution described by
[ST-162-062094, §8.2.2 No. 2.1, printed p. 82](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=70).
The complete public drive suite passes 59 methods in both sanitizer and
optimized profiles (one optional RTL check skipped). Changing the fixture's
packed-index base by one fails the new boundary case while the existing sparse
99-track control still passes. This is host coverage, not physical TOC or game
qualification.

## Return unavailable TOC and session metadata

Adapted from paps-g `748bfd8d` (MCU-CDC-032/033). With the tray open or no
disc present, a session query returns all ones in its data words and a
TOC transfer streams 204 all-ones halfwords. The TOC cache stays available
for mounted-disc queries. The existing transfer admission returns WAIT
while another transfer owns the FIFO. Session replies use the ordered
four-word command helper. TOC data is written after counter and direction
setup and before enabling its data interrupt.
[CD Communication Interface User's Manual, §8.2.1 Nos. 1.5 and 1.6](https://docs.exodusemulator.com/Archives/SSDDV25/segahtml/prgg/sysg/cdif/hon/p08_11.htm).

```sh
python3 -B -m unittest discover -s tests -p test_cdc_bounds.py -v -k toc_
python3 -B -m unittest discover -s tests -p test_cdc_replies.py -v -k session
```

For the parent controls, set `SAROO_CDC_BOUNDS_SOURCE` or
`SAROO_CDC_REPLY_SOURCE` to the parent revision's `saturn_cdc.c`.
Both unavailable-media methods fail on the parent. Mounted TOC,
busy transfer, and valid session methods pass on both revisions. The
port checks 1,024 unavailable and 18,432 available session replies,
TOC cache and FIFO order, and 24 busy transfer cases. Both CD profiles
pass 196 methods. The GNU MCU App loads 63,308 bytes with 2,228 bytes
of ITCM space. Physical tray transitions, TOC-loading timing and
multi-session disc behavior remain unqualified.
