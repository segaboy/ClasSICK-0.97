<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0186 - SetCursor (`A851`) for the Mac startup profile

2026-12-14; SRC-0656 / IMPL-0206 / TEST-0268. `PROCEDURE SetCursor(crsr: Cursor)`; the cursor record is passed by address. Trap index
`$051`. Frame at the original SP: the return address (4) and the record's address (4). Published (SRC-0656): the record is sixteen
words of image, sixteen of mask and the hot spot (68 bytes); the global `TheCrsr` (`$844`) is the current cursor.

The profile copies the 68 bytes to `$844` and returns. It has no mouse, vertical-retrace task or cursor drawing yet, so nothing is
displayed and the neighbouring cursor globals (the cursor state, rectangle and hooks) are untouched. A record that is at an odd address,
outside guest RAM, overlapping the ROM's workspace or overlapping `TheCrsr` itself stops the profile with no guest byte changed.
