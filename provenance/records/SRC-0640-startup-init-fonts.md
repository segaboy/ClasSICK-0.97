<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0640 - Published InitFonts contract and the system font resource

2026-12-12. Reuse eligible published editions: Apple's *Inside Macintosh: Text*
(Font Manager chapter) for four facts. InitFonts takes no arguments and is called
once after InitGraf; if the system font is not already in memory it reads it into
memory; a 'FONT' resource's ID is the font number times 128 plus the point size;
the system font is Chicago at size 12, family 0 maps to the system font and a
default size of 0 means 12. The page and section labels the host displayed were
Text-31, Text-190, Text-191, Text-207, Text-222 and te_505, read through web
search results, not against a held copy of the volume. A human provenance reviewer
must confirm the exact edition and pages (open item). That volume postdates the
original 64K ROM and does not establish the original ROM's behavior, including its
low-memory system-font variables and the failure behavior of an absent font
(decisions D2 and D4, unverified). SRC-0639 and SRC-0636 already cover the
Resource Manager map layout and the Pascal frame convention this service reuses.

No manual sample, Apple/Microsoft code, ROM/media bytes, disassembly, emulator
dependency code or game code informed the implementation, which reuses the
original bounded lookup of IMPL-0188. A private scratch build, kept outside the
repository, recorded for the selected System Disk only that its resource map holds
'FONT' 12 (found, 2,940 bytes long, system-heap attribute) and the trap words that
followed InitFonts. The repository carries no font data; the font is read from the
mounted medium at run time and no font bytes were recorded.

Claude (Sonnet 5.5) wrote and tested the change from original project code and
authored callers, working in a Linux developer environment.
[Canonical receipt](../../docs/development/system-disk-init-fonts-20261212.md).
