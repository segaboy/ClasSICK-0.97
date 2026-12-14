<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0649 - GetFileInfo published interface

2026-12-12. Apple's published *Inside Macintosh: Files* documents the call. The File Manager
reference for `PBGetFInfo` (Files-116) gives the basic file parameter block in field order
(`ioCompletion`, `ioResult`, `ioNamePtr`, `ioVRefNum`, `ioFRefNum`, `ioFVersNum`, a filler
byte, `ioFDirIndex`, `ioFlAttrib`, `ioFlVersNum`, `ioFlFndrInfo`, `ioFlNum`, `ioFlStBlk`,
`ioFlLgLen`, `ioFlPyLen`, `ioFlRStBlk`, `ioFlRLgLen`, `ioFlRPyLen`, `ioFlCrDat`,
`ioFlMdDat`), the attribute bits of `ioFlAttrib` (0 locked, 2 resource fork open, 3 data fork
open, 4 directory, 7 file open) and states that `ioFlVersNum` is unused. The `PBHGetFInfo`
page (Files-240) gives the lookup rules: a positive `ioFDirIndex` selects by index, zero or a
negative value selects by name through `ioNamePtr` and `ioVRefNum`, and for a file that is
open the first access path's reference number comes back in `ioFRefNum` and its name in
`ioNamePtr` unless the pointer is NIL. The result-code page (Files-217) lists noErr, nsvErr
(-35), ioErr (-36), bdNamErr (-37), fnfErr (-43) and paramErr (-50) for the call. The
bad-volume code -60 (badMDBErr) is not taken from these pages: it is the code the startup
Open path already returns for a directory the volume layer rejects, and this call reuses it.
The HFS file-record page (Files-105)
gives the flag byte's bit 0 as the lock bit and bit 7 as the in-use bit; that the Macintosh
File System's directory flag byte assigns the same bits is an assumption, flagged for the
human provenance review. The pages were read through the host's web search and fetch tools as
text, not against a held copy of the book.

The trap word and slot come from the File Manager trap-name lists and from the selected
System Disk's own startup sequence, observed in private scratch builds outside the
repository: the request after the second BlockMove is `A00C`, with the parameter block at
`$000077AC` on the caller's stack, an `ioNamePtr` that points at the Pascal string
"Finder", and every other input field zero. Only trap words, documented argument fields
(register values, parameter-block fields and the name string passed as an argument) and our
own service state were read; no instruction bytes of the disk's code, data from its
resources or its file information were inspected to implement the call. No manual sample,
Apple/Microsoft code, ROM or media instruction bytes, disassembly, emulator dependency code
or game code informed the implementation, and the repository carries no file data from the
medium. The pages do not describe the open-fork rewrite for the startup profile; SPEC-0167
encodes that case and three others as owner decisions G1 to G4. A human provenance reviewer
must confirm the pages above.

Claude (Sonnet 5.5) wrote and tested the change from original project code and authored
callers, working in a Linux developer environment.
[Canonical receipt](../../docs/development/system-disk-get-file-info-20261212.md).
