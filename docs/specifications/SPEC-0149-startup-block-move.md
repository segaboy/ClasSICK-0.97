<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0149 - BlockMove in the native startup environments

The published 1985 *Inside Macintosh*, pp. II-44 and II-48, describes
BlockMove as a byte copy, including overlaps. A0 holds the source, A1
the destination and D0 the byte count. The caller's pointers are preserved
and the documented word result for a valid call is noErr. SRC-0102 and
SPEC-0023 record the reviewed interface and the unresolved historical
difference with earlier editions. This scope qualifies the two project
startup environments, without asserting a January 1984 implementation detail.

The actual A02E register trap resolves current directory slot $2E.
GetTrapAddress returns its service identity and SetTrapAddress can replace
and restore it. A replacement receives the ordinary register trap call.
On the Mac the original is a callable address in the linked ROM. The 286
executes the service using its installed interpreter's guarded native
binding. Complete a successful call with D0.low = 0. Preserve D0.high,
A0/A1, the caller's X, and all other caller registers except the published
condition code changes. N/Z reflect testing D0.low and V/C are clear.
Per SPEC-0023, a zero count succeeds before examining the data pointers.
A negative signed count accesses no data and returns memWZErr (-111) as
the project's bounded error convention. Neither path writes MemErr.

For a positive count both full spans must be accessible before copying.
Both targets support odd addresses, odd lengths, exact physical end, and
copies between aliases in the released-overlay low four MiB. Normalize
to the actual 128 KiB physical RAM before choosing copy direction. When
the destination falls inside a higher portion of the same physical source
span, copy backward. Aliasing identical spans succeeds without changing
them. A single operation can cover multiple 286 banks but must fit within
one physical 128 KiB window. An overrun, MMIO, private runtime memory
($B00–$2BFF), or an overlap with the active service frame takes the guarded
failure path before data publication. Ordinary low memory and the screen
are part of guest RAM. The native Macintosh additionally admits a source
span wholly within its actual 64 KiB ROM at $400000. The installed 286 has
no mapped ROM bytes at that address. Both restrict destinations to RAM.

This profile admits only the original $A02E selector. Cache-control
variants and compatibility for other Macintosh memory configurations
remain outside this service. IMPL-0179 / TEST-0240.
