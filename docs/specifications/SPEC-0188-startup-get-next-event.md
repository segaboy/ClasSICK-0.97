<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0188 - GetNextEvent (`A970`) and EventAvail (`A971`) for the Mac startup profile

2026-12-14; SRC-0657 / IMPL-0207 / TEST-0269. `FUNCTION GetNextEvent(eventMask: INTEGER; VAR theEvent: EventRecord): BOOLEAN` and
`FUNCTION EventAvail(eventMask: INTEGER; VAR theEvent: EventRecord): BOOLEAN`. Slots `$170` and `$171`. Frame at the original SP: the
return address (4), the address of the record (4), the mask (2) and the two-byte result slot whose first byte is the Boolean.

Published (SRC-0657): the event record is `what` (word), `message` (long), `when` (long, ticks), `where` (a point, vertical word first,
global coordinates) and `modifiers` (word; bit 7, `btnState`, is set while the mouse button is up); a call that finds no event of the
requested kinds returns FALSE with a null event (`what` 0) in the record, and the null event carries the current time, the mouse
location and the modifier state; EventAvail leaves an available event in the queue where GetNextEvent removes it.

This profile has no event source: no clock interrupt advances `Ticks` (`$16A`), nothing moves `Mouse` (`$830`), there is no keyboard,
and no window is ever invalid or activated. The queue is empty by construction, so both calls return FALSE and write 16 bytes: `what`
0, `message` 0, `when` the long at `$16A`, `where` the long at `$830`, `modifiers` `$0080` (button up, no key down). The result slot's
Boolean is 0. The mask therefore selects nothing. A record that is odd, outside RAM, below `$828`, overlapping the frame or overlapping
`Mouse` stops the profile with no guest byte changed. Every register and the caller's flags are kept. When any event source is added
this service, `_FlushEvents` (SPEC-0170) and the time globals must be revisited together.
