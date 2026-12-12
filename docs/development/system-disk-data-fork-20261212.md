<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# System Disk data-fork Open and Close on Macintosh 128K and installed 286 (Linux developer build)

On December 12, a Linux developer build of both targets opened the data fork of a
file read-only and closed it. Under a Linux BootHush the selected System Disk's
`_Open` of its System file and the `_Close` that follows both returned on both
targets. The next request on the Mac target is `A722`, an OS trap whose low byte
selects NewHandle, which the profile refuses. These are developer-build results:
the pinned Windows qualification suites for this slice have not been run, and
Finder and the System desktop have not booted. No caller or runtime was patched to
make the selected-disk trials proceed.

## Implemented scope

SPEC-0160 / SRC-0642 / IMPL-0191 / TEST-0253. A found file's data fork opens when
`ioPermssn` is 1, `ioMisc` is zero or a pointer to a 524-byte span of guest RAM,
the one slot is free and the allocation chain validates. `ioRefNum` is set to 32
and the result is 0. `_Close` of that reference returns 0 and frees the slot; a
zero or unknown reference returns -51.

| Situation | Effect |
| --- | --- |
| Found file, permission 1, buffer nil or in RAM, slot free | `ioRefNum` = 32, result 0, D0 low word 0, condition codes set from D0 |
| Data fork with zero length | opens as above |
| Second Open while the slot is live; any other permission; buffer outside guest RAM | terminal stop; guest state unchanged |
| Missing file, bad volume or bad argument | the lookup's existing result, as before |
| Close of the live reference | result 0, slot freed, can be reopened |
| Close of zero or any unknown reference | -51 (rfNumErr) |
| Close of the resource fork's reference | terminal stop (resource-fork Close is not implemented) |
| RAM patch owns the trap | the patch runs; a patch may still call the saved native entry |

The Mac ROM publishes a native entry at trap slot $01 for `_Close`. The installed
286 publishes native token $400020 with an authored A001/RTS thunk; the banked
dispatcher's file-service condition now admits it, and one function decides Open,
OpenRF, GetEOF and Close for both runtimes.

Open decisions, with the encoded defaults: F1 the reference value 32 is opaque and
unverified against the original ROM; F2 an access-path buffer is accepted only if
it lies in guest RAM and is otherwise ignored (this also keeps the pinned build
suite's "open-found" control, which passes an invalid pointer, refusing); F3 only
read permission is admitted; F4 one live data fork; F5 Close of an unknown
reference is -51 and of the resource fork's reference is refused. The sources are
in SRC-0642; a human provenance reviewer must still confirm their pages, and the
`PBClose` page in particular was not retrieved on its own.

## Verification

Everything below ran under a Linux BootHush (`d347b43a94d51e1b3f317b764d7ffca6b19470ebfd335f3810667e8acfe7d426`,
the Linux port committed locally as BootHush `c871714` on `claude/linux-build`) on
ClasSICK `191afde` plus this and the preceding InitFonts and SysError slices'
uncommitted changes (branch `claude/init-fonts`). The toolchain is the private
Linux developer wrapper described in the [GetResource receipt](system-disk-get-resource-20261211.md):
Ubuntu GCC 11.4 with GNU binutils 2.46 for m68k-unknown-elf and the Open Watcom
snapshot of 2026-10-01. This is not the qualified toolchain. Two independent builds
produced byte-identical ROM, installer, installed disk and manifest.

| Check actually executed | Result |
| --- | --- |
| Hosted banked-dispatcher tests on the changed `banked-services.c`: SysError, InitFonts, GetResource, banked-services, banked-trap-set; ASan/UBSan, `-Wall -Wextra -Werror -Wconversion -Wsign-conversion` | 212, 214, 183, 619,707 and 701,974 checks passed (see note below on trap-set) |
| 286 build; PC sources under Open Watcom `-we`; link | clean; payload 42,294 of 43,008 bytes (714 spare) |
| Mac ROM, repo layout, stack and BSS checks | 18,352 of 65,536 bytes; the Mac BSS fits `.mount_storage` |
| New authored data-fork suite, both targets | 8 cases each pass; guest-visible state byte-identical across targets |
| Mutation checks on the new harness (a wrong expected reference; a missing file name) | both detected |
| Paired disk-startup build suite (`Test-DiskStartupBuild.py`) | 92 cold cases passed in six shards, including the Open controls |
| InitFonts, GetResource and SysError authored suites on this build | 10, 9 and 6 cases pass on both targets |
| InitResources regression | 24 authored cold boots and 6 selected-disk trials passed |
| Resource-fork reference regression | 18 paired cold boots passed |
| SetApplBase regression | 20 paired boots passed |
| Resource-map, screen-size and service-boundary regressions | passed |
| Installed 286 continuation classifier | authored controls and three selected-disk cold starts passed after one test change (below) |
| 286 installer floppy on a blank 21,411,840-byte disk | installed disk SHA-256 equals the manifest's; the blank input unchanged |
| Selected disk, both targets, three repeats each | Open and Close returned; repeated identically |

The eight authored cases are Open, Close, Open again and Close again; an Open with
a nil buffer and a Close; an Open of an empty data fork; a second Open while the
slot is live; a buffer pointer outside RAM; write permission; Close of a
never-opened reference, of zero and of 99, then an Open, a wrong Close, the right
Close and a repeated Close; and a RAM routine that owns `_Close` for one call
before the saved entry closes for real. Each case records the status, `ioRefNum`,
D1 and A1 after each call and checks that the condition codes describe the result;
each refusing case checks that execution stops at the target terminal with the
caller's guard byte unchanged. Frozen suites ran against the new build with their
Windows hash pins and receipt writing replaced by a private harness that still
checks both twins, the sources against the tree and the disk hash. The cold cases of
`Test-DiskStartupBuild.py` ran through a private wrapper that replaces the build
step with the two existing twin builds and the emulator pin with the Linux BootHush,
and splits the cases over six processes (repeating the first case in each, because
the retry case compares against it). The banked-trap-set test is an existing file
that fails `-Werror=misleading-indentation` under this GCC; it was built without
that one diagnostic as `-Wno-error=` and is unchanged by this slice.

On the selected System Disk, the Mac target enters SysError at cycle 236,416,852,
returns at 236,418,568, reaches the Open at 236,421,822 and the Close at
272,114,384, and refuses the following trap at 272,117,004. The decoded trap word
of that next request, read three times, is `A722`; authored control disks that open
and close a file and then carry `A000`, `A002`, `A8FE`, `A912`, `A9A0`, `A722` and
no trap each reported exactly that word, or none. The 286 enters SysError at cycle
177,607,045, steps through the Open and Close at 177,609,501, 177,771,560,
177,910,897 and 178,073,092, and the dispatcher refuses the following service with
the terminal at 186,162,101 (a policy stop, not a named service). The documented
argument fields of the selected disk's calls were: a counted name "System", volume
reference 0, permission 1 and a non-nil `ioMisc` pointer into RAM. The disk's
SHA-256 was `1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647`
before and after, and the carrier copy was unchanged. Only documented argument
fields, trap words and our own service boundaries were observed, and no disk bytes
are recorded here. Authored disks are synthetic fixtures; neither result type
establishes physical behavior, complete ROM parity or boot acceptance.

Corrected during the work, not counted as qualification: the first Mac link failed
because a full directory entry in the slot overflowed the mount storage by 232
bytes (the slot now keeps four fields and re-derives a minimal entry on demand);
the installed 286 continuation suite listed `PBClose` as an unhandled trap and
failed on the first run, and `Test-PC286InitContinuation.py` now lists it with the
other native services; a parameter-block inspection after the Mac stop read the
stack (the next trap's frame overwrote it) and was discarded, with the Open and
Close order established by the ordered checkpoint sequence instead.

## Not run

The pinned Windows build and its qualification, `Test-ScreenSizeCaller.py` and
`Test-StartupSystemName.py` (both pin the earlier exact ROM and manifest),
`ChecksumRetry`, `ServiceLabels` and `Files`, the repository guard, CMake
registration of the new hosted tests, and Tilt's `test_*` scripts. Provided for the
Windows run:

```powershell
python -B scripts/Test-StartupDataFork.py --build $build --emulator $qualified --sequence-emulator $sequence --service-observer $observer --qualification-sha256 $digest --m68k-bin $m68k --output $datafork --disk $disk
python -B scripts/Test-PC286InitContinuation.py --kit $build --emulator $sequence --disk $disk --output $continuation
python -B scripts/Test-DiskStartupBuild.py --m68k-bin $m68k --tool-root $toolroot --assembler $assembler --emulator $qualified --output $generated
```

`$build` is a fresh `Test-DiskStartupBuild.py` output whose `report.json` digest is
`$digest`; the other variables are defined in the
[SetApplBase receipt](system-disk-set-appl-base-20261211.md). No new hosted
executable is needed for this slice. `provenance/sources.md` carries a SRC-0642
section.

| Artifact | SHA-256 |
| --- | --- |
| Mac ROM (Linux developer build) | `710d0ad3e6671e0da8d5a50dec224863fa25c48499f328a7bc2a8f4536875643` |
| 286 installer | `7462ee61772375d12ea346842d1c2bad18ce7eb846b9d24e6f271d93d52339d1` |
| Installed 286 disk | `70d8e72d2097b044ba1ef294762c0428ae2ecfeb9fd809b5cb4ab143fb2b97e9` |
| Manifest | `cad73efa0861ed752d24376ab0f3fc7f5029b4f59a530f12535cf002c24f9c67` |
| Authored plus selected-disk data-fork report | `f71d23c6155de829ade2880eeef30bb2afdd176a55455310b7449e3dc3c946c8` |
| 286 continuation report | `33577af26d38d089d6a710534b9f012a8a96610f839a083587f9fdd7ea94cd11` |

## Limits and next blocker

The next implementation blocker is the request that follows: `A722`, a NewHandle
with the system-heap and clear flags. After the Memory Manager calls, the selected
disk's startup loads further resources, then launches the Finder, which needs the
Segment Loader and the managers the startup depends on: QuickDraw drawing, Window,
Menu, Event, Dialog, Control, TextEdit and Desk. Reads of the data fork (there is no
read service yet), writes and persistence, System/Finder startup, full original-ROM
and native-286 parity, human provenance review (including the File Manager pages in
SRC-0642) and physical qualification remain open. Drawing text additionally needs a
Font Manager and an original or mounted-medium font interpretation that the project
lists as not yet implemented ([parity record](original-rom-parity-20261119.md)). The
286 payload now has 714 bytes left under its 43,008-byte limit, so the next service
will need the installer layout reconsidered. x64 stays paused. Claude (Sonnet 5.5)
did the work directly; effort was not metered apart from tool waits. Existing
unrelated checkout edits are preserved.
