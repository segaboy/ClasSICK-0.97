<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0637 - Screen dimensions and low-memory row length

Apple specifies a 512 by 342 pixel monochrome display for the Macintosh
128K. [Macintosh 128K technical specifications](https://support.apple.com/en-mo/112190).

Apple's published developer notes identify ScreenRow at $0106 as a word
giving bytes per row. The global-variable table in Inside Macintosh
identifies Scratch8 at $09FA as an eight-byte scratch area.
[Developer notes](https://spinsidemacintosh.neocities.org/tn405)
and [Inside Macintosh](https://puyoman.net/documentation/Inside_Macintosh.pdf).

[SRC-0631](SRC-0631-screen-size-vector.md) supplies the vector's name and
address. The argument layout in SPEC-0155 comes from the startup trials
and an explicit height hypothesis. Original firmware behavior remains open.
