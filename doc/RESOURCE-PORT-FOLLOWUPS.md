# Resource and layout follow-ups from private development

These direct-source ports bring five independently reviewed source differences
from paps-g's private development into this fork. The original SAROO baseline
remains credited to tpunix and its contributors. Each change was validated on
public `main` before its commit. Target builds and host fixtures are not Saturn
hardware qualification. No USB stack, diagnostic firmware, CDON recipe or
private build framework is included.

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
