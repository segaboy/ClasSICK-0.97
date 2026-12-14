<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# System Disk ReleaseResource on Macintosh 128K and installed 286 (Linux developer build)

On December 12, a Linux developer build of both targets implemented `ReleaseResource`
(`A9A3`). Under a Linux BootHush the selected System Disk's call to it (the request that
follows `A04F`) returned on both targets, and its next request is GetResource of an `INIT`
resource, which also returns; the request after that is `A992` (DetachResource), which the
profile refuses. These are developer-build results: the pinned Windows qualification
suites for this slice have not been run, and Finder and the System desktop have not booted.
Results that depend on A04F say "with A04F as a no-op scope boundary" and on this slice
"with ReleaseResource leaking" (the startup allocator cannot free, SPEC-0164). No caller or
runtime was patched to make the selected-disk trials proceed.

## Implemented scope

SPEC-0164 / SRC-0646 / IMPL-0196 / TEST-0258.

| Situation | Effect |
| --- | --- |
| Handle from GetResource | master pointer set to NIL; the map's handle field kept; ResErr 0; argument popped; memory leaked |
| The same handle again | same result (idempotent) |
| NIL, odd, NewHandle or unknown block; or no GetResource has run | ResErr -192 (resNotFound); nothing else changes |
| Before InitResources | refused through the existing stop, state unchanged |
| RAM patch on slot $1A3 | the patch owns the call; the saved native entry releases when called directly |
| Reload of a released resource | not implemented (stops through the existing corrupt-handle refusal) |

The Mac ROM publishes a native entry at slot $1A3; the installed 286 publishes token
$40003A, served by the GetResource callback, and a new banked-dispatcher profile
(`cs_s1_banked_release_resource_step`) is the only one that admits A9A3. The shared core
gained a record walk over the cached map and a handle-block check. Open decisions with
the encoded defaults: R1 a second release succeeds; R2 a NewHandle block is not a resource
handle; R3 memory is leaked, not reclaimed; R4 no reload after release.

## Verification

Everything below ran under a Linux BootHush (`d347b43a94d51e1b3f317b764d7ffca6b19470ebfd335f3810667e8acfe7d426`, the
Linux port committed locally as BootHush `c871714` on `claude/linux-build`) on ClasSICK
`ee95197` (branch `claude/init-fonts`) plus this slice's and the A04F, headroom changes'
uncommitted changes. The toolchain is the private Linux developer wrapper described in the
[GetResource receipt](system-disk-get-resource-20261211.md): Ubuntu GCC 11.4 with GNU
binutils 2.46 for m68k-unknown-elf and the Open Watcom snapshot of 2026-10-01. This is not
the qualified toolchain. Two independent builds produced byte-identical ROM, installer,
installed disk and manifest.

| Check actually executed | Result |
| --- | --- |
| New hosted dispatcher test (`tests/banked-release-resource.c`), ASan/UBSan, `-Wall -Wextra -Werror -Wconversion -Wsign-conversion` | 200 checks passed |
| Shared core test (`tests/startup-get-resource-core.c`, new record-walk and handle-block checks) | 806 checks passed |
| Hosted dispatcher tests A04F, InitApplZone, SysError, InitFonts, GetResource, banked-services, banked-trap-set, and the startup-heap test (unchanged) | 318, 258, 212, 214, 183, 619,707 and 701,974 checks passed; startup-heap exit 0 |
| 286 build; link | clean; payload 45,054 bytes; BSS 11,149 bytes; payload plus BSS ends at 56,203 of the 61,440-byte near-segment limit |
| Mac ROM, repo layout, stack and BSS checks | 19,748 of 65,536 bytes |
| Authored cases (release, not-resource, patched, before-init), cold boots on both targets | 4 cases x 2 targets passed; guest state byte-identical across targets |
| The same cases against the previous (A04F) build | fail on the Mac ROM, as they should (the profile refuses A9A3; cycle limit) |
| GetResource, InitFonts, SysError, data-fork, NewHandle, InitApplZone and A04F authored suites | 9, 10, 6, 8, 4, 4 and 3 cases passed on both targets |
| Installer on a blank 21,411,840-byte disk | installed disk matches the manifest; blank input unchanged |
| Paired disk-startup build suite (`run_dsb`, six shards) | all six passed |
| InitResources, fork-reference, SetApplBase, resource-map, service-boundary and 286-continuation suites | passed (continuation with the selected disk) |
| Selected disk, three cold starts per target | the Mac passes through the A04F and ReleaseResource routines to its stop; the 286 reaches the ReleaseResource callback and stops at POST $D2; identical repeats |
| Observer controls (A000, A002, A8FE, A912, A9A0, A722, and a branch with no following word) | all read back correctly |
| Following trap word after ReleaseResource on the selected disk | `A9A0` (GetResource); its argument fields read type `INIT`, ID 0 |
| The word after that GetResource returns | `A992` (DetachResource) |
| System Disk image hash after the runs | unchanged, `1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647` |

Artifacts: Mac ROM `ea74e641866e4440f7b2f54c3464b9ff35813dbd736ef36bd0a923f9574ee661`,
installer floppy `12237380a3651bb40dd8e6197b47e0a9571bbd2df032124de9345e31e100d7b1`,
installed disk `0c4def442186db32bfcf9cb1097d104fc1b47ef6259792b63695c2cdd811ae0b`,
manifest `7082e72abf159321d910712a533dd51a06763f7fbb289d82338ca1eec7e880d0`.

## Limits and next blocker

`A992` is the next refused request; Apple's Resource Manager reference names it
DetachResource (SRC-0646 notes its page), which is the next slice. The 286 near-segment
budget (payload plus BSS below `$F000`) now has 5,237 bytes of room left, roughly three
more services of this size, after which the 286 memory layout or the code size must change.
Not run: the pinned Windows build and qualification, the indexed repository guard (no
PowerShell on the Linux VM), `Test-ScreenSizeCaller`, `Test-StartupSystemName`, and CMake
registration of the new hosted test target and of `Test-StartupReleaseResource.py`. The new
suite has not been run through its own `Test-StartupReleaseResource.py` entry point; the
authored cases and the selected-disk observation ran through a private Linux runner that
reuses the suite's fixtures and checks unchanged, and the INIT request and the word after it
were read with a private probe using the same published-argument technique as the
GetResource suite. No physical hardware was used.
