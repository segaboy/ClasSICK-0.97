<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0642 - Published File Manager Open and Close interface

2026-12-12. Reuse eligible published editions: Apple's *Inside Macintosh: Files*,
chapter "File Manager", for these facts. A low-level Open creates an access path
to a file's data fork and returns a reference number in `ioRefNum`; `ioPermssn`
selects the access mode, with `fsCurPerm` 0 and `fsRdPerm` 1 (read permission);
`ioMisc` in the open parameter block can carry a pointer to an access path buffer
(what a nil pointer selects was not confirmed); and `rfNumErr` (-51) is the result for a bad
reference number. The pages were read through the host's web search results
(Apple's legacy documentation archive, pages Files-74 for the permission
constants, Files-117 for the parameter block fields and Files-141 for the result
code), as snippets and not against a held copy of the volume. The exact page that
describes `PBClose` was not retrieved separately, so that the Close routine takes
the reference in `ioRefNum` and returns `noErr` or `rfNumErr` rests on the same
chapter but is unverified here. A human provenance reviewer must confirm the exact
edition and pages (open item). That volume postdates the original 64K ROM and does
not establish the original ROM's behavior, including the reference value it issues
(decision F1, unverified) or the original buffer semantics (F2).

The selected System Disk's own startup sequence, observed in a private scratch
build outside the repository, supplied only the trap words and documented
argument fields of the call (an Open of the data fork of the file named "System"
on volume reference 0, permission 1, with a non-nil `ioMisc` pointer into RAM,
followed by a Close of the same parameter block). No manual sample, Apple/Microsoft
code, ROM/media instruction bytes, disassembly, emulator dependency code or game
code informed the implementation. The repository carries no file data from the
medium; the fork's allocation chain is read from the mounted volume at run time.

Claude (Sonnet 5.5) wrote and tested the change from original project code and
authored callers, working in a Linux developer environment.
[Canonical receipt](../../docs/development/system-disk-data-fork-20261212.md).
