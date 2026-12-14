<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# Segment Loader layout core (Linux developer build, no target behavior)

On December 12, the platform-independent layout rules the Segment Loader will need were added
as a shared core (SPEC-0168 / SRC-0650 / IMPL-0200 / TEST-0262). Nothing serves `_LoadSeg` (`A9F0`)
yet. *Update 2026-12-13:* the Mac ROM now links the core for `_Launch` (SPEC-0169, receipt
`system-disk-launch-20261213.md`), and decision L9 changed the routine-offset rule: offsets count from
after the four-byte header, not from the first byte, superseding L3 here and SPEC-0032 LK-3. The core now
has 69 checks. Finder and the System desktop have not booted.

## Verification

| Check actually executed | Result |
| --- | --- |
| `tests/startup-segment.c` with `-Wall -Wextra -Werror -Wconversion -Wsign-conversion`, ASan and UBSan (GCC 11.4, Linux) | 60 checks passed on 2026-12-12 (header-counted rule); 69 pass with L9 |
| Six deliberate defects in a scratch copy of the core | each fails the test |
| Core compiled for the 286 or the Mac ROM | not done: it is not linked into either build |

## Limits and next step

The next step is the part that reaches the Finder: open its resource fork as a second resource
file on the search chain, read segment 0 and segment 1, place the A5 world and the jump table, set
`CurrentA5` and the stack, run the loader's jump into the first entry, and serve `_LoadSeg` for
other segments. That needs the resource search chain, the application heap and the launch
parameter block to be implemented first, an owner decision on where execution starts (L4), and,
for the 286, the architecture decision in the Project note `ClasSICK-286-Scaling-Decision`.
Not run: the pinned Windows build and qualification, the indexed repository guard, and CMake
registration of the new hosted test.
