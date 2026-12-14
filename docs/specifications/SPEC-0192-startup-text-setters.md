<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0192 - TextFont (`A887`), TextFace (`A888`), TextMode (`A889`) and TextSize (`A88A`) for the Mac startup profile

2026-12-14; SRC-0657 / IMPL-0207 / TEST-0269. `PROCEDURE TextFont(font: INTEGER)`, `TextFace(face: Style)`, `TextMode(mode: INTEGER)` and `TextSize(size: INTEGER)`. Slots
`$087` to `$08A`. Frame at the original SP: the return address (4) and a two-byte argument (a Style is one byte, passed in the high byte of the word).

Published (SRC-0657): each sets the matching field of the current port, `txFont` (offset 68), `txFace` (70, one byte), `txMode` (72) and `txSize` (74) of the
108-byte GrafPort record, and does nothing else. The profile stores the argument there. With no current port (thePort NIL) or a port pointer that is odd,
below `$828` or outside RAM it stops with no guest byte changed. No text is drawn or measured: StdText, DrawChar, DrawString, DrawText, TextWidth,
CharWidth, StringWidth and GetFontInfo are not served (decision T1 in the receipt). Registers and flags are kept.
