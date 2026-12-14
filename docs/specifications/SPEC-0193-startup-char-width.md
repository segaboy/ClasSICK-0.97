<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0193 - CharWidth from the disk's own FONT resources (Mac startup profile)

2026-12-14; SRC-0658 / IMPL-0208 / TEST-0270. Owner decision T1-A: the Resource Manager reads the `FONT` resources of the selected
disk at run time; the repository holds no font bytes and no Apple code, and the parser is written from the published bitmap-font record.

**Service.** `_CharWidth` (`$A88D`), `FUNCTION CharWidth(ch: CHAR): INTEGER`, Mac only. Frame at the original SP: the return address (4),
the character (a word, the character in its low byte) and the two-byte result slot. The result is the width in pixels the pen advances
after the character is drawn (Apple's QuickDraw Text chapter; it includes the port's style and, for a space, SpaceExtra).

**Resource.** ID = 128 x txFont + txSize (Technical Note TE02: family ID in bits 7 to 14, size in bits 0 to 6); txSize 0 means the system font's
size, 12 (the TextSize page). Looked up as GetResource does (SPEC-0177): the application's map first, then the System map.
**Record.** `startup-font.c` reads the published font record: thirteen header words, bit image, location table, offset/width table
(`owTLoc` counts words from byte 16). A glyph's width is the low byte of its offset/width word; `$FFFF` or a character outside
firstChar..lastChar draws the missing glyph, whose entry follows the last character. The parser requires the tables it uses
(the image, `lastChar - firstChar + 3` location words, `lastChar - firstChar + 2` offset/width words) to lie inside the resource; it
does not require the end marker that the published description lists, because the selected disk's record does not carry one
(SRC-0658). Positive `nDescent` (very large tables) is refused.

**Refusals (the profile stops; the result slot, the port and ResErr are as they were).** Font number 1 (the application font: the global
that names it is not set by this profile), a styled port (txFace nonzero; the published width effects of styles are not implemented), a
nonzero spExtra, a size the disk lacks (the Font Manager would scale another), a record the parser refuses, no current port, or an
odd or out-of-RAM frame. A font that loads and is then refused stays resident. `cs_mac_font_wanted` holds the last FONT ID asked for
(profile state; the owner can read it with `--inspect`).

**Not served yet.** `_StringWidth`, `_TextWidth`, `_DrawChar`, `_DrawString`, `_DrawText`, `_GetFontInfo`, `_SpaceExtra`, styled widths,
size scaling, the application font, FOND and NFNT. Each needs its own SPEC when the Finder asks for it.
