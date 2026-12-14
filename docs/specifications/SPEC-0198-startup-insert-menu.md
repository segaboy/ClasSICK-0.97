<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0198 - Insert a pull-down menu in the current list

2026-12-14. SRC-0663 / IMPL-0213 / TEST-0275.
Mac startup only. Exact $A935, slot $135. At the original SP the four-byte
return address precedes a signed beforeID at 4 and a handle at 6. Remove
six argument bytes on success. No value is returned. Require InitMenus
and a standard menu created by GetMenu. Accept the last returned handle,
including after DetachResource, and already present handles. Reject NIL,
invalid list state, unsupported handles, invalid frames, unavailable
metrics and submenu insertion (beforeID -1). Preserve ResErr and the screen.

Search by menu ID. A duplicate or full list has no effect. Insert before
a matching ID, otherwise append, including beforeID zero. Keep the original
list handle. At the first insertion allocate a new 108-byte application
payload for up to 16 six-byte entries and the original 12 bytes of header
and trailer. The old empty payload remains allocated. Fail without changing
the list if the allocation cannot be made. Each entry is the long handle
and the word left edge. The first word of the header gives the byte extent
of entries and the next gives the right edge. Definition and trailer remain
zero. The first left edge is 8. Advance by the title's plain system bitmap
width and 12 pixels of separation. These are project choices.

Insertion alone never paints titles or admits any menu input. Tests must
exercise ordered insertion, fallback append, duplicate suppression, list
handle stability, refusal and stack balance. Require a selected return
and a nonempty list observed through our own state. No 286 change.
