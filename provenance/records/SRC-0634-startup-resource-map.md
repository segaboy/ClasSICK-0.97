<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0634 - Resource Manager startup and the resource file map

Apple, *Inside Macintosh*, published 1985 edition, volume I, p. I-114
describes how InitResources uses the System resource file during startup.
SysResName supplies its name. SysMap holds its file reference number, and
SysMapHndl holds the handle to its map. InitResources returns the file
reference number to its caller. Pages I-128–131 describe the resource
header and the format of the map. [Published volume I](https://vintageapple.org/inside_o/pdf/Inside_Macintosh_Volume_I_1985.pdf).

SPEC-0152 implements the file lookup and raw map read. The separate
staging buffer, the diagnostic pause, and the 2 KiB capacity of the
test adapters are project choices. The selected disk's actual map length
comes from the recorded boot trials. [Measurements](../../docs/development/system-disk-resource-map-20261129.md).
