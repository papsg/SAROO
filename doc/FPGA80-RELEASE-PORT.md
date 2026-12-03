# MCU80/FPGA80 release preparation

Public firmware downloads are planned as a matched MCU80/FPGA80 pair. This
record tracks the separate source, build and admission changes before any
installable release. It does not qualify an FPGA image for flashing or use
on a Saturn.

## FPGA build-runtime source (audit lead 40)

The [Dockerfile](../tools/fpga/Dockerfile) and
[launcher](../tools/fpga/run-quartus.sh) are direct source ports of paps-g's
private `a6f642479e2fc60c35724783108770feb5b9b8d1`. The recipe pins its
Ubuntu base, bootstrap CA package and Debian QEMU package by SHA-256. It
preserves the Debian QEMU notices in the runtime image and contains no
proprietary Quartus binaries. The
[tools guide](../tools/README.md#original-fpga-project-comparison) gives
the candidate build command and explains why rebuilding does not silently
replace the builder's accepted cached-image identity.

Validation on 3 December 2026: the two ported source files have the same
SHA-256 as their private originals; `bash -n` accepts the launcher. The
already cached, pinned amd64 image contains a byte-identical launcher, QEMU
copyright notice, package inventory and QEMU interpreter. The existing
builder still checks that image's exact ID. No new container image, FPGA fit,
firmware image or hardware result was produced by this source port.

This is a reproducibility input and build policy, not a Sega hardware
requirement. Quartus remains a caller-supplied installation governed by
[Altera's distribution terms](https://www.altera.com/downloads/fpga-development-tools/quartus-prime-lite-edition-design-software-version-25-1-linux).

## Supplemental post-fit timing review (audit lead 41)

The [timing-review script](../tools/fpga/timing-review.tcl) is a direct source
port of paps-g's private `a6f642479e2fc60c35724783108770feb5b9b8d1`.
It reports setup, hold, recovery and removal paths for every available
operating condition in a copy of a completed project. It adds no SDC exception
or external-delay assumption.

Validation on 3 December 2026: the public script's SHA-256 matches the
private source. It completed on a copied, previously built public FPGA05
project with pinned Quartus 25.1 and the cached runtime. Three operating
conditions produced twelve nonempty reports; every reported path group had
zero violations and the smallest reported slack was +0.186 ns. The copy,
complete log, reports and hash receipt are retained only in ignored
`tests/build/fpga-timing-review-20261203`. This validates the tool on that
fit, not the future FPGA80 fit or external Saturn/MCU/SDRAM timing.
