<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0191 - NewRgn (`A8D8`), RectRgn (`A8DF`) and SetRectRgn (`A8DE`) for the Mac startup profile

2026-12-14; SRC-0657 / IMPL-0207 / TEST-0269. `FUNCTION NewRgn: RgnHandle`, `PROCEDURE RectRgn(rgn: RgnHandle; r: Rect)` and `PROCEDURE
SetRectRgn(rgn: RgnHandle; left, top, right, bottom: INTEGER)`. Slots `$0D8`, `$0DF` and `$0DE`. Frames: NewRgn the return address and the four-byte
result; RectRgn the return address, the rectangle's address (4) and the handle (4); SetRectRgn the return address, bottom, right, top and left
(2 each) and the handle (4).

Published (SRC-0657): NewRgn allocates a region in the current zone and returns a handle to the empty region; RectRgn and SetRectRgn destroy a
region's contents and make it the rectangle, or the empty region for an empty rectangle (right at or before left, or bottom at or before top);
only `rgnSize` and `rgnBBox` are published, a rectangular region is ten bytes with the bounding rectangle, and the empty region's rectangle is zero.

The profile has only regions of ten bytes. NewRgn takes a cleared 14-byte block (master pointer, then the region) from the current zone as
NewHandle does and stores size ten; RectRgn and SetRectRgn rewrite the rectangle. A handle that is odd, outside RAM, whose master pointer is
NIL or odd, or whose block does not start with a size word of ten, a rectangle that is odd or outside RAM, or a zone without room, stops the profile
with no guest byte changed. Region operations that can make a larger region (union, intersection, difference, frames from shapes) and DisposeRgn
are not served; they belong with the region representation the owner will have to see before text and shapes can be drawn.
