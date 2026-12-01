# SAROO firmware: FPGA05, MCU and menu

Host-built from public source commit `ca8e68597afa2eae6c3835035fa69b0836af8c34`.
The download contains `mcuapp.bin`, `ssfirm.bin`, checksums, installation
instructions, and a separately staged FPGA05 image. It does not contain an MCU
bootloader or FPGA06/FPGA80 image.

Read the included `README.md` before copying files to an SD card. The MCU and
menu are the ordinary install pair. The FPGA image is optional and rewrites
configuration flash; its source advertises revision `0x1205`. Check the actual
board and installed FPGA version first. A newer installed revision can be
downgraded by this image.

The menu, MCU and FPGA passed their respective host build and image checks.
This package has not been tested on a physical Saturn or across SAROO hardware
revisions. It is a prerelease for those reasons.
