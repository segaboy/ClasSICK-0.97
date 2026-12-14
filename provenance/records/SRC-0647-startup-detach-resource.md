<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0647 - DetachResource published interface

2026-12-12. Apple's published *Inside Macintosh: More Macintosh Toolbox*, Resource
Manager chapter, documents the routine (MoreToolbox-86). It gives
`PROCEDURE DetachResource (theResource: Handle)` and says the routine sets the resource's
handle in the resource map in memory to NIL, so the Resource Manager no longer recognizes
the handle; it does not release the memory, and the handle's master pointer stays valid, so
the data remains accessible through it. It says the routine does nothing when the
parameter is not a resource handle or when the resource's `resChanged` attribute is set, and
that a later Resource Manager call to get the resource assigns a new handle. The page lists
the result codes noErr, resNotFound and resAttrErr and tells the caller to use ResError,
without saying which code goes with which case. The overview and usage pages used for
ReleaseResource (SRC-0646, MoreToolbox-84 and 19) contrast the two routines. The pages
were read through the host's web search and fetch tools as text, not against a held copy
of the book.

The trap word and slot come from the Toolbox trap-name lists and from the selected System
Disk's own startup sequence, observed in private scratch builds outside the repository:
the request that follows GetResource of the first `INIT` resource is A992, and after it
the disk asks for the next `INIT` ID. No manual sample, Apple/Microsoft code, ROM or media
instruction bytes, disassembly, emulator dependency code or game code informed the
implementation, and the repository carries no file data from the medium. The pairing of
result codes to cases is not in the page; SPEC-0165 encodes the answers as owner decisions
T1 to T4. A human provenance reviewer must confirm the page above.

Claude (Sonnet 5.5) wrote and tested the change from original project code and authored
callers, working in a Linux developer environment.
[Canonical receipt](../../docs/development/system-disk-detach-resource-20261212.md).
