<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0635 - Original File Manager resource-fork open and logical EOF

Apple, *Inside Macintosh*, published 1985 edition, Volume II, pp. II-108–109,
describes PBOpenRF and the open parameter block. The call selects the
resource fork and supplies a reference for subsequent operations. A
null ioMisc selects the volume buffer. Page II-112 describes PBGetEOF,
including the input reference and the four-byte logical EOF returned
at ioMisc. Pages II-126–127 describe the file control blocks and the
length word at the start of their table. The first slot begins at offset
two. [Published volumes I–III](https://puyoman.net/documentation/Inside_Macintosh.pdf).

The one-slot native representation and conservative stops are ClasSICK
implementation choices. Resource Manager obligations, including the
system resource file's map handle and return value, are recorded in
[SRC-0634](SRC-0634-startup-resource-map.md).
