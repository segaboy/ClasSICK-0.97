<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0648 - CompactMem published interface

2026-12-12. Apple's published *Inside Macintosh: Memory*, Memory Manager reference
(Memory-118), documents the routine. It gives `FUNCTION CompactMem (cbNeeded: Size): Size`
and the register interface: the number of bytes to make room for goes in D0 and the size of
the largest allocatable block comes back in D0. It says the routine compacts the current heap
zone by moving unlocked relocatable blocks together, stops at nonrelocatable and locked
blocks, does not purge and does not allocate, that setting bit 10 of the trap word
(`_CompactMem ,SYS`) compacts the system zone instead, that a maximum-size argument asks for
the whole zone to be compacted, that noErr is the only result code, and that it must not be
called at interrupt time. The neighbouring MaxMem, MaxBlock and CompactMemSys pages exist
and were not used. The page was read through the host's web search and fetch tools as text,
not against a held copy of the book.

The trap word and slot come from the Memory Manager trap-name lists and from the selected
System Disk's own startup sequence, observed in private scratch builds outside the
repository: the request after the last `INIT` ID is `A44C` with `D0` = `$00020000`, and the
request after our answer is BlockMove (`A02E`, already served), then GetFileInfo (`A00C`).
No manual sample, Apple/Microsoft code, ROM or media instruction bytes, disassembly,
emulator dependency code or game code informed the implementation, and the repository
carries no file data from the medium. The page does not describe a heap that never frees;
SPEC-0166 encodes the answers for that case as owner decisions C1 to C4. A human provenance
reviewer must confirm the page above.

Claude (Sonnet 5.5) wrote and tested the change from original project code and authored
callers, working in a Linux developer environment.
[Canonical receipt](../../docs/development/system-disk-compact-mem-20261212.md).
