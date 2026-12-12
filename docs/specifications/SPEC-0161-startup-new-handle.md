<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0161 - NewHandle in the startup profile

2026-12-12; SRC-0643 / IMPL-0192 / TEST-0254. This extends the disk-startup
developer profile only. It adds the allocation of a new handle from the startup
heap that NewPtr and GetResource already share. Disposal, resizing, locking,
purging, movement, compaction, empty handles, other zones and heap growth remain
unsupported.

| Word | Allocation |
| --- | --- |
| A122 | Current zone |
| A322 | Current zone, clear |
| A522 | System zone |
| A722 | System zone, clear |

The register trap receives the logical size in D0 (a signed long). It returns the
handle in A0, or NIL when the request cannot be met, and the result in the low word
of D0: noErr (0) or memFullErr (-108). The high word of D0 and D1, A1 and the
stack are preserved, the condition codes follow SPEC-0023's word test of D0, and
the memory-error word at $0220 receives the result as for NewPtr.

A handle is the address of a four-byte master pointer; the master pointer holds the
address of the payload, which starts four bytes later. The payload reserves at least
two bytes, so a zero size still reserves two, and the master pointer and payload
together are rounded up to an even length. The block is taken from the same
cursors, zones, limits and exhaustion rule as NewPtr: SYS (bit 10) selects the
system zone, an application allocation stops at ApplLimit, and a size that is
negative as a signed long, or that cannot fit in the room left once the four bytes
are added, returns memFullErr with a NIL handle and no change to either cursor.
CLEAR (bit 9) zeroes exactly the requested payload bytes; it never touches the
master pointer or the two bytes reserved for a zero size, and a plain allocation
initializes only the master pointer. No relocation occurs: a block never moves and
nothing frees it.

A RAM patch on trap slot $22 takes priority, and a patch on another slot does not
affect NewHandle. A request outside these four words, or a heap configuration the
profile cannot read, stops through the existing target terminal with guest state
unchanged. NewPtr's own acceptance is unchanged: only the A11E-family words reach
its allocator, and the NewHandle words are never accepted by it.

Decisions encoded here and open for the owner: H1, the master pointer holds the
bare payload address with no lock, purge or resource flag bits in its high byte
(the same representation GetResource's handles have), so a later service that sets
those flags will have to decide the 24-bit mask rule; H2, handles never move, which
is observable only through addresses; H3, a zero size reserves two payload bytes as
NewPtr does; H4, master pointers are carved from the same cursor as payloads
rather than from a separate master-pointer block, a geometry that is private to this
implementation and not a claim about the original Memory Manager's layout.

The Mac directory publishes a native ROM entry at trap slot $22 (with three more
entries for the flagged words, mirroring NewPtr's four). The installed 286
publishes native token $400034, routed to the same native callback that serves
NewPtr and SetApplBase, and its banked dispatcher admits the NewHandle words only in
the profile that publishes that token. The
[receipt](../development/system-disk-new-handle-20261212.md) separates authored
callers from the selected-disk observation. No physical or complete System/Finder
compatibility claim follows.
