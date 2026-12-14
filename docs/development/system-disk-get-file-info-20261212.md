<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# System Disk GetFileInfo on Macintosh 128K and installed 286 (Linux developer build)

On December 12, a Linux developer build of both targets implemented `GetFileInfo` by name
(`A00C`, `PBGetFInfo`). Under a Linux BootHush the selected System Disk's own call to it
returned on the Mac with `ioResult` 0, D0 = 0 and the Z flag set. The request it makes is for
the file named "Finder": an 80-byte parameter block at `$000077AC` on the caller's stack
(the trap opcode itself is at `$00008340`), `ioNamePtr` `$0000805A` pointing at the Pascal string
"Finder", and volume reference, version and directory index all zero. The next request, 296
cycles after the return, is `A9F2` (`_Launch`) with a name pointer `$0000805A` argument on the
caller's stack; the profile refuses it and both targets stop there. These are developer-build
results: the pinned Windows qualification suites for this slice have not been run, and
Finder and the System desktop have not booted. Results that depend on the earlier slices say
"with A04F as a no-op scope boundary", "with Detach and Release leaking" and "with a bump
allocator"; this slice adds "with by-name lookup only" (SPEC-0167). No caller or runtime was
patched to make the selected-disk trials proceed. The INIT code the disk loaded is not run by
this slice, and the information the call returned for "Finder" was not read.

## Implemented scope

SPEC-0167 / SRC-0649 / IMPL-0199 / TEST-0261.

| Situation | Effect |
| --- | --- |
| A matching file name (case-insensitive), volume reference 0, 1 or -1, version 0, directory index 0 or negative | `ioResult` 0, D0 0, Z set; parameter block bytes 30 to 79 hold the lock bit, a zero version byte and the directory entry's Finder bytes, file number, fork start blocks, lengths and dates |
| Unknown name; empty or control-character name; unknown volume reference | -43; -37; -35 (nothing written) |
| Damaged directory; failed read | -60; -36 (nothing written) |
| Positive directory index; path name; leading dot; byte at or above `$80`; nonzero version; a file with an open fork | refused through the existing stop, guest state unchanged |
| Other registers, other parameter block fields | unchanged (D0 is the result, flags are a word test of it) |
| RAM patch on slot $0C | the patch owns the word; every other slot keeps its own entry |
| Earlier profiles | refuse the word exactly as before |

The Mac ROM publishes a native entry at slot $0C; the installed 286 publishes token $400044,
served by the callback that serves Open, OpenRF, GetEOF and Close, and a new banked-dispatcher
profile (`cs_s1_banked_get_file_info_step`) is the only one that admits the word. The token
has no thunk bytes, so the disjoint-thunk check from the DetachResource slice is unaffected.
Open decisions with the encoded defaults: G1 a positive directory index is refused; G2 a file
with an open fork is refused; G3 `ioFlAttrib` reports only the lock bit, and that the MFS flag
byte's bit 0 is the lock bit is an assumption for human review; G4 `ioFlVersNum` is 0.

## Verification

Everything below ran under a Linux BootHush (`d347b43a94d51e1b3f317b764d7ffca6b19470ebfd335f3810667e8acfe7d426`, the
Linux port committed locally as BootHush `c871714`, with the headless window model of `57c5e40`, on `claude/linux-build`) on ClasSICK
`ee95197` (branch `claude/init-fonts`) plus this slice's and the A04F, headroom,
ReleaseResource, DetachResource and CompactMem changes' uncommitted changes. The toolchain is
the private Linux developer wrapper described in the [GetResource receipt](system-disk-get-resource-20261211.md):
Ubuntu GCC 11.4 with GNU binutils 2.46 for m68k-unknown-elf and the Open Watcom snapshot of
2026-10-01. This is not the qualified toolchain. Two independent builds produced
byte-identical ROM, installer, installed disk and manifest.

| Check actually executed | Result |
| --- | --- |
| New hosted dispatcher test (`tests/banked-get-file-info.c`), ASan/UBSan, `-Wall -Wextra -Werror -Wconversion -Wsign-conversion` | 641 checks passed; admitting the word one profile late makes it fail at the first native call |
| New hosted core test (`tests/startup-get-file-info-core.c`, synthetic MFS volume, hand-written expected bytes), same flags | 55 checks passed; four deliberate defects (wrong flag bit, off-by-one index limit, missing data fork comparison, swapped length field) each fail it |
| Hosted tests CompactMem, DetachResource, ReleaseResource, A04F, InitApplZone, SysError, InitFonts, GetResource, banked-services, banked-trap-set, startup-heap, shared core, resource-map | 590, 256, 200, 318, 258, 212, 214, 183, 619,707, 701,974 checks; startup-heap exit 0; shared core 806; resource map 2,155 |
| 286 build; link | clean; payload 46,364 bytes; BSS 11,153 bytes; payload plus BSS ends at 57,517 of the 61,440-byte near-segment limit |
| Mac ROM, repo layout, stack and BSS checks | 21,228 of 65,536 bytes |
| Authored cases (by name, errors, locked and typed, open other file, open same file, path name, version number, positive index, patched), cold boots on both targets | 9 cases x 2 targets passed; guest state byte-identical across targets |
| The same cases against the previous (CompactMem) build | fail on the Mac ROM, as they should (the profile refuses A00C; cycle limit) |
| GetResource, InitFonts, SysError, data-fork, NewHandle, InitApplZone, A04F, ReleaseResource, DetachResource and CompactMem authored suites | 9, 10, 6, 8, 4, 4, 3, 4, 5 and 4 cases passed on both targets |
| Installer on a blank 21,411,840-byte disk | installed disk matches the manifest; blank input unchanged |
| Paired disk-startup build suite (`run_dsb`, six shards) | all six passed |
| InitResources, fork-reference, SetApplBase, resource-map, service-boundary and 286-continuation suites | passed (continuation with the selected disk) |
| Selected disk, three cold starts per target | identical repeats; both targets answer the GetFileInfo request and stop at the following request |
| Observer controls (A000, A002, A8FE, A912, A9A0, A722, and a branch with no following word) | all read back correctly |
| Mac, request after the second BlockMove | `A00C` at cycle 356,875,240: caller `D0` = `$0000FFFF`, `A0` = `$000077AC`; `ioNamePtr` `$0000805A` = "Finder", other input fields 0 |
| Mac, the service and the return | the service routine is entered at cycle 356,878,362; the caller resumes at cycle 359,199,104 with D0 = 0, SR = `$2704` and `ioResult` = 0 (the 2.3 million cycles are the floppy directory read) |
| Mac, the request after the return | `A9F2` at cycle 359,199,400 (296 cycles later); the Mac stops through the existing refusal at cycle 359,200,000 |
| 286, the file callback | entered for `A00C` at cycle 263,135,493 (after both block moves), then the 286 halts after POST $D2 at cycle 264,621,831 |
| System Disk image hash after the runs | unchanged, `1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647` |

Artifacts: Mac ROM `d51e154e75e0c4f16299cac0ad58311ca2476738e102d6d5281fb47dcb4169d5`,
installer floppy `d6cacdd904ab517f8cdc7c02f428d3019622d343e85f59064462bdbb66309b6a`,
installed disk `52beeb387c2443f97557ce643194558dc9908156570683b14bad10d4c975757e`,
manifest `5ffe596da8ef2a3d77fe3d65ea54c4c80b06738f18be91ecf2e7fdf8f6ca6d6d`.

## Limits and next blocker

`A9F2` (`_Launch`, a Segment Loader call that opens the named application's resource fork,
loads its jump table and first code segment and jumps into it) is the next refused request,
and it is a different size of job from the services so far: it needs the application heap
and stack layout, the Segment Loader's `CODE` 0 and `CODE` 1 handling, and then whatever the
launched code calls (QuickDraw, the Window, Menu, Event, Dialog, Control, TextEdit and Desk
Managers and font interpretation). Each of those still has to be implemented from published
documents one service at a time, and the 286 near-segment budget (payload plus BSS below
`$F000`) has 3,923 bytes of room left, less than one more service of this size: the 286 memory
layout or the code size must change before another service of any size is added. The `INIT`
handles the disk holds are not called yet. Not run: the pinned Windows build and
qualification, the indexed repository guard (no PowerShell on the Linux VM),
`Test-ScreenSizeCaller`, `Test-StartupSystemName`, and CMake registration of the new hosted
test targets and of `Test-StartupGetFileInfo.py`. The new suite has not been run through its
own `Test-StartupGetFileInfo.py` entry point; the authored cases and the selected-disk
observation ran through a private Linux runner that reuses the suite's fixtures and checks
unchanged, and the request sequence, the return values and the callback counts were read with
private probes using the same published-argument technique as the GetResource suite. No
physical hardware was used.
