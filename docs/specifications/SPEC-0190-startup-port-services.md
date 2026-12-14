<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0190 - OpenPort (`A86F`), SetPort (`A873`) and GetPort (`A874`) for the Mac startup profile

2026-12-14; SRC-0657 / IMPL-0207 / TEST-0269. `PROCEDURE OpenPort(gp: GrafPtr)`, `PROCEDURE SetPort(gp: GrafPtr)` and `PROCEDURE GetPort(VAR gp:
GrafPtr)`. Slots `$06F`, `$073` and `$074`. Frame at the original SP: the return address (4) and one four-byte argument. All three need a
launched application whose `_InitGraf` has run (SPEC-0172): the current port is the QuickDraw global `thePort`, the long that the pointer
stored at A5 points to.

Published (SRC-0657): OpenPort allocates the port's `visRgn` and `clipRgn`, initializes the record as InitPort's table says and makes it the
current port; the table gives `portBits` as `screenBits`, `portRect` and `visRgn` as the screen's bounds, `clipRgn` wide open, a white
background pattern, black fill and pen patterns, a one-by-one pen at (0, 0) in `patCopy` with hide level 0, the system font (0), plain, `srcOr`,
size 0, no extra space, black on white, and no saved picture, region or polygon and no graphics procedures. SetPort makes the given port
current; GetPort returns the current port.

OpenPort takes two blocks of 14 bytes from the current zone (a master pointer and a ten-byte rectangular region, the way NewRgn lays a
region out), then the shared core (`cs_quickdraw_open_port`) writes the 108-byte record and both regions, with `visRgn` the screen
rectangle (0, 0, 342, 512) and `clipRgn` (-32768, -32768, 32767, 32767), and thePort becomes the record. A record that is odd, outside RAM,
below `$828` or overlapping the frame or the regions, a zone without room, or a missing `thePort` cell stops the profile with no guest
byte changed and the allocator's cursor unmoved. SetPort checks only that the 108 bytes lie in RAM at an even address and writes only
thePort. GetPort stores through a variable that passes the same checks and does not overlap thePort's cell. Registers and flags are kept.
