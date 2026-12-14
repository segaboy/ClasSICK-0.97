<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0175 - MoreMasters (`A036`) for the Mac startup profile

2026-12-13; SRC-0655 / IMPL-0205 / TEST-0267. `PROCEDURE MoreMasters` allocates another block of master pointers in
the current heap zone, as many as the zone record's `moreMast` field says (SPEC-0176), and leaves the Memory Manager
result in `MemErr`. The trap word is `A036`, slot `$036`. Apple's assembly interface also returns the result code in
`D0`. There is no argument.

| Situation | Effect |
| --- | --- |
| `TheZone` is the system zone or the application zone and the zone has room for `moreMast` four-byte pointers | a block of `moreMast * 4` bytes with no header is taken from that zone (only the allocator cursor moves), `MemErr` and `D0` are 0 (`noErr`) |
| The zone has too little room | `MemErr` and `D0` are -108 (`memFullErr`); the cursor and every other byte are unchanged |
| `TheZone` names neither startup zone, or the allocator's configuration is unusable | refused through the existing stop (a contract fault); nothing is read from the zone |

Registers other than `D0` and the stack are as before the call. The count is read from the zone record at the time of
each call, so a program that sets `moreMast` changes the next call (the authored test uses 272).

Why only the cursor moves: the startup heap keeps each handle's master pointer inside the handle's own block
(SPEC-0161), so the new block is never read; a handle allocation does not draw on it. This is the decision below.

Decision, open and needing the owner:

* **M1** - the master-pointer block is accounted for (it consumes the zone's space exactly as the published call
  does) but is not made available to the allocator as master pointers. A guest that reads the block, or that counts
  master pointers through the zone record's other fields, sees zeros: those fields are not maintained (SPEC-0176 Z1).

The 286 does not serve `MoreMasters`. The [receipt](../development/system-disk-init-windows-20261213.md) lists the checks.
