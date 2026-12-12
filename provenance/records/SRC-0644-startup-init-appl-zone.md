<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0644 - Published InitApplZone interface

2026-12-12. Reuse eligible published editions: Apple's *Inside Macintosh: Memory*,
chapter "Memory Manager", for these facts. `PROCEDURE InitApplZone` initializes the
application heap zone and makes it the current zone; the Memory Manager discards the
contents of any previous application zone and all blocks that existed in it, and sets
that zone's grow-zone function to NIL; the routine is dangerous when the calling code
itself lives in the application zone; and D0 returns the result code, noErr (0). A
separate page of the same chapter says the Operating System initializes the
application zone by calling SetApplBase, which in turn calls InitApplZone. The page
(Apple's legacy documentation archive, Memory-143, and, for the SetApplBase sentence,
a mirrored copy of the chapter on a developer-CD archive site) was read through the host's web search and fetch tools, as a
summary and snippets, not against a held copy of the volume. The 1985 edition that
matches the original 64K ROM was not consulted for this routine, and the page text
naming which low-memory globals the routine sets was cut off in what was read, so
the global-variable assignments in SPEC-0162 (TheZone, ApplZone and the others) come
from this project's own startup-profile conventions (SPEC-0146), not from the
manual. A human provenance reviewer must confirm the edition and pages (open item).
The volume postdates the original ROM and does not establish its behavior.

The trap word A02C and the routine's name come from this repository's own
`probes/mac128k/service-labels.def` catalog. The selected System Disk's own startup
sequence, observed in a private scratch build outside the repository, supplied only
the fact that the call follows its NewHandle request. No manual sample, Apple/Microsoft
code, ROM/media instruction bytes, disassembly, emulator dependency code or game code
informed the implementation. The repository carries no file data from the medium.

Claude (Sonnet 5.5) wrote and tested the change from original project code and
authored callers, working in a Linux developer environment.
[Canonical receipt](../../docs/development/system-disk-init-appl-zone-20261212.md).
