<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# System Disk DetachResource on Macintosh 128K and installed 286 (Linux developer build)

On December 12, a Linux developer build of both targets implemented `DetachResource`
(`A992`). Under a Linux BootHush the selected System Disk's calls to it returned on both
targets. The disk requests `INIT` IDs 0 to 31 in order with GetResource; the System file
holds three (IDs 0, 1 and 2), each loaded and then detached, and IDs 3 to 31 return NIL. The
request after the last one is `A44C` (CompactMem on the system heap), which the profile
refuses. These are developer-build results: the pinned Windows qualification suites for
this slice have not been run, and Finder and the System desktop have not booted. Results that
depend on A04F say "with A04F as a no-op scope boundary" and on this slice "with Detach and
Release leaking" (the startup allocator cannot free, SPEC-0164, SPEC-0165). No caller or
runtime was patched to make the selected-disk trials proceed. The INIT code the disk loads
is not run by this slice: the disk takes the handles and does not call into them before the
next refused request.

## Implemented scope

SPEC-0165 / SRC-0647 / IMPL-0197 / TEST-0259.

| Situation | Effect |
| --- | --- |
| Handle from GetResource | the map record's handle field becomes NIL; master pointer, block and data untouched; ResErr 0; argument popped; the old block stays allocated |
| The same handle again, or a ReleaseResource of it afterwards | ResErr -192 (resNotFound); nothing else changes |
| ReleaseResource of a handle, then DetachResource of it | succeeds (the map still holds it): record handle NIL, ResErr 0 |
| NIL, odd, NewHandle or unknown block; or no GetResource has run | ResErr -192; nothing else changes |
| Before InitResources | refused through the existing stop, state unchanged |
| RAM patch on slot $192 | the patch owns the call; the saved native entry detaches when called directly |
| Later GetResource of the detached resource | reloads into a new block under a new handle (old block leaked) |

The Mac ROM publishes a native entry at slot $192; the installed 286 publishes token
$40003E, served by the GetResource callback, and a new banked-dispatcher profile
(`cs_s1_banked_detach_resource_step`) is the only one that admits A992; it still admits
A9A3 with its own slot and token. Open decisions with the encoded defaults: T1 a
non-resource handle gets resNotFound; T2 a detached handle is no longer a resource handle;
T3 a reload gives a new handle and leaks the old block; T4 a released handle can still be
detached.

One defect found and fixed on the way: the first token, $40003C, lay two bytes into
ReleaseResource's four-byte thunk, so a direct call through the saved entry fetched that
thunk's RTS and returned without detaching. Only the 286's direct-call authored case saw it.
The token moved to $40003E, and the hosted dispatcher test now requires every thunk the
286 serves to own a distinct byte range (it fails with the old token).

## Verification

Everything below ran under a Linux BootHush (`d347b43a94d51e1b3f317b764d7ffca6b19470ebfd335f3810667e8acfe7d426`, the
Linux port committed locally as BootHush `c871714` on `claude/linux-build`) on ClasSICK
`ee95197` (branch `claude/init-fonts`) plus this slice's and the A04F, headroom and
ReleaseResource changes' uncommitted changes. The toolchain is the private Linux developer
wrapper described in the [GetResource receipt](system-disk-get-resource-20261211.md): Ubuntu
GCC 11.4 with GNU binutils 2.46 for m68k-unknown-elf and the Open Watcom snapshot of
2026-10-01. This is not the qualified toolchain. Two independent builds produced
byte-identical ROM, installer, installed disk and manifest.

| Check actually executed | Result |
| --- | --- |
| New hosted dispatcher test (`tests/banked-detach-resource.c`), ASan/UBSan, `-Wall -Wextra -Werror -Wconversion -Wsign-conversion` | 256 checks passed; with the old overlapping token the thunk-layout check fails |
| Hosted tests ReleaseResource, shared core, A04F, InitApplZone, SysError, InitFonts, GetResource, banked-services, banked-trap-set, and startup-heap (unchanged) | 200, 806, 318, 258, 212, 214, 183, 619,707 and 701,974 checks passed; startup-heap exit 0 |
| 286 build; link | clean; payload 45,316 bytes; BSS 11,149 bytes; payload plus BSS ends at 56,465 of the 61,440-byte near-segment limit |
| Mac ROM, repo layout, stack and BSS checks | 19,976 of 65,536 bytes |
| Authored cases (detach, after-release, not-resource, patched, before-init), cold boots on both targets | 5 cases x 2 targets passed; guest state byte-identical across targets |
| The same cases against the previous (ReleaseResource) build | fail on the Mac ROM, as they should (the profile refuses A992; cycle limit) |
| GetResource, InitFonts, SysError, data-fork, NewHandle, InitApplZone, A04F and ReleaseResource authored suites | 9, 10, 6, 8, 4, 4, 3 and 4 cases passed on both targets |
| Installer on a blank 21,411,840-byte disk | installed disk matches the manifest; blank input unchanged |
| Paired disk-startup build suite (`run_dsb`, six shards) | all six passed |
| InitResources, fork-reference, SetApplBase, resource-map, service-boundary and 286-continuation suites | passed (continuation with the selected disk) |
| Selected disk, three cold starts per target | identical repeats; the Mac passes through the ReleaseResource and DetachResource routines to its stop; the 286 reaches the third GetResource callback and POST $D2 |
| Observer controls (A000, A002, A8FE, A912, A9A0, A722, and a branch with no following word) | all read back correctly |
| Following trap word after the first DetachResource on the selected disk | `A9A0`; its argument fields read type `INIT`, ID 1 |
| Mac, GetResource requests in order | `DSAT` 0, then `INIT` 0 to 31 (32 calls), then `A44C` |
| 286, callback visits before the terminal | 37 (the first GetResource, one ReleaseResource, 32 INIT requests, 3 DetachResource), then a halt after POST $D2, matching the Mac |
| Resident map after the first three INIT requests (type, ID, attributes only) | `INIT` has IDs 0, 1, 2, attributes `$50` (system heap, locked); record handles NIL after the detach |
| System Disk image hash after the runs | unchanged, `1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647` |

Artifacts: Mac ROM `471fd5694e3331022392a19cfd936ba0df6856d753310e6586b59837f75816ba`,
installer floppy `9bd3159f43ce351580c0e677b9eba7bc90a77433f59e5def0515e757d0d2e094`,
installed disk `d29c0ce6f5e0efc587f01cd19334ed4c5ca97595bcb60f6712adfa68c7948789`,
manifest `055b2926e408956bf8f73b65bbd45b6dbe1681621f7d96e005ca397ad431f3f2`.

## Limits and next blocker

`A44C` is the next refused request, with `D0` = `$00020000` and the system flag set; Apple
publishes CompactMem as a Memory Manager call, which is the next slice. The `INIT` handles
the disk now holds are not called yet. The 286 near-segment budget (payload plus BSS below
`$F000`) has 4,975 bytes of room left, roughly two more services of this size, after which
the 286 memory layout or the code size must change. Not run: the pinned Windows build and
qualification, the indexed repository guard (no PowerShell on the Linux VM),
`Test-ScreenSizeCaller`, `Test-StartupSystemName`, and CMake registration of the new hosted
test target and of `Test-StartupDetachResource.py`. The new suite has not been run through
its own `Test-StartupDetachResource.py` entry point; the authored cases and the selected-disk
observation ran through a private Linux runner that reuses the suite's fixtures and checks
unchanged, and the request after DetachResource, the INIT ID sequence, the resident map
fields and the callback counts were read with private probes using the same
published-argument technique as the GetResource suite. No physical hardware was used.
