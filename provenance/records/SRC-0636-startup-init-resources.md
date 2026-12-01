<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0636 - Resource Manager initial map, loading and Pascal function result

Apple's published 1985 *Inside Macintosh*, Volume I, pp. I-95–96 and
I-114, gives the Pascal result convention and the startup function's
file reference and map handle. Pages I-129–130 describe the information
installed in a map after it enters memory, its reference records and
name list. Pages I-118 and I-132–134 document loading, resource-file
attributes and Resource Manager globals. [Published volume I](https://vintageapple.org/inside_o/pdf/Inside_Macintosh_Volume_I_1985.pdf).

The published global-variable table identifies the low-memory slots and
gives the width of ResLoad as a word. This implementation uses a nonzero
word for enabled, keeps its single startup map in the system zone and
admits files whose ordinary resources can remain unloaded. Those choices
bound this implementation. [Published volumes I–III](https://puyoman.net/documentation/Inside_Macintosh.pdf).
