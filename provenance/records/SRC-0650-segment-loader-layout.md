<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0650 - Segment Loader published interface

2026-12-12. Apple's published *Inside Macintosh: Processes*, chapter "Segment Manager"
(web pages and the PDF of the same chapter), describes the jump table and segment 0: the
jump table is part of the A5 world, is created by the linker and is stored in segment 0, the
`'CODE'` resource with ID 0, whose elements are listed in order as the size above A5, the size
of the globals (application plus QuickDraw), the length of the jump table, the A5 offset of the
jump table (held in `CurJTOffset`) and the table itself. It gives the segment header as four
bytes holding the offset of the first routine's entry from the start of the jump table (two
bytes) and the number of entries (two bytes), and describes an unloaded entry as an offset word
followed by an instruction that pushes the segment number and the `_LoadSeg` trap, and a loaded
entry as the segment number word followed by a `JMP` in the last six bytes. The figure labels
that carry the field widths are images, so the widths in SPEC-0168 are decisions L1 and L2. The
*Runtime Architectures* "'CODE' 0" page adds that every application's jump table offset from A5
is 32, that the bytes above A5 are 32 plus the table length, that entries are eight bytes, that a
call is `JSR offset(A5)` landing two bytes into the entry, and that the segment manager adds the
entry's offset to the double-dereferenced segment handle. *Inside Macintosh: Memory*,
"Introduction to Memory Management", gives the A5 world's contents (globals, QuickDraw globals,
the 32 application parameter bytes whose first long word points at the QuickDraw globals, the
jump table), that `CurrentA5` points at the boundary between the globals and the parameters,
and that the heap grows up from the partition's low end while the stack grows down from the A5
world. The Processes introduction places `'CODE'` segment 1 in the application heap. Technical
Note PS01 was seen only as a search excerpt: it quotes Inside Macintosh Volume II, page 53, that
`_Launch` can be called only from assembly language, and shows `_Launch` taking a pointer to a
launch parameter block in A0 with a name pointer (`pfName`) and a parameter word (`param`), which
matches the caller stack the selected disk presents; the page itself was not fetched (the host
refused it), and nothing in this slice relies on more than that excerpt. All pages were read as
text through the host's web search and fetch tools, not against a held copy of the books.

Two search results were not opened because the project's clean-room policy excludes them: a
mirror of Apple's ROM source code and a third-party emulator's loader implementation. The
instruction words come from the Motorola 68000 programmer's reference and Apple's published
trap list. No manual sample, Apple/Microsoft code, ROM or media instruction bytes,
disassembly, emulator dependency code or game code informed the implementation, and the
repository carries no file data from the medium. Decisions L1 to L4 restate profile choices the repository already recorded in SPEC-0032, SPEC-0034 and
SRC-0130 (four big-endian long words, header-inclusive routine offsets, first entry names segment 1);
this record adds no new historical claim. A human provenance reviewer must confirm the pages above and
decisions L1 to L4.

Claude (Sonnet 5.5) wrote and tested the change from original project code and authored
byte fixtures, working in a Linux developer environment.
[Canonical receipt](../../docs/development/segment-loader-core-20261212.md).
