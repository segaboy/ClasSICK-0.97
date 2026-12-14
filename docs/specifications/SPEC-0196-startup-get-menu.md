<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0196 - GetMenu with an original monochrome size procedure

2026-12-14. SRC-0661 / SRC-0658 / IMPL-0211 / TEST-0273.
Mac only after InitMenus. The Pascal $A9BF frame has a return PC at 0,
signed resource ID at 4 and four-byte MenuHandle result at 6. Pop the
two-byte argument on return. Search the application map before the System
map, as in SPEC-0177. For a missing resource return NIL with the resource
error. Never load a disk definition procedure. Refuse nonstandard definitions,
invalid frames, malformed records, unavailable font metrics and out-of-range
dimensions through the startup stop. A refusal preserves the result and
prior ResErr. A loaded resource can stay resident.

For a standard MENU use the resident resource handle itself. Require at
least 16 bytes, a nonzero menu ID, the standard definition selector and
reserved word both zero, a counted title at byte 14, and a terminated
sequence of counted nonempty item names with four metadata bytes each.
A single zero padding byte is allowed after the terminator. The enabled
bits at 10, title and item data remain intact. Return a menu record without
inserting it or drawing it. Set width and height at 2 and 4 and install a
handle at 6 pointing to an independent ROM routine. The procedure supports
only size message 2 on the current, validated resource. Its Pascal frame
has a return PC, two-byte message and four four-byte arguments, with the
last argument lowest. Reject other messages and unrecognized handles.

Sizing is a bounded project policy. Use plain system bitmap advances, a
20-pixel mark area, 12 more pixels of padding, 24 extra for shortcuts
and 36 for icons. Height per row is the larger of 16 and the system line
height, or at least 34 for icons. Empty lists have zero height. No actual
icon lookup or style adjustment is claimed. Dimensions must fit positive
signed words, allowing zero for an empty menu. No color tables, editing,
menu selection, custom definition dispatch, painting, or general release.
Tests cover the packed format, bounds, missing and competing maps, NIL
result, stack and handle identity, size callback and refusals. The selected
trial reads only the next decoded request and project checkpoints.
