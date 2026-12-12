<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0641 - Published SysError interface and the startup greeting code

2026-12-12. Reuse eligible published editions: Apple's *Inside Macintosh:
Operating System Utilities*, chapter "System Error Handler", for four facts.
SysError is declared `PROCEDURE SysError(errorCode: Integer)`; the Operating
System ordinarily invokes it; at startup the system error alert table resource,
type 'DSAT' ID 0, is loaded and describes the "Welcome to Macintosh" alert box;
and the published list of system errors names code 40 `dsGreeting`, the welcome
greeting. The pages were read through the host's web search and fetch results
(Apple's legacy documentation archive, pages OSUtilities-28, -32 and -36, and the
error-list transcriptions that agree with code 40), not against a held copy of the
volume. A human provenance reviewer must confirm the exact edition and pages (open
item). That volume postdates the original 64K ROM and does not establish the
original ROM's behavior, including the register in which the original ROM took
the code (decision S2, unverified) and what the greeting draws.

The selected System Disk's own startup sequence, observed in a private scratch
build outside the repository, supplied only the trap word and D0 value of the call
that follows InitFonts (A9C9 with D0 = 40). No manual sample, Apple/Microsoft
code, ROM/media bytes, disassembly, emulator dependency code or game code informed
the implementation, and no alert-table bytes were read or recorded. The repository
carries no alert table and no drawing code for this service.

Claude (Sonnet 5.5) wrote and tested the change from original project code and
authored callers, working in a Linux developer environment.
[Canonical receipt](../../docs/development/system-disk-sys-error-20261212.md).
