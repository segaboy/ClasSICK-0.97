<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0167 - GetFileInfo by name ($A00C) in the startup profile

2026-12-12; SRC-0649 / IMPL-0199 / TEST-0261. This extends the disk-startup developer
profile only, on top of CompactMem (SPEC-0166), DetachResource (SPEC-0165), ReleaseResource
(SPEC-0164), the A04F scope boundary (SPEC-0163), InitApplZone (SPEC-0162), NewHandle
(SPEC-0161), the data fork (SPEC-0160) and the startup open path (SPEC-0146).

`FUNCTION PBGetFInfo(paramBlock: ParmBlkPtr; async: BOOLEAN): OSErr` is a File Manager OS trap,
slot `$0C`, called with the block's address in A0. For a file named by the parameter block it
returns, in the block's output fields, the file's lock state, Finder information, file number,
fork block numbers and lengths and dates. Only the by-name form on the one mounted startup
volume is served. The input fields are `ioNamePtr` (offset 18, a Pascal string), `ioVRefNum`
(22), `ioFVersNum` (26) and `ioFDirIndex` (28); the output fields are `ioResult` (16) and the
fifty bytes from `ioFlAttrib` (30) through `ioFlMdDat` (79).

| Situation | Effect |
| --- | --- |
| A name that matches a file on the mounted volume (case-insensitive ASCII), volume reference 0, 1 or -1, version 0, directory index 0 or negative | `ioResult` = 0; D0 = 0; Z set; bytes 30 to 79 are the directory entry's first fifty bytes with byte 30 (`ioFlAttrib`) reduced to the lock bit (`flags AND 1`) and byte 31 (`ioFlVersNum`) 0: Finder information (16 bytes), file number, data start block, data logical and physical length, resource start block, resource logical and physical length, creation and modification dates |
| A name that is not on the volume | `ioResult` = -43 (fnfErr); D0 = -43; the output bytes are not written |
| An empty name, or a name with a byte below `$20` or `$7F` | -37 (bdNamErr), nothing written |
| A volume reference other than 0, 1 and -1 | -35 (nsvErr), nothing written; the name check comes first |
| A directory the volume layer rejects, or a failed read | -60 (badMDBErr) for a format or chain error, -36 (ioErr) for a failed read; nothing written |
| A positive `ioFDirIndex` (by-index lookup) | refused through the existing stop with guest state unchanged |
| A path name (a `:`), a name starting with `.`, a byte at or above `$80` or a nonzero `ioFVersNum` | refused through the existing stop with guest state unchanged |
| A file that has an open fork (the resource fork slot or the data fork slot holds its file number) | refused through the existing stop with guest state unchanged |
| Another file's open fork, or a closed fork | does not matter: the call answers |
| Every register but D0 | kept, A0 included; condition codes are a word test of D0's low word |
| Parameter block fields other than 16 and 30 to 79 | unchanged (`ioFRefNum`, the name, `ioVRefNum`, `ioFVersNum` and `ioFDirIndex` included) |
| A RAM patch on slot `$0C` | the patch runs in place of the service and owns the registers; Open, OpenRF, GetEOF, Close and every other slot keep their own entries |
| `A20C`, `A40C`, `A60C`, `A80C`, `A10C` and every other flag combination or neighbouring slot | refused through the existing stop with guest state unchanged |
| Earlier profiles | refuse the word exactly as before |

The Mac directory publishes a native ROM entry at slot `$0C`. The installed 286 publishes
native token `$400044`, served by the callback that already serves Open, OpenRF, GetEOF and
Close, and its banked dispatcher admits the word only in the profile that publishes that
token (a superset of the CompactMem profile). The token has no thunk bytes: the call is made
by trap word, so the disjoint-thunk check (SPEC-0165) is unaffected. The file callback now
reads the request from a stack parameter block like Open does; its output is written only after
the whole call succeeds.

Decisions encoded here and open for the owner: G1, a positive directory index (by-index
lookup) is refused instead of enumerating the volume; G2, a file with an open fork is refused
because the full call also returns the first open path's reference number in `ioFRefNum` and
the name in `ioNamePtr`, which this profile does not rewrite; G3, `ioFlAttrib` reports only the
lock bit, taken from bit 0 of the directory entry's flag byte, because no fork of the named
file is open and the volume has no directories (the matching HFS record bit is documented;
that the MFS flag byte uses the same bit is an assumption for human review); G4, `ioFlVersNum`
is 0, which is always its value in the documentation. The [receipt](../development/system-disk-get-file-info-20261212.md)
separates authored callers from the selected-disk observation. No physical or complete
System/Finder compatibility claim follows.
