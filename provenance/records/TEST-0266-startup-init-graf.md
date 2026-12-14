<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0266 - InitGraf and InitFonts after Launch checks

2026-12-13; SPEC-0172 / SPEC-0173 / IMPL-0204 / SRC-0654. `tests/startup-quickdraw.c` (96 checks) places
the globals in a fixture and compares every byte with values derived by hand in the test: the nine field
addresses, the pattern densities by bit count, the complement relation of `ltGray` and `dkGray`, the
arrow's mask recomputed independently as a dilation of its image, the screen record, the cell at A5,
repeated calls, the lowest and highest accepted pointers, and fourteen refusals (odd or zero arguments,
an empty or inverted world, a pointer below the world or above A5 minus four, and spans that overlap the
kept frame), each of which leaves every byte of memory unchanged. Thirteen deliberate defects in the core (scratch copies) are each caught; one
more changed no outcome and was removed.

`tests/startup-launch.S` and `scripts/Test-StartupLaunch.py` add four authored applications. `init-graf`
sets fourteen registers to distinct values, calls `_InitGraf` with a pointer four bytes below A5 and then
`_InitFonts`, and records the registers, the stack pointer, the status register and the handle in the
System map's font record; the suite requires the hand-derived 130 bytes, the cell at A5, the font block
(handle, master pointer and the authored stand-in payload), that all registers are unchanged and that the
stack pointer is as before. `init-graf-bad` passes a pointer two bytes below A5 and must stop at the
refusal with nothing written. `init-fonts-absent` has no font in the System map and must stop after the
globals are written, and `init-fonts-app` has a `'FONT'` 12 in the application's own map and must stop
at the second `_InitFonts`. All four pass on the Mac; on the 286 all four stop at POST `$D2` with the
caller's guard intact. Fifteen deliberately wrong expectations (four layout shifts, a flipped bit at
ten positions across the 130 bytes, the font payload) are each caught, and a defect in the application-map test (always true) is
caught by `init-fonts-app`. On the selected disk the request after `_InitGraf` is a second `_InitFonts`
(served) and then `_InitWindows` (`A912`, not served). Developer-build result; the pinned Windows
qualification has not been run.
[Exact identities, commands and limits](../../docs/development/system-disk-init-graf-20261213.md).
