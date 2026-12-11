<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0639 - Published GetResource interface and result codes

2026-12-11. Reuse eligible published editions: Apple's 1985 *Inside Macintosh*,
Volume I, Resource Manager chapter, for the GetResource function signature
(type, ID, Handle result), the NIL result for an absent resource, ResError, the
resNotFound and memFullErr codes, and the sysHeap attribute. SRC-0636 already
cites pp. I-95-96 and I-114 for the Pascal result convention and pp. I-118,
I-129-134 for the map layout and globals. This record adds no new page numbers:
the GetResource page and the numeric error values were not re-read against the
volume in this session, so a human provenance reviewer must confirm them
(open item). The 1985 edition postdates the original 64K ROM; it does not
establish the original ROM's exact behavior, including whether a missing type
and a missing ID both report resNotFound (decision D1, unverified).

No manual sample, Apple/Microsoft code, ROM/media bytes, disassembly, emulator
dependency code or game code informed the implementation. The lookup is an
original bounded walk of the map layout SRC-0636 describes. The selected System
Disk supplied only the documented arguments (type and ID) of its own request at
our native service boundary, and the name of the next service.

Claude (Sonnet 5.5) wrote and tested the change from original project code and
authored callers, working in a Linux developer environment.
[Canonical receipt](../../docs/development/system-disk-get-resource-20261211.md).
