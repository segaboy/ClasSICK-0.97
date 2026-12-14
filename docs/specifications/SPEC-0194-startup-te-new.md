<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0194 - Create an empty TextEdit record on Mac startup

December 14, 2026. SRC-0659, SRC-0658, IMPL-0209 and TEST-0271.
The Mac startup profile admits exactly $A9D2 (TENew). The installed
286 retains its existing refusal. The Pascal frame begins with the return
PC, then view and destination Rect pointers at offsets 4 and 8, and the
four-byte TEHandle result at 12. Pop eight argument bytes on success.
The rectangles are read-only and may be the same object.

Use the current GrafPort and the exact-size, plain bitmap font lookup of
SPEC-0193, including application-first search and size zero resolution.
Require initialized TextEdit scrap, a valid caller, frame, port and two
even, readable eight-byte RAM rectangles. Protect the frame and the
inputs from allocation. Reject invalid spans, missing or malformed fonts,
unsupported styling or spacing, invalid fixed metrics and exhausted zones.
On refusal stop without replacing the result, ResErr or port. A newly loaded
font may remain cached. Never publish only one of the two new handles.

Create two handles in the current zone using the existing startup allocator.
The first holds an empty monostyled edit record. The second is a distinct
zero-length text block, using the allocator's minimum physical extent.
The following offsets are bytes from the edit payload, in guest byte order.

| Offset | Initial value |
| --- | --- |
| 0, 8 | Copies of destination and view Rect respectively |
| 24, 26 | Positive signed line height (ascent + descent + leading) and positive ascent |
| 62 | Handle of the empty text |
| 74, 76, 78, 80 | Port font, face byte, mode and requested size |
| 82 | Port address |
| 94, 96 | Zero lines and one zero line-start entry |

The 98-byte extent, zeroed inactive selection, zero alignment, empty line
index and other zero defaults are profile choices. No private dispatch
record or hook is implemented. The profile does not admit editing, rendering,
disposal, styled records or subsequent line-index growth. The guest fixtures
must discriminate reversed rectangles, shared input, handle indirection,
metrics, font settings, stack cleanup, invalid input and refused lookup.
A selected trial must reach the return and the next decoded trap to count
as progress. This does not establish a boot.
