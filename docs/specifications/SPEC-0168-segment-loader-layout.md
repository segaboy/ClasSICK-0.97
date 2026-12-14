<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0168 - Segment Loader layout rules (shared core)

2026-12-12; updated 2026-12-13 (routine-offset rule L9); SRC-0650 / IMPL-0200 / TEST-0262. This is the
platform-independent part of the Segment Loader that `_Launch` (`A9F2`) and `_LoadSeg` (`A9F0`) need.
It is pure functions over bytes (`personality/system1/startup-segment.c/.h`). The Mac ROM links it for
`_Launch` (SPEC-0169); the 286 runtime does not, and no target serves `_LoadSeg` yet.

| Structure | Rule |
| --- | --- |
| Segment 0 (`'CODE'` ID 0) | four big-endian long words in the published order: size above A5, size of the globals (application plus QuickDraw), length of the jump table, offset of the jump table from A5; then the jump table, whole eight-byte entries |
| Published constraints | the offset of the jump table from A5 is 32 for every application, and the bytes above A5 are 32 plus the table length; anything else is refused. Extra bytes after the table are ignored |
| A5 world | A5 = top of the space less the above-A5 size; the globals occupy the bytes below A5; A5 must be even and the world must lie above a caller-given floor |
| Segment header | four bytes: the offset of the segment's first entry from the start of the jump table (a whole number of entries) and the entry count; the entries must lie inside the table |
| Unloaded entry (eight bytes) | routine offset word, `MOVE.W #n,-(SP)` (`3F3C` and the segment number `n`), `_LoadSeg` (`A9F0`) |
| Loaded entry (eight bytes) | the segment number word, then `JMP` absolute long (`4EF9` and the routine's address) |
| Conversion | loading turns an entry of segment `n` into its loaded form with address = segment base + routine offset; unloading is the exact inverse; an entry not in the expected state for that segment number is refused and nothing is written |
| Routine offsets | count from the first byte after the four-byte header (L9, SPEC-0169); they must be even and leave room for one instruction word inside the segment, so a segment must be at least six bytes long (and, for unloading, an offset must fit a word) |

These rules follow the engineering profile the repository already recorded for its host-only loader
(SPEC-0032 and SPEC-0034, with SRC-0130's LK decisions): four big-endian unsigned long words in segment 0,
jump table offset 32 canonical, the first jump table entry names segment 1 (LK-20), registers zero and SR
`$2700` at entry. The routine-offset base differs: LK-3 counted the segment header, and the core followed
it until 2026-12-13, when L9 (SPEC-0169) replaced it. This core is otherwise the same profile restated for
the startup targets, not a new reading.

Decisions encoded here and open for the owner, each flagged for human provenance review:
L1, the published text names the four fields of segment 0 and their order but gives no byte
widths in text (the sizes are in a figure); four long words (16 bytes) is the encoded width.
L2, the published text says a loaded entry holds a `JMP` in its last six bytes and an unloaded
entry holds a `MOVE.W` and the `_LoadSeg` trap after the offset word; the instruction words
`3F3C`, `4EF9` and the trap number `A9F0` come from the 68000 instruction set and the Operating
System trap list, not from the segment chapter. L3 (superseded by L9, SPEC-0169), that a routine offset counts from the first
byte of the segment including its header, was an assumption: the text says "from the beginning of
the segment" and the header is part of the resource; a black-box run on the selected disk contradicted it. L4, where execution starts after launch is
not in the published text; SPEC-0032 (LK-20) already requires the first jump table entry to name
segment 1, and the Launch slice will start there.

The [receipt](../development/segment-loader-core-20261212.md) lists what was run. No physical or
System/Finder compatibility claim follows.
