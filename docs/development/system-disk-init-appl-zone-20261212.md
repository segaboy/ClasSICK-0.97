<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# System Disk InitApplZone on Macintosh 128K and installed 286 (Linux developer build)

On December 12, a Linux developer build of both targets reset the application heap
zone on request. Under a Linux BootHush the selected System Disk's InitApplZone call
(the request that follows its cleared system-heap NewHandle) returned on both
targets. The next request is `A04F`, which the profile refuses. These are
developer-build results: the pinned Windows qualification suites for this slice have
not been run, and Finder and the System desktop have not booted. No caller or runtime
was patched to make the selected-disk trials proceed.

## Implemented scope

SPEC-0162 / SRC-0644 / IMPL-0193 / TEST-0255. InitApplZone (A02C) takes no
parameter and returns noErr.

| Situation | Effect |
| --- | --- |
| Call | application cursor back to $010080; TheZone ($118) = $00010000; memory-error word = 0; system zone, its cursor, ApplZone, SysZone, HeapEnd and ApplLimit untouched |
| Registers | D0 high word, A0, D1, A1 and the stack kept; D0 low word 0; flags from a word test of D0 (Z set) |
| Memory contents | not cleared; the blocks' addresses are reused |
| Repeat | no further change |
| Lowered ApplLimit | still bounds the zone after the reset |
| RAM patch on slot $2C | the patch runs in place of the service; the dispatcher restores A0 |
| RAM patch on NewHandle's slot | no effect on InitApplZone |

The Mac ROM publishes a stub at trap slot $2C that calls a C helper
(`cs_mac_reset_application_zone`). The installed 286 publishes native token $400036,
served by the callback that already serves NewPtr, SetApplBase and NewHandle; a new
banked-dispatcher profile (`cs_s1_banked_init_appl_zone_step`) is the only one that
admits A02C.

Open decisions, with the encoded defaults: I1 the reset reuses the application zone's
addresses, which makes stale any handle GetResource placed in that zone (the zone is
current at startup, so an early resource may have landed there unless its system-heap
attribute sent it to the system zone); I2 the zone's grow-zone function is not modelled;
I3 memory is not cleared; I4 A0 is preserved by both the service and the dispatcher's own
OS-trap rule; I5 SetApplBase is unchanged and stays independent. The source is in
SRC-0644; a human provenance reviewer must still confirm its pages.

## Verification

Everything below ran under a Linux BootHush (`d347b43a94d51e1b3f317b764d7ffca6b19470ebfd335f3810667e8acfe7d426`,
the Linux port committed locally as BootHush `c871714` on `claude/linux-build`) on
ClasSICK `191afde` plus this and the preceding InitFonts, SysError, data-fork and
NewHandle slices' uncommitted changes (branch `claude/init-fonts`). The toolchain is
the private Linux developer wrapper described in the
[GetResource receipt](system-disk-get-resource-20261211.md): Ubuntu GCC 11.4 with GNU
binutils 2.46 for m68k-unknown-elf and the Open Watcom snapshot of 2026-10-01. This is
not the qualified toolchain. Two independent builds produced byte-identical ROM,
installer, installed disk and manifest.

| Check actually executed | Result |
| --- | --- |
| Hosted heap test (`tests/startup-heap.c`), ASan/UBSan, `-Wall -Wextra -Werror -Wconversion -Wsign-conversion`, with the new reset cases | passed |
| New hosted dispatcher test (`tests/banked-init-appl-zone.c`) | 258 checks passed |
| Hosted dispatcher tests SysError, InitFonts, GetResource, banked-services, banked-trap-set (unchanged) | 212, 214, 183, 619,707 and 701,974 checks passed |
| 286 build; PC sources under Open Watcom `-we`; link | clean; payload 42,916 of 43,008 bytes (92 spare) |
| Mac ROM, repo layout, stack and BSS checks | 18,836 of 65,536 bytes |
| New authored InitApplZone suite, both targets | 4 cases each pass; guest-visible state byte-identical across targets |
| Paired disk-startup build suite (`Test-DiskStartupBuild.py`) | passed in six shards |
| NewHandle, data-fork, InitFonts, GetResource and SysError authored suites on this build | 4, 8, 10, 9 and 6 cases pass on both targets |
| InitResources, SetApplBase, fork-reference, resource-map, screen-size and service-boundary regressions | passed |
| Installed 286 continuation classifier | authored controls and three selected-disk cold starts passed (with InitApplZone added to its native-service list) |
| 286 installer floppy on a blank 21,411,840-byte disk | installed disk SHA-256 equals the manifest's; the blank input unchanged |
| Selected disk, both targets, three repeats each | InitApplZone returned; repeated identically |

The four authored cases are: a reset after blocks in both zones, a failed request and
a direct store that makes the system zone current (the application cursor restarts at
$010080, the system cursor keeps its place, TheZone returns to $010000, the
memory-error word clears); a lowered ApplLimit ($010100) that still bounds the zone
after the reset, with exhaustion forgotten and a repeated call a no-op; a RAM routine
that owns slot $2C (answering with a recognisable D0 and A0, which the dispatcher's
own rule restores to the caller's A0) after which the cursor is not reset; and a RAM
routine on NewHandle's slot while InitApplZone runs natively. Every call records SR,
D0, A0, D1, A1, the memory-error word and TheZone, and the flags must describe the
result with V and C clear. Frozen suites ran against the new build with their Windows
hash pins and receipt writing replaced by a private harness that still checks both
twins, the sources against the tree and the disk hash. The cold cases of
`Test-DiskStartupBuild.py` ran through the private six-shard wrapper described in the
[data-fork receipt](system-disk-data-fork-20261212.md). The banked-trap-set test is an
existing file that fails `-Werror=misleading-indentation` under this GCC; it was built
with `-Wno-error=` for that one diagnostic and is unchanged by this slice.

On the selected System Disk, the Mac target enters SysError at cycle 236,416,878,
reaches the Open at 236,421,872, the Close at 272,114,428, the NewHandle stub at
272,119,390 and the InitApplZone stub at 272,125,402, and refuses the following trap
at 272,129,056. The decoded trap word of that next request, read three times, is
`A04F`; authored control disks that call InitApplZone and then carry `A000`, `A002`,
`A8FE`, `A912`, `A9A0`, `A722` and no trap each reported exactly that word, or none. The
286 enters SysError at cycle 177,708,640, reaches the NewHandle callback at
186,287,068 and the InitApplZone callback at 186,674,365, and the dispatcher refuses
the following service with the terminal at 186,785,530 (a policy stop, not a named
service). The disk's SHA-256 was
`1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647` before and after,
and the carrier copy was unchanged. Only documented argument fields, trap words and our
own service boundaries were observed, and no disk bytes are recorded here. Authored
disks are synthetic fixtures; neither result type establishes physical behavior,
complete ROM parity or boot acceptance.

Corrected during the work, not counted as qualification: the first run of the new
hosted dispatcher test expected the wrong status-register value for the two kinds of
call (a native stand-in leaves SR as found, while a patch's return publishes the flags
of a word test of D0); the first run of the 286 continuation classifier failed because
its authored "unhandled trap" control for the InitApplZone name now reached a native
service and looped, until InitApplZone joined its native-service list; the first
version of the authored patch case expected A0 to carry the patch's answer, but the
dispatcher restores A0 for a trap whose bit 8 is clear. A scratch debug file created
in the working tree while diagnosing the test was removed (deletion permission was
granted for that).

## Not run

The pinned Windows build and its qualification, `Test-ScreenSizeCaller.py` and
`Test-StartupSystemName.py` (both pin the earlier exact ROM and manifest),
`ChecksumRetry`, `ServiceLabels` and `Files`, the repository guard, and Tilt's `test_*`
scripts. The hosted heap test needs no new CMake block (the existing `startup.new-ptr`
target builds it); the new dispatcher test needs one, which this change does not apply
because `CMakeLists.txt` has owner edits: a target `classick_banked_init_appl_zone_tests`
built from `tests/banked-init-appl-zone.c` with the sources of the
`banked-sys-error` target, registered as `banked.init-appl-zone`. Provided for the
Windows run:

```powershell
python -B scripts/Test-StartupInitApplZone.py --build $build --emulator $qualified --sequence-emulator $sequence --service-observer $observer --qualification-sha256 $digest --m68k-bin $m68k --output $initapplzone --disk $disk
python -B scripts/Test-PC286InitContinuation.py --kit $build --emulator $sequence --disk $disk --output $continuation
python -B scripts/Test-DiskStartupBuild.py --m68k-bin $m68k --tool-root $toolroot --assembler $assembler --emulator $qualified --output $generated
```

`$build` is a fresh `Test-DiskStartupBuild.py` output whose `report.json` digest is
`$digest`; the other variables are defined in the
[SetApplBase receipt](system-disk-set-appl-base-20261211.md).
`provenance/sources.md` carries a SRC-0644 section.

| Artifact | SHA-256 |
| --- | --- |
| Mac ROM (Linux developer build) | `e0479b155e9b9dbe89385f1b0a5df09054e7028285bf660da03b349a2acd49e1` |
| 286 installer | `0de3c6d111d29343b2b2399907dd41cb9bde3af97a27e6fb7fdc3c1a4f9e5853` |
| Installed 286 disk | `58384fda901c5e8cde7c4fbbe1a39257bbbae470401e4ee6e0df72b415f075b2` |
| Manifest | `070e6111dbff24c1ae2e9b427344171500e21c3d96e9dafa9ecf791ec9ea8d33` |
| Authored plus selected-disk InitApplZone report | `4c3258a9dc93b8d65168790ceee532fab0492dcae6d54e2f9731059c65df8bbf` |
| 286 continuation report | `de233f21be1b65b317b055f6e0f41117816460c2b5074208e8d2e67aac5a22ff` |

## Limits and next blocker

The next implementation blocker is the request that follows: `A04F`, a trap whose
name this repository's catalog does not yet record. One third-party trap list, read
through a summarising fetch and not confirmed by a second source or by Apple's published
documentation, names it `_RDrvrInstall`; treat that as a lead only. The owner should
confirm the trap and its documented argument fields before it is implemented. After it, the resource loop the selected disk's startup runs next
(ReleaseResource, DetachResource, the resource-type loop, CompactMem, GetFileInfo,
Launch) and the Segment Loader and managers it depends on (QuickDraw drawing, Window,
Menu, Event, Dialog, Control, TextEdit, Desk) remain unimplemented. Handle disposal,
resizing, locking, purging, moving and compaction are still absent. Reads of the data
fork, writes and persistence, System/Finder startup, full original-ROM and native-286
parity, human provenance review (including the Memory Manager pages in SRC-0644) and
physical qualification remain open. The 286 payload now has only 92 bytes left under
its 43,008-byte limit, so the next service cannot fit without reconsidering the
installer layout (the limit is `INSTALLER_MAX_PAYLOAD` in `scripts/pc286_loader.py`,
set by the installer floppy's track structure) or trimming existing code. x64 stays
paused. Claude (Sonnet 5.5) did the work directly; effort was not metered apart from
tool waits. Existing unrelated checkout edits are preserved.
