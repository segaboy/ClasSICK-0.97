<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0157 - Disk-backed GetResource in the startup profile

2026-12-11; SRC-0639 / IMPL-0188 / TEST-0250. This extends the disk-startup
developer profile only. InitResources (SPEC-0154) must already have published
the single startup map; loading, releasing, patching and writing resources
beyond this lookup remain unsupported.

For the exact word A9A0 with the Pascal frame `GetResource(theType: ResType;
theID: INTEGER): Handle` (result long, type long, ID word), look the pair up in
the map InitResources published, reading every type, ID, attribute and payload
byte from the mounted medium. The ID is signed. The first call for a present
resource reads its payload, reserves one block for a master pointer plus the
payload (two-byte minimum, even), publishes the handle in the reference record's
handle field and returns it. A repeat call returns the same handle without reading
or allocating. The sysHeap attribute selects the system zone; otherwise the
current zone. ResErr is zero after a success.

An absent type or ID returns NIL with ResErr = resNotFound (-192) and changes
nothing else. When the heap cannot hold the block, return NIL with ResErr =
memFullErr (-108), leave the heap and map untouched, and do not write MemErr.
Reads are verified before any guest byte is written, and the handle, heap
cursor, ResErr and result slot are published only after the copy.

A map or reference that InitResources could not have admitted, a payload read
failure, a preload or indirect attribute, a corrupt resident handle, a call
before InitResources, and a frame overlapping the map or block stop the profile
through the existing target terminal with nothing published. This is a profile
boundary, not a historical error code.

D5 revision: lookup validates only the lists it walks and the one payload it
returns, relying on InitResources' whole-map validation, rather than validating
the whole fork again on first use. The 286 has no 32-bit multiply helper and the
68000 ROM has no runtime library, so the shared core uses shifts and no division.

The Mac directory publishes a native ROM entry at slot $1a0. The installed 286
publishes native token $40002a with an authored A9A0/RTS thunk, extending the
banked-service patch-return path to pop Pascal arguments. Both respect RAM patch
precedence and allow calling the saved entry. The
[receipt](../development/system-disk-get-resource-20261211.md) separates authored
callers and the selected-disk observation. No physical or complete System/Finder
compatibility claim follows.
