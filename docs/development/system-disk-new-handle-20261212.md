<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# System Disk NewHandle on Macintosh 128K and installed 286 (Linux developer build)

On December 12, a Linux developer build of both targets allocated handles from the
startup heap. Under a Linux BootHush the selected System Disk's NewHandle (system
heap, cleared, 12 bytes) returned on both targets. The next request is `A02C`, which
the profile refuses. These are developer-build results: the pinned Windows
qualification suites for this slice have not been run, and Finder and the System
desktop have not booted. No caller or runtime was patched to make the selected-disk
trials proceed.

## Implemented scope

SPEC-0161 / SRC-0643 / IMPL-0192 / TEST-0254. NewHandle (A122, with the CLEAR and
SYS flags) takes its logical size from D0 and returns the handle in A0 and the
result in D0's low word. A handle is a four-byte master pointer followed by the
payload; the master pointer holds the payload's address. The block comes from the
cursors NewPtr and GetResource already share.

| Situation | Effect |
| --- | --- |
| Size fits | A0 = handle, master pointer = handle + 4, D0 low word 0, memory-error word 0, condition codes from a word test of D0 |
| CLEAR | exactly the requested payload bytes are zeroed; the master pointer and a zero size's two reserved bytes are not |
| SYS, or the current zone is the system zone | allocated in the system zone |
| Zero size | four plus two reserved payload bytes |
| Size negative as a signed long, above the heap, or too large once four bytes are added | A0 = NIL, D0 low word -108, memory-error word -108; neither cursor changes |
| RAM patch on slot $22 | the patch runs in place of the service |
| RAM patch on NewPtr's slot | no effect on NewHandle |

The Mac ROM publishes the plain entry at trap slot $22 and three stubs for the
flagged words that join NewPtr's allocation path. The installed 286 publishes native
token $400034, served by NewPtr's native callback; a new banked-dispatcher profile
(`cs_s1_banked_new_handle_step`) is the only one that admits the NewHandle words.

Open decisions, with the encoded defaults: H1 the master pointer holds the bare
payload address with no lock, purge or resource flag bits; H2 handles never move and
nothing frees them; H3 a zero size reserves two payload bytes; H4 master pointers
come from the same cursor as payloads rather than from a separate block. The
sources are in SRC-0643; a human provenance reviewer must still confirm their pages.

## Verification

Everything below ran under a Linux BootHush (`d347b43a94d51e1b3f317b764d7ffca6b19470ebfd335f3810667e8acfe7d426`,
the Linux port committed locally as BootHush `c871714` on `claude/linux-build`) on
ClasSICK `191afde` plus this and the preceding InitFonts, SysError and data-fork
slices' uncommitted changes (branch `claude/init-fonts`). The toolchain is the
private Linux developer wrapper described in the [GetResource receipt](system-disk-get-resource-20261211.md):
Ubuntu GCC 11.4 with GNU binutils 2.46 for m68k-unknown-elf and the Open Watcom
snapshot of 2026-10-01. This is not the qualified toolchain. Two independent builds
produced byte-identical ROM, installer, installed disk and manifest.

| Check actually executed | Result |
| --- | --- |
| Hosted heap test (`tests/startup-heap.c`), ASan/UBSan, `-Wall -Wextra -Werror -Wconversion -Wsign-conversion`, with the new handle checks | passed |
| Hosted banked-dispatcher tests on the changed `banked-services.c`: SysError, InitFonts, GetResource, banked-services, banked-trap-set | 212, 214, 183, 619,707 and 701,974 checks passed (see note below on trap-set) |
| 286 build; PC sources under Open Watcom `-we`; link | clean; payload 42,704 of 43,008 bytes (304 spare) |
| Mac ROM, repo layout, stack and BSS checks | 18,716 of 65,536 bytes |
| New authored NewHandle suite, both targets | 4 cases each pass; guest-visible state byte-identical across targets |
| Paired disk-startup build suite (`Test-DiskStartupBuild.py`), including its NewPtr cases | passed in six shards (90 distinct case and lane pairs) |
| Data-fork, InitFonts, GetResource and SysError authored suites on this build | 8, 10, 9 and 6 cases pass on both targets |
| InitResources regression | 24 authored cold boots and 6 selected-disk trials passed |
| Resource-fork reference regression | 18 paired cold boots passed |
| SetApplBase regression | 20 paired boots passed |
| Resource-map, screen-size and service-boundary regressions | passed |
| Installed 286 continuation classifier | authored controls and three selected-disk cold starts passed |
| 286 installer floppy on a blank 21,411,840-byte disk | installed disk SHA-256 equals the manifest's; the blank input unchanged |
| Selected disk, both targets, three repeats each | NewHandle returned; repeated identically |

The four authored cases are: odd-size, CLEAR, zero-length, SYS and SYS-plus-CLEAR
handles (the bytes beside each CLEAR payload are pre-filled with `A5`, and the
transcript and heap bytes show which were zeroed, including the next handle's master
pointer landing in the first untouched bytes); a huge size, a negative size, a size
one byte too large for the zone, an exact fit and then a request with no room left;
a RAM routine that owns slot $22 and answers two calls; and a RAM routine on NewPtr's
slot while NewHandle allocates natively. Every call records SR, D0, A0, D1, A1, the
memory-error word and the long the handle points to, and the flags must describe the
result with V and C clear. Frozen suites ran against the new build with their Windows
hash pins and receipt writing replaced by a private harness that still checks both
twins, the sources against the tree and the disk hash. The cold cases of
`Test-DiskStartupBuild.py` ran through the private six-shard wrapper described in the
[data-fork receipt](system-disk-data-fork-20261212.md). The banked-trap-set test is an
existing file that fails `-Werror=misleading-indentation` under this GCC; it was built
without that one diagnostic as `-Wno-error=` and is unchanged by this slice.

On the selected System Disk, the Mac target enters SysError at cycle 236,416,878,
reaches the Open at 236,421,872 and the Close at 272,114,428, enters the NewHandle
stub at 272,119,390 and refuses the following trap at 272,125,350. The decoded trap
word of that next request, read three times, is `A02C`; authored control disks that
call NewHandle and then carry `A000`, `A002`, `A8FE`, `A912`, `A9A0`, `A722` and no
trap each reported exactly that word, or none. The 286 enters SysError at cycle
177,674,547, steps through Open and Close, reaches the NewHandle callback at
186,252,837 and the dispatcher refuses the following service with the terminal at
186,618,219 (a policy stop, not a named service). The disk's SHA-256 was
`1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647` before and after,
and the carrier copy was unchanged. Only documented argument fields, trap words and
our own service boundaries were observed, and no disk bytes are recorded here.
Authored disks are synthetic fixtures; neither result type establishes physical
behavior, complete ROM parity or boot acceptance.

Corrected during the work, not counted as qualification: the resource-map probe
build redirects the platform loop's profile function by macro, and failed on the
first run until the macro followed the rename; the first authored `sizes` run
expected the bytes after a CLEAR payload to stay untouched although the next handle's
master pointer is written there, and the expectation was corrected.

## Not run

The pinned Windows build and its qualification, `Test-ScreenSizeCaller.py` and
`Test-StartupSystemName.py` (both pin the earlier exact ROM and manifest),
`ChecksumRetry`, `ServiceLabels` and `Files`, the repository guard, and Tilt's
`test_*` scripts. The hosted test needs no new CMake block: the existing
`startup.new-ptr` target already builds `tests/startup-heap.c`. Provided for the
Windows run:

```powershell
python -B scripts/Test-StartupNewHandle.py --build $build --emulator $qualified --sequence-emulator $sequence --service-observer $observer --qualification-sha256 $digest --m68k-bin $m68k --output $newhandle --disk $disk
python -B scripts/Test-PC286InitContinuation.py --kit $build --emulator $sequence --disk $disk --output $continuation
python -B scripts/Test-DiskStartupBuild.py --m68k-bin $m68k --tool-root $toolroot --assembler $assembler --emulator $qualified --output $generated
```

`$build` is a fresh `Test-DiskStartupBuild.py` output whose `report.json` digest is
`$digest`; the other variables are defined in the
[SetApplBase receipt](system-disk-set-appl-base-20261211.md).
`provenance/sources.md` carries a SRC-0643 section.

| Artifact | SHA-256 |
| --- | --- |
| Mac ROM (Linux developer build) | `8b9ff095798b80d6c60564b42ec81163e9422c0d039c26bb07318f2ac023af3e` |
| 286 installer | `f32c891faaf0ef528bd222802d100fb81092f636f5c47fe6d23fd621a632aab4` |
| Installed 286 disk | `8e3b6e909adbcdd1157372b217e4ae13793ed57c910fc77bb7d365eb00ed84ea` |
| Manifest | `94cce89ef8f7de22459f9ff4e20f31b42d3b85ef5dd1af6565a7d35a91fe175e` |
| Authored plus selected-disk NewHandle report | `16b6c2148187fd62d464fff69c64e3910cfd8f45faf428b4f9bc4d3872d72d8d` |
| 286 continuation report | `1d8d8f36bf4066a1594557a58ead2217f35f79dd4187ee51e23fec87b3f7be3b` |

## Limits and next blocker

The next implementation blocker is the request that follows: `A02C` (InitApplZone).
Handle disposal, resizing, locking, purging, moving and compaction are still absent,
and the resource loop the selected disk's startup runs next will need some of them,
along with the Segment Loader and the managers the startup depends on: QuickDraw
drawing, Window, Menu, Event, Dialog, Control, TextEdit and Desk. Reads of the data
fork, writes and persistence, System/Finder startup, full original-ROM and
native-286 parity, human provenance review (including the Memory Manager pages in
SRC-0643) and physical qualification remain open. The 286 payload now has 304 bytes
left under its 43,008-byte limit, so the next service will need the installer layout
reconsidered or the existing code trimmed. x64 stays paused. Claude (Sonnet 5.5) did
the work directly; effort was not metered apart from tool waits. Existing unrelated
checkout edits are preserved.
