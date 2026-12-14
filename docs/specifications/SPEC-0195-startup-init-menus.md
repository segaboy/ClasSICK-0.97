<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0195 - Empty monochrome menu list at startup

2026-12-14. SRC-0660 / IMPL-0210 / TEST-0272. Mac only. Exact trap
$A930, Toolbox slot $130. The four-byte frame holds only the return PC.
Preserve the guest stack, registers and current drawing port. The 286
continues to refuse Launch.

Admit once per launched application after InitGraf, a successful application
InitFonts and InitWindows. The screen must still be the original 512 by
342 monochrome surface. Require a valid caller and available application
heap space even if the current zone names the system heap. Reject a bad
frame, overlap with writes, missing prerequisites, repeat or allocation
failure before changing the list, screen or allocator.

Create one application-zone handle. The internal empty payload reserves
three words for the pull-down list, right edge and definition selector,
one for the submenu list and a long for saved title bits. All twelve bytes
are initially zero. This is an original private representation. Publish
the master pointer at MenuList ($A1C). Repaint just rows 0 through 19
with the W1/W2 bar from SPEC-0174, including its two upper corners.
Preserve all pixels below, including any changes since InitWindows.

Tests must check stack balance, application allocation extent, the
published handle, cleared record, actual bar repair, unchanged desktop
and refusal paths. Observe the next selector after the return separately.
No color resources, titles, definitions, menus, events or interaction
are admitted by this step.
