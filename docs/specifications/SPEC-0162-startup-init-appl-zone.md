<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0162 - InitApplZone in the startup profile

2026-12-12; SRC-0644 / IMPL-0193 / TEST-0255. This extends the disk-startup developer
profile only, on top of NewHandle (SPEC-0161). It adds a reset of the application
heap zone: the one operation by which the fixed startup profile discards blocks
before machine restart. Resizing, compaction, other zones, heap growth, grow-zone
functions and disposal remain unsupported.

| Word | Operation |
| --- | --- |
| A02C | InitApplZone (OS trap slot $2C; bit 8 clear, so the trap dispatcher restores A0) |

The trap takes no parameter. It returns the result in the low word of D0, always
noErr (0); the high word of D0, every other data register and A1 are preserved, A0 is
preserved, and the condition codes follow SPEC-0023's word test of D0 (Z set, N, V and
C clear, X preserved). The memory-error word at $0220 receives 0.

The operation makes the application zone the current zone (TheZone, $0118, becomes
$00010000) and returns the application cursor to the first application allocation
($010080 under SPEC-0146). Every block that was allocated in the application zone,
by NewPtr, NewHandle or GetResource, is discarded: its addresses are available to
the next allocation and no longer count as resident for GetResource's handle
check. The bytes themselves are not cleared. The system zone and its cursor are
untouched, as are ApplZone ($02AA), SysZone ($02A6), HeapEnd ($0114) and ApplLimit
($0130); an ApplLimit set below the first allocation keeps bounding the zone, so the
first request after a reset can still fail with memFullErr. Repeating the call
changes nothing more.

A RAM patch on trap slot $2C takes priority and runs in place of the service, with
the dispatcher restoring A0 as for any OS trap whose bit 8 is clear; a patch on
another slot, NewHandle's included, does not affect InitApplZone. A call from a
profile other than this one, or any word of the family other than A02C, stops through
the existing target terminal with guest state unchanged.

The Mac directory publishes a native ROM entry at trap slot $2C. The installed 286
publishes native token $400036, routed to the callback that already serves NewPtr,
SetApplBase and NewHandle, and its banked dispatcher admits the word only in the
profile that publishes that token (a superset of the NewHandle profile).

Decisions encoded here and open for the owner: I1, the reset reuses the application
zone's addresses, so a handle GetResource placed in that zone becomes stale
(the zone is current at startup, so the selected disk's early resource handles may
land there unless the resource's own system-heap attribute sends them to the system
zone); I2, the zone's grow-zone function (which the published contract says is set
to NIL) is not modelled because no grow-zone service exists; I3, memory is not
cleared; I4, A0 is preserved by the service itself and by the dispatcher's own rule,
so the two agree; I5, SetApplBase keeps its SPEC-0156 behaviour (it does not reset the
zone) and the two services are independent. The
[receipt](../development/system-disk-init-appl-zone-20261212.md) separates authored
callers from the selected-disk observation. No physical or complete System/Finder
compatibility claim follows.
