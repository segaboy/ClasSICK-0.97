<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0643 - Published NewHandle interface

2026-12-12. Reuse eligible published editions: Apple's *Inside Macintosh: Memory*,
chapter "Memory Manager", for these facts. `FUNCTION NewHandle(logicalSize: Size):
Handle` allocates a new relocatable block of the stated size in the current heap
zone and returns a handle to it; on exit register A0 holds the address of the new
block's master pointer, or NIL, and D0 holds the result code; the system heap zone
is selected by bit 10 of the routine trap word (`SYS`) and zero-filling by bit 9
(`CLEAR`), which combine as `SYS,CLEAR`; and the result codes are noErr (0) and
memFullErr (-108). The pages were read through the host's web search results
(Apple's legacy documentation archive, pages Memory-67, Memory-21 and Memory-71),
as snippets and not against a held copy of the volume, and the 1985 edition that
matches the original 64K ROM was not consulted for NewHandle. A human provenance
reviewer must confirm the exact edition and pages (open item). The volume postdates
the original ROM and does not establish its behavior, including how the original
master-pointer block, its flag bits and the zone geometry were laid out
(decisions H1 and H4).

The selected System Disk's own startup sequence, observed in a private scratch
build outside the repository, supplied only the trap word and size of the call that
follows its Close of the System file: A722 (SYS and CLEAR) with a size of 12 bytes.
No manual sample, Apple/Microsoft code, ROM/media instruction bytes, disassembly,
emulator dependency code or game code informed the implementation. The repository
carries no file data from the medium.

Claude (Sonnet 5.5) wrote and tested the change from original project code and
authored callers, working in a Linux developer environment.
[Canonical receipt](../../docs/development/system-disk-new-handle-20261212.md).
