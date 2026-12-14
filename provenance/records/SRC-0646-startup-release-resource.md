<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0646 - ReleaseResource published interface

2026-12-12. Apple's published *Inside Macintosh: More Macintosh Toolbox*, Resource
Manager chapter, documents the routine. The overview of "Disposing of Resources"
(MoreToolbox-84) says ReleaseResource releases the memory associated with a resource and
sets the handle's master pointer to NIL, which makes the application's handle invalid. The
reference entry (MoreToolbox-85) gives `PROCEDURE ReleaseResource (theResource: Handle)`
and says that when the given handle is not a handle to a resource the routine does nothing
and ResError returns resNotFound. The usage section (MoreToolbox-19) shows the call after
GetResource when the caller has finished with the resource, and says DetachResource, by
contrast, does not release the memory (MoreToolbox-86 gives that routine's own contract; it is
not used here).
The pages were read through the host's web
search and fetch tools as text, not against a held copy of the book.

The trap word and slot come from the Toolbox trap-name lists and from the selected System
Disk's own startup sequence, observed in private scratch builds outside the repository:
the request that follows A04F is A9A3, and the one after the ReleaseResource call is
GetResource of an `INIT` resource. No manual sample, Apple/Microsoft code, ROM or media
instruction bytes, disassembly, emulator dependency code or game code informed the
implementation, and the repository carries no file data from the medium. Apple's text does
not say what a second release or a release of a handle from another Memory Manager call
does beyond the resNotFound rule; SPEC-0164 encodes those answers as owner decisions R1 to
R4. A human provenance reviewer must confirm the pages above.

Claude (Sonnet 5.5) wrote and tested the change from original project code and authored
callers, working in a Linux developer environment.
[Canonical receipt](../../docs/development/system-disk-release-resource-20261212.md).
