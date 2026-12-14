<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0262 - Segment Loader layout checks

2026-12-12; SPEC-0168 / IMPL-0200 / SRC-0650. A hosted test (`tests/startup-segment.c`, 69 checks,
`-Wall -Wextra -Werror -Wconversion -Wsign-conversion`, AddressSanitizer and
UndefinedBehaviorSanitizer) covers segment 0 parsing (a three-entry table, an empty table,
trailing bytes, every short length, a table that is not a whole number of entries, a wrong table
offset, a wrong above-A5 size, a length that would wrap, and an untouched output on every
refusal), world placement (a hand-computed example at the top of the application zone, an exact
fit, a one-word miss, an odd A5, a top below the parameters and a top below the globals), segment
headers (first and later segments, an empty one, an odd first offset, too many entries, the widest
fields, short input), and entry conversion in both directions (three hand-written entries
round-tripping, wrong segment numbers, wrong instruction words, offsets that are odd, inside the header
or past the end, segments of every length from the header alone to six bytes, an address that would wrap
(including a base within four bytes of the top, which the header-skipping rule makes a wrap), a loaded target before, at the end of or farther than a word
from the segment, and untouched outputs on refusal). Six deliberate defects in the core (the
table offset check removed, header offsets accepted, a floor off by two, a changed jump word, the
word-range check removed, a changed header alignment) are each caught. This is a developer-build
result with no target behavior; the pinned Windows qualification has not been run.
[Exact identities, commands and limits](../../docs/development/segment-loader-core-20261212.md).
