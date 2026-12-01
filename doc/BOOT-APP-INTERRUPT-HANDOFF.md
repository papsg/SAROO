# Retire MCU BootLoader interrupts before entering the App

Audit entry 77 is a conditional startup risk: the BootLoader runs RTX and
SysTick before it calls `load_app`. A branch into an App image does not reset
the Cortex-M7's interrupt controller. The previous App reset entry began
`SystemInit` with interrupts enabled and could receive a BootLoader tick
before installing its own vector table and initializing its scheduler. The
archived Cortex-M7 pending-tick control reproduced that timing window; no
physical STM32H750 or Saturn failure has been demonstrated.

This public adaptation takes the interrupt-ordering idea from paps-g's
private startup work (`a2f8f885`, `219eac42`, `6a0c0b6f`). It does not port
the private USB, diagnostics, retained fault reporting or custom App runtime.
There is no identified original tpunix issue or PR for this finding.

The BootLoader masks interrupts, stops SysTick, disables and clears all eight
NVIC interrupt banks, and clears pending SysTick and PendSV before switching
stacks and branching. It then re-enables PRIMASK so older App images can start
under their existing interrupt policy. All maskable interrupt sources have
already been retired at that point. Both original MDK startup and the GNU
link-check startup mask interrupts as their first reset instruction, clear
inherited BASEPRI/FAULTMASK/CONTROL, and keep interrupts masked through
`SystemInit` and C initialization. `SystemInit` repeats the retirement for
direct or other-loader entry, selects this image's vector table, and executes
the required barriers. `main` enables interrupts only after that sequence,
before using the selected RTX API.

[Arm Cortex-M7 Generic User Guide DUI0646C, §2.1.3, printed p. 2-8](https://developer.arm.com/documentation/dui0646/c)
defines the effect of PRIMASK. Its exception and NVIC descriptions explain
pending interrupts and vector selection. The selected [CMSIS RTX kernel](../Firm_MCU/RTE/CMSIS/RTX/rtx_kernel.c)
enables the RTOS tick at `osKernelStart`; the selected [SysTick provider](../Firm_MCU/RTE/CMSIS/OS_Tick/os_systick.c)
shows that this enables the hardware timer and its interrupt. The exact
BootLoader handoff and App reset operations are in [main.c](../Firm_MCU/Main/main.c),
[startup_stm32h750xx.s](../Firm_MCU/Startup/startup_stm32h750xx.s) and
[system_init.c](../Firm_MCU/Startup/system_init.c). This is an MCU startup
contract; no Sega CD command requirement applies.

## Validation and limits

`python3 -B -m unittest discover -s tests -p test_retained_boot_loader.py -v`
exercises the extracted production loader against a pending-tick/NVIC model,
healthy vector and file controls, and refusal cases. The previous public
source fails that handoff control; selected sanitizer and optimized runs pass
all four methods. `test_mcu_startup_registers.py` executes the extracted
`SystemInit` in both BootLoader and App profiles across affected and unaffected
chip revisions; the previous source fails inherited-source retirement, while
selected sanitizer and optimized runs pass all five methods. The previous
audit's separate QEMU timing model is supporting evidence, not firmware
execution.

The offline GNU App link succeeds with 166 vectors, 60,264 loaded bytes and
5,272 ITCM bytes free under LTO; the non-LTO link also passes with 64,544
loaded bytes and 992 ITCM bytes free. The LTO disassembly begins
`Reset_Handler` with `cpsid i`.
The complete BOOT `main.c` also compiles as a conditional object and its
`load_app` disassembly shows tick/NVIC retirement before `cpsie i` and branch.
The proprietary MDK assembly/link and an installed BootLoader/App pairing
were not run. The test models register requests, not physical peripheral
reassertion timing; this change is not a claim of Saturn/game qualification.
