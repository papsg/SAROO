# RTX resource adaptations

These checkpoints adapt selected paps-g work to the public v0.8-derived tree.
Each source change is measured against its actual public parent. The original
Arm copyright and Apache-2.0 notices remain in the selected provider files.
The GNU and QEMU checks below do not qualify MDK output, physical scheduling,
or a Saturn game.

## Omit round-robin work when the configured scheduler disables it

Original implementation: **paps-g**, private commit `b483124c`,
AUD-RES-024. Public adaptation: add the existing `OS_ROBIN_ENABLE` configuration
gate to the retained runtime timeout check in `rtx_system.c`. The standard
`RTX_Config.h` sets the switch to zero; `rtx_kernel.c` copies the configured
timeout at initialization, and the selected provider inventory has no later
timeout writer. Explicit yield, priority preemption, timer callbacks, delay
retirement and dispatch remain outside the gated block. A future runtime
round-robin setter would require revisiting this specialization.

[Arm's RTX configuration reference](https://arm-software.github.io/CMSIS_5/RTOS2/html/config_rtx5.html#RoundRobin)
defines `OS_ROBIN_ENABLE` as the round-robin switch and describes its timeout.
The pinned [RTX 5.5.1 tick handler](https://github.com/ARM-software/CMSIS_5/blob/b5f0603d6a584d1724d952fd8b0737458b90d62b/CMSIS/RTOS2/RTX/Source/rtx_system.c#L117-L163)
already tests the runtime timeout. The extra compile-time gate follows the
actual project configuration; it is a SAROO size specialization, not an Arm
erratum or a correction to the enabled scheduler.

The fresh GNU App baseline at public `a4aeb86` loads 59,640 bytes and leaves
5,896 ITCM bytes. With only this source change, it loads **59,576 bytes**, saving
64, with 5,960 free. Static DTCM remains 50,904 bytes. The linked
`osRtxTick_Handler` falls from 276 to 208 bytes. The no-LTO App also links
(63,892 load / 1,644 free) and its BootLoader object compiles. These are link
sizes, not measured tick latency or peak stack use.

Both old and selected tick sources were target-compiled at `-Os` with
`OS_ROBIN_ENABLE=1`. After excluding assembler source-location comments, all 69
tick-handler instruction/directive lines are byte-identical. Four existing
configured RTX host methods pass, including tick/delay wrap and the enabled
software-timer control. The actual Cortex-M7 QEMU/LTO `delay` case passes with
the selected public provider. The complete GNU LTO App, no-LTO App and
BootLoader object all build. No new firmware was installed.

Reproduce with `firmware-build mcu` and `firmware-build rtos-check` using the
explicit toolchain, CMSIS, STM32 and RTX roots documented in
[the offline build instructions](../tools/README.md#original-mcu-app-compilelink-check).
Run `python3 -m unittest discover -s tests -p test_rtx_profile.py` for the
configured-profile controls. Compare the same public parent and candidate
with fresh output directories; the original private image sizes are not used
as the public baseline.

## Specialize the configured RTX allocation policy

Original implementation: **paps-g**, private commit `b483124c`, AUD-RES-020.
The public adaptation gates the selected thread, default-stack, mutex and
semaphore fixed-pool branches with their `RTX_Config.h` switches while retaining
the runtime pool-pointer and ownership checks. The pinned `rtx_lib.c` constructs
each fixed-pool pointer from precisely these switches, and `rtx_kernel.c`
copies those pointers into runtime state during initialization. Standard SAROO
sets all four switches to zero, so these branches cannot select a fixed pool.
The nonzero configuration still reaches the original runtime checks. The
selected semaphore provider is now an owned source in both original MDK
targets; the GNU builder verifies its selection and its recorded source hash.

[Arm's RTX memory-pool configuration](https://arm-software.github.io/CMSIS_5/RTOS2/html/config_rtx5.html)
describes the object-specific fixed-block pools. The pinned
[RTX 5.5.1 configuration initializer](https://github.com/ARM-software/CMSIS_5/blob/b5f0603d6a584d1724d952fd8b0737458b90d62b/CMSIS/RTOS2/RTX/Source/rtx_lib.c#L486-L539)
is the source of the compile-time pointer relationship. The new selected
semaphore source retains Arm's Apache-2.0 header; the recorded original hash
identifies the unmodified pinned provider. This is a configured-size
specialization, not a change to the CMSIS allocation API.

On the exact public parent `614562f`, the GNU LTO App loads 59,576 bytes and
leaves 5,960 ITCM bytes. The selected App loads **59,380 bytes**, saving 196,
and leaves 6,156 free. The no-LTO App falls from 63,892 to 63,648 loaded bytes,
saving 244 and leaving 1,888 free. Static DTCM stays 50,904 bytes in both
build modes. The two App builds and BootLoader object compile. Actual
Cortex-M7/QEMU LTO `delay`, `mutex` and `pool` cases pass, as do the builder's
Rust tests, formatting and strict Clippy checks. With all four fixed-pool
switches enabled, target-compiled thread, mutex and semaphore disassemblies
match their exact-parent providers (1,986, 529 and 481 lines respectively).
The QEMU cases exercise the standard disabled-fixed-pool configuration;
enabled fixed-pool runtime behavior is not qualified on hardware. The first
runtime-pointer-only adaptation saved 196
LTO bytes but grew the no-LTO image by 60 bytes, so it was replaced by this
compile-time gate. No firmware was installed.

Reproduce with the same [offline GNU build instructions](../tools/README.md#original-mcu-app-compilelink-check)
on public parent `614562f` and this checkpoint, using fresh output directories.
Run `firmware-build rtos-check --case delay`, `--case mutex` and `--case pool`
with `--lto` and the same pinned dependencies. MDK output, physical allocation
timing and Saturn games remain unqualified.

## Read ticks directly in the privileged RTX profile

Original implementation: **paps-g**, private commit `b7ae381d`, AUD-RES-027.
The selected RTX 5.5.1 configuration sets `OS_PRIVILEGE_MODE=1`. Its kernel
startup selects privileged Thread mode, and its thread creation takes the
exception-return privilege bit from that same configuration. The selected
provider has no per-thread privilege override. The public adaptation reads
the aligned 32-bit tick through a volatile lvalue in this configuration,
retaining one non-inlined `osKernelGetTickCount` owner and the original Event
Recorder callback. The unprivileged configuration retains the original
IRQ/mask decision and SVC route. No wait, lock or scheduler mutation uses
this shortcut.

[Arm's RTX privilege configuration](https://arm-software.github.io/CMSIS_5/RTOS2/html/config_rtx5.html)
defines this processor-mode switch. The
[CMSIS tick API](https://arm-software.github.io/CMSIS_5/RTOS2/html/group__CMSIS__RTOS__KernelCtrl.html)
returns a rolling kernel tick and may be called from an ISR. The pinned
[RTX 5.5.1 kernel source](https://github.com/ARM-software/CMSIS_5/blob/b5f0603d6a584d1724d952fd8b0737458b90d62b/CMSIS/RTOS2/RTX/Source/rtx_kernel.c#L622-L653)
shows the original SVC/IRQ routing; the project's selected thread provider
supplies the configuration-based privilege state. Arm's license remains in
the source and the selected source hash is recorded in RTX provenance.

On public parent `9caafd8`, the GNU App loads 59,380 bytes with LTO and 63,648
without. The selected images load **59,340** and **63,612** bytes, saving 40
and 36 respectively; static DTCM remains 50,904 bytes. The linked getter is
12 bytes instead of the original 40-byte wrapper plus 12-byte SVC reader.
The no-LTO selected object still refers to `EvrRtxKernelGetTickCount`, so a
configured callback is not silently removed. With `OS_PRIVILEGE_MODE=0`,
the exact-parent and selected target disassemblies match across 759 lines.
Both App builds and BootLoader object compile, and actual Cortex-M7/QEMU LTO
`syscounter` and `delay` contracts pass. These checks establish source and
simulator behavior; they do not measure physical timing, exception cost or
game responsiveness. No firmware was installed.

## Keep deferred callback dispatch compact

Original investigation: **paps-g**, private commit `4f0f37ae`, AUD-RES-034.
The preceding public RTX owner still uses a `switch` over sparse object IDs.
Its GNU LTO image contains a nine-entry jump table for the deferred callback
router. The public adaptation reads the object ID once and uses independent
equality branches. The IDs are distinct, so exactly one registered callback
can run for an object; unrecognized IDs run none. The public message-queue
callback route added by SSR-068 is retained. The final thread dispatch stays
after complete queue drainage. No global compiler option, new scheduler state,
or change to other command dispatchers is introduced.

The pinned [Arm RTX 5.5.1 PendSV and post-process source](https://github.com/ARM-software/CMSIS_5/blob/b5f0603d6a584d1724d952fd8b0737458b90d62b/CMSIS/RTOS2/RTX/Source/rtx_system.c#L163-L213)
defines the original callback routing and final thread dispatch. This public
version also retains its earlier selected queue-object route and Arm's
Apache-2.0 notice. The private experiment used a function-local GNU
`optimize("no-jump-tables")` attribute; the public version obtains the same
linked savings through ordinary C branches. [GCC 14.3's function-attribute
reference](https://gcc.gnu.org/onlinedocs/gcc-14.3.0/gcc/Common-Function-Attributes.html#index-optimize-function-attribute)
advises against using that attribute in production; its
[code-generation reference](https://gcc.gnu.org/onlinedocs/gcc-14.3.0/gcc/Code-Gen-Options.html#index-fno-jump-tables)
describes jump-table suppression. The source rewrite is a local adaptation of
paps-g's finding, not a newly discovered RTX correctness defect.

On exact public parent `bb1da82`, the GNU LTO App loads 59,376 bytes and its
linked `osRtxPendSV_Handler` occupies 148 bytes. This version loads **59,344**
and the handler occupies **116**, saving 32 bytes. The no-LTO image falls from
63,616 to **63,588** bytes and its handler from 160 to **132**, saving 28.
Static DTCM remains 50,904 bytes. Both 166-vector App builds and the
BootLoader object compile. An alternative `else if` source layout gave no
image saving; the attribute and final independent branches gave the same
32/28-byte results. These are linked sizes, not measured runtime latency.

The new `rtos-check --case dispatch` runs the actual selected Cortex-M7 RTX
provider in QEMU. It posts all 256 possible object IDs at all 16 ring offsets:
4,096 objects, 96 expected callbacks, and complete ring drainage. The exact
parent and final source pass with identical 5,157 assertions in LTO; the final
source also passes without LTO. Existing actual deferred-ring retirement
controls pass with both RTX atomic settings, and the ISR message control
passes. A pinned-Arm-provider negative control fails at the exact callback
assertion for the SAROO-added message-queue ID; it deliberately omits earlier
public queue routing and is not the exact parent for this size comparison.
The builder pins the final selected `rtx_system.c` hash alongside the
original pinned Arm provider. Reproduce with the explicit pinned arguments in
[the offline MCU and RTOS instructions](../tools/README.md#actual-rtx-api-contracts-offline),
using a new output directory for each parent/candidate mode. IRQs are masked
for the callback matrix; QEMU and GNU linking do not establish concurrent
hardware timing, MDK output, installed firmware behavior, or Saturn games.

## Native allocation coverage follow-up

Ported and adapted from **paps-g**, private `b483124c` (audit lead 47).
The earlier allocation-policy section above records the tests available at
that checkpoint. The new
[`test_rtx_allocation.py`](../tests/test_rtx_allocation.py) compiles current
public RTX thread, mutex, semaphore, common-memory and memory-pool providers
into a Cortex-M7 QEMU fixture. The selected kernel initializer is extracted
from current public source. Arm's
[RTX fixed-block configuration reference](https://arm-software.github.io/CMSIS_5/RTOS2/html/config_rtx5.html)
defines the optional object pools. Standard SAROO keeps their switches at
zero; the fixture enables the relevant switches only in temporary test builds
to exercise their allocation and return paths.

Across common/fixed configurations and both atomic settings, 286 lifetime
cases pass. Another 818 allocator-range and failed-thread-cleanup cases pass
with both pool configurations, for 1,104 valid QEMU cases total. The two
atomic variants produce identical complete output for each pool configuration;
the two range variants also match. Three deliberate source changes that ignore
the thread pool, leak a failed thread control block or free a fixed stack to
the common allocator fail the fixture while the selected source passes.
The existing common-pool QEMU test and four RTX profile tests also pass.

This adds only test and reproduction files. Service calls enter directly and
the fixture models exception return and deferred processing explicitly. It
does not qualify asynchronous interrupts, STM32/Saturn timing, installed
firmware, or the optional fixed-pool configuration on hardware. Reproduce it
with the environment and command in the
[offline build instructions](../tools/README.md#original-mcu-app-compilelink-check).
