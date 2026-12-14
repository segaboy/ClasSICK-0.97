<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# System Disk CompactMem on Macintosh 128K and installed 286 (Linux developer build)

On December 12, a Linux developer build of both targets implemented `CompactMem` (`A04C`,
and `A44C` with the system-zone flag). Under a Linux BootHush the selected System Disk's call
to it returned on both targets. The request that had stopped the previous build was `A44C`
with `D0` = `$00020000`; after the answer the disk asks for BlockMove twice (`A02E`, already
served, 16 bytes each) and then for GetFileInfo (`A00C`), which the profile refuses. These
are developer-build results: the pinned Windows qualification suites for this slice have not
been run, and Finder and the System desktop have not booted. Results that depend on the
earlier slices say "with A04F as a no-op scope boundary" and "with Detach and Release
leaking"; this slice adds "with a bump allocator" (SPEC-0166). No caller or runtime was
patched to make the selected-disk trials proceed. The INIT code the disk loaded is not run by
this slice.

## Implemented scope

SPEC-0166 / SRC-0648 / IMPL-0198 / TEST-0260.

| Situation | Effect |
| --- | --- |
| `A04C` | D0 = room left in the current zone (end less cursor, 0 when full); memory-error word 0 |
| `A44C` | the same for the system zone, whatever TheZone says |
| D0 on entry | ignored: any size, zero, negative or `$800000` gives the same answer |
| Full zone, or ApplLimit at or below the cursor | D0 = 0, Z set |
| Other registers, TheZone, ApplLimit, cursors and blocks | unchanged; condition codes are a word test of D0's low word |
| `A24C`, `A64C`, `A84C`, `A14C` and neighbouring words | refused through the existing stop, state unchanged |
| RAM patch on slot $4C | the patch owns both words; NewPtr, NewHandle and InitApplZone keep their own slots |
| Earlier profiles | refuse both words exactly as before |

The Mac ROM publishes a native entry at slot $4C; the installed 286 publishes token
$400042, served by the heap callback that serves NewPtr, NewHandle, InitApplZone and A04F,
and a new banked-dispatcher profile (`cs_s1_banked_compact_mem_step`) is the only one that
admits the two words. The token has no thunk bytes (the call is made by trap word), so the
disjoint-thunk check from the DetachResource slice is unaffected. Open decisions with the
encoded defaults: C1 the argument is ignored; C2 the result is the zone's remaining
capacity; C3 only the plain and SYS words are served; C4 the memory-error word is 0 even for
a full zone.

## Verification

Everything below ran under a Linux BootHush (`d347b43a94d51e1b3f317b764d7ffca6b19470ebfd335f3810667e8acfe7d426`, the
Linux port committed locally as BootHush `c871714` on `claude/linux-build`) on ClasSICK
`ee95197` (branch `claude/init-fonts`) plus this slice's and the A04F, headroom,
ReleaseResource and DetachResource changes' uncommitted changes. The toolchain is the private
Linux developer wrapper described in the [GetResource receipt](system-disk-get-resource-20261211.md):
Ubuntu GCC 11.4 with GNU binutils 2.46 for m68k-unknown-elf and the Open Watcom snapshot of
2026-10-01. This is not the qualified toolchain. Two independent builds produced
byte-identical ROM, installer, installed disk and manifest.

| Check actually executed | Result |
| --- | --- |
| New hosted dispatcher test (`tests/banked-compact-mem.c`), ASan/UBSan, `-Wall -Wextra -Werror -Wconversion -Wsign-conversion` | 590 checks passed; admitting the words one profile early makes it fail at the earlier-profile refusal |
| Heap-core test (`tests/startup-heap.c`, with new room and refusal checks) | exit 0 |
| Hosted tests DetachResource, ReleaseResource, shared core, A04F, InitApplZone, SysError, InitFonts, GetResource, banked-services, banked-trap-set | 256, 200, 806, 318, 258, 212, 214, 183, 619,707 and 701,974 checks passed |
| 286 build; link | clean; payload 45,718 bytes; BSS 11,149 bytes; payload plus BSS ends at 56,867 of the 61,440-byte near-segment limit |
| Mac ROM, repo layout, stack and BSS checks | 20,400 of 65,536 bytes |
| Authored cases (zones, limit, patch, independent), cold boots on both targets | 4 cases x 2 targets passed; guest state byte-identical across targets |
| The same cases against the previous (DetachResource) build | fail on the Mac ROM, as they should (the profile refuses A44C; cycle limit) |
| GetResource, InitFonts, SysError, data-fork, NewHandle, InitApplZone, A04F, ReleaseResource and DetachResource authored suites | 9, 10, 6, 8, 4, 4, 3, 4 and 5 cases passed on both targets |
| Installer on a blank 21,411,840-byte disk | installed disk matches the manifest; blank input unchanged |
| Paired disk-startup build suite (`run_dsb`, six shards) | all six passed |
| InitResources, fork-reference, SetApplBase, resource-map, service-boundary and 286-continuation suites | passed (continuation with the selected disk) |
| Selected disk, three cold starts per target | identical repeats; the Mac passes through the CompactMem routine to its stop |
| Observer controls (A000, A002, A8FE, A912, A9A0, A722, and a branch with no following word) | all read back correctly |
| Following trap word after CompactMem on the selected disk | `A02E`: BlockMove, 16 bytes (`D0` = `$10`), source `$000082B0`, destination `$00000970` |
| The request after that | `A02E` again: 16 bytes, source `$000082BC`, destination `$000002E0` |
| The request after the second move | `A00C` (GetFileInfo): `D0` = `$0000FFFF`, `A0` = `$000077AC` (an 80-byte parameter block on the caller's stack; the trap opcode itself is at `$00008340`); refused, the Mac stops 3,190 cycles later |
| 286, heap-callback visits | 7; visit 7 (cycle 253,751,569) is CompactMem; no eighth visit |
| 286, block-move callback visits | 3; visits 2 and 3 (cycles 254,486,809 and 255,022,902) follow CompactMem, then the 286 halts after POST $D2 (262,997,233), matching the Mac |
| System Disk image hash after the runs | unchanged, `1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647` |

Artifacts: Mac ROM `0effc2cfc319d5ca6d5d5c2e9a54a4d9cb0c683b953ec2c5d39a8d67a00d1a41`,
installer floppy `e49527803f5aa77dd0c7b75632732755d8074c10724e939713209771c3d7d183`,
installed disk `38278efd805c803e2f0debbb9fca7de133fcf3dfa653f44a85f8972c37cfff6c`,
manifest `7bc91764d6daf84251ed32bb36f613fadd29894f34c67e69b634f279364e4286`.

## Limits and next blocker

`A00C` (GetFileInfo, an MFS file-system call) is the next refused request; its parameter block
is at `$000077AC` on the caller's stack (`$00008340` is where the trap opcode sits), so the next
slice reads the file name and volume fields from it and answers from the mounted volume's
directory. The two BlockMoves were already served; only their
register arguments were read. The `INIT` handles the disk holds are not called yet. The 286
near-segment budget (payload plus BSS below `$F000`) has 4,573 bytes of room left, roughly one
more service of this size, after which the 286 memory layout or the code size must change.
Not run: the pinned Windows build and qualification, the indexed repository guard (no
PowerShell on the Linux VM), `Test-ScreenSizeCaller`, `Test-StartupSystemName`, and CMake
registration of the new hosted test target and of `Test-StartupCompactMem.py`. The new suite
has not been run through its own `Test-StartupCompactMem.py` entry point; the authored cases
and the selected-disk observation ran through a private Linux runner that reuses the suite's
fixtures and checks unchanged, and the request sequence after CompactMem and the callback
counts were read with private probes using the same published-argument technique as the
GetResource suite. No physical hardware was used.
