# Remaining selected port follow-ups

These changes compare selected private patches with the public source in its
normal build. Source tests reproduce the missing behavior before each port and
check a valid control after it. They do not establish Saturn hardware timing.

| Audit lead | Original private work by paps-g | Public change | Validation and limit |
| --- | --- | --- | --- |
| 25 | `63e0e2b4`, `saroo-menu-cd-progress.patch` | Report `CD sector TIMEOUT` when the existing no-progress deadline expires. | Exact-source 25-case CD transfer host suite and isolated SuperH menu build pass. This changes only the diagnostic text. |
| 62 | `dc3468de`, `saroo-sd-command-wait.patch` | Log the actual CMSIS semaphore result alongside SDMMC CMD/STA, instead of naming every failed wait an IRQ timeout. | Exact-source failed-wait matrix is red before the change and passes after; MCU build checks the target. Return values and recovery are unchanged. |
| 22 | `ce4de2ff`, `saroo-menu-cd-power.patch` | Name CD power admission/completion timeouts, mismatched SMPC completion and the CD ready timeout at their existing return sites. | Exact-source CD power tests cover each failure and valid power cycles; isolated SuperH menu build checks the target. The deadline and routing rules are unchanged. |
| 363 | `a6f64247`, private `tools/fpga_build.py` | Search the staged FPGA output tree for `hs_err_pid*.log`, including nested compiler output. | Rust test checks clean, top-level and nested cases; FPGA build-tool tests pass. No new FPGA image or hardware qualification is claimed. |

For lead 363, `cargo test --offline --locked --manifest-path tools/Cargo.toml
-p firmware-build --bin firmware-build` passes all 29 builder unit tests.
The broader package test command fails four unrelated vendored
`generic_array_hex` integration cases with “Formatting argument out of range”
on the installed Rust toolchain; those results are not counted as a pass.

The checked-in [CMSIS-RTX semaphore implementation](../Firm_MCU/RTE/CMSIS/RTX/rtx_semaphore.c)
distinguishes resource and parameter failures as well as timeout. The result is printed
only on the existing failed-wait branch; the message does not infer which
hardware event was absent.

The [Sega CD Block User's Manual ST-162-062094, sections 4.1–4.3](https://antime.kapsi.fi/sega/files/ST-162-062094.pdf#page=21)
describes drive status and command behavior. The ten-second no-progress budget
is a local firmware policy, not a maximum required by the manual.
