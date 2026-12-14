<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0658 - The published bitmapped font record and CharWidth

2026-12-14. Sources: Apple's *Inside Macintosh: Text* (chapter 4, the Font Manager: the bitmapped font ('NFNT') resource, which has the layout
of the older 'FONT' resource; Font Family IDs; Font Measurements; chapter 3, QuickDraw Text: CharWidth, TextFace, TextSize, DrawString), read
as published on dev.os9.ca and developer.apple.com; Technical Note TE02 (Font Family Numbers: the resource ID of a 'FONT' holds the family in
bits 7 to 14 and the size in bits 0 to 6, and a size-0 resource names the family); the ciderpress2.com description of the same record
(a third-party restatement, used only to confirm the ID scheme and field order).

What they give: the thirteen header fields in order (fontType, firstChar, lastChar, widMax, kernMax, nDescent, fRectWidth, fRectHeight,
owTLoc, ascent, descent, leading, rowWords); the bit image of fRectHeight rows of rowWords words; the bitmap location table; the
offset/width table whose high byte is the offset and low byte the width, with $FFFF for a missing character; owTLoc as the offset in
words from its own place in the record; CharWidth as the pen advance including style, plus SpaceExtra for a space; size 0 as the
system font's size, 12 in Roman systems; the system font as family 0 and the application font as the family named by a global.

What they do not give, and the profile does not do: the width effect of each style, fractional widths, scaling of a missing size, the
application font's global.

**Disclosure.** The owner approved reading the selected disk's FONT resources at run time (T1-A). While bringing the parser up, a
temporary diagnostic in the ROM's own service state recorded the header fields and the parser's status of the one font the Finder asked
for (Geneva, size 9). It showed that the record's offset/width table holds `lastChar - firstChar + 2` words (no end marker), which the
published description does not match, so the parser requires only the words it uses. The diagnostic is removed; no font value is copied into
the repository. The Finder's trap word at one further site (`$A9D2`) and its stack arguments were read; no instruction byte of its code
was read in this slice. The selected disk's hash was unchanged.
