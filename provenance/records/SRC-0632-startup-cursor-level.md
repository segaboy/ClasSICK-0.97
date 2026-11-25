<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0632 - QuickDraw cursor nesting

Apple, *Inside Macintosh*, published 1985 edition, vol. I, pp. I-167–168,
describes the nesting counter. InitCursor establishes level zero and displays
the arrow. HideCursor decrements the counter and removes a visible cursor,
restoring its background. ShowCursor increments a negative counter and
redisplays the current cursor upon reaching zero. Extra shows leave the
level at zero. These are documented behavioral requirements for the complete
services. The initial level during boot, before InitCursor, is a separate
question. [Published QuickDraw chapter](https://vintageapple.org/inside_o/pdf/Inside_Macintosh_Volume_I_1985.pdf).

Apple's *A/UX Toolbox: Macintosh ROM Interface* (1990), Appendix D, Table
D-1, identifies the nesting level as a word at `$08D0` and the separate
visibility byte at `$08CC`. Daniel K. Allen (1990), chapter 1, p. 20,
lists `JHideCursor` and `JShowCursor` at `$0800` and `$0804`.
Only published interface facts were used. These later tables do not settle
the original reset values, register conventions or behavior at signed
overflow. SRC-0631 records the 1985 trap identifiers.
[Apple's table](https://bitsavers.org/pdf/apple/mac/a_ux/aux_2.0/030-0787-A_AUX_Toolbox_Macintosh_ROM_Interface_1990.pdf)
and [Allen's table](https://vintageapple.org/macprogramming/pdf/On_Macintosh_Programming_Advanced_Techniques_1990.pdf).

For the subsequent PBOpen observation, the published 1985 *Inside Macintosh*
Device Manager summary (II-202) and File Manager parameter table identify
`ioNamePtr` as the longword at parameter-block offset 18. The Device
Manager's naming convention starts driver names with a period.
SPEC-0119 identifies the seven counted names in the disk's boot header.
[Published manual](https://puyoman.net/documentation/Inside_Macintosh.pdf)
and [boot-header fields](../../docs/specifications/SPEC-0119-mac-boot-header.md).
