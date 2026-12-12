<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# System Disk SysError greeting on Macintosh 128K and installed 286 (Linux developer build)

On December 12, a Linux developer build of both targets accepted the startup
SysError greeting ($A9C9 with code 40) and returned, drawing nothing. Under a
Linux BootHush the selected System Disk's SysError call returned on both targets.
The next request on the Mac target is a data-fork `_Open` ($A000) of the file
named "System", which the startup Open service defers and the profile then
refuses. These are developer-build results: the pinned Windows qualification
suites for this slice have not been run, and Finder and the System desktop have
not booted. No caller or runtime was patched to make the selected-disk trials
proceed.

## Implemented scope

SPEC-0159 / SRC-0641 / IMPL-0190 / TEST-0252. SysError is a procedure with one
Integer argument and no result. The profile reads the code from the low word of D0
and accepts exactly 40, the startup greeting. It then returns with every register
and the stack unchanged; it does not read the 'DSAT' alert table, does not draw or
make a sound and touches no medium or heap. The repository carries no alert table.

| Situation | Effect |
| --- | --- |
| Code 40 (D0 high word ignored), valid startup caller | returns; D0-D1, A0-A1, SR and stack as at the call; nothing else changes |
| Any other code, or a zero low word | terminal stop; guest state unchanged |
| Frame the profile cannot read, or a caller outside startup code | terminal stop |
| RAM patch owns the trap | the patch runs; a patch may still call the saved native entry |

The Mac ROM publishes a native entry at trap slot $1c9 through a stub that mirrors
the earlier stubs and also passes D0. The installed 286 publishes native token
$400032 with an authored A9C9/RTS thunk; the banked dispatcher gained a SysError
callback and allows a token call to read its return slot.

Open decisions, with the encoded defaults: S1 accepts and records the greeting but
draws nothing (a labelled scope boundary: the disk's visible startup greeting is
absent until QuickDraw drawing exists); S2 takes the code from the low word of D0,
which the later startup observation supports but the published sources do not
confirm for the original ROM; S3 stops on every other code; S4 preserves all
registers. The sources are in SRC-0641; a human provenance reviewer must still
confirm their pages.

## Verification

Everything below ran under a Linux BootHush (`d347b43a94d51e1b3f317b764d7ffca6b19470ebfd335f3810667e8acfe7d426`,
the Linux port committed locally as BootHush `c871714` on `claude/linux-build`)
on ClasSICK `191afde` plus this and the preceding InitFonts slice's uncommitted
changes (branch `claude/init-fonts`). The toolchain is the private Linux developer
wrapper described in the [GetResource receipt](system-disk-get-resource-20261211.md):
Ubuntu GCC 11.4 with GNU binutils 2.46 for m68k-unknown-elf and the Open Watcom
snapshot of 2026-10-01. This is not the qualified toolchain. Two independent builds
produced byte-identical ROM, installer, installed disk and manifest.

| Check actually executed | Result |
| --- | --- |
| Hosted banked dispatcher test for SysError (`tests/banked-sys-error.c`), ASan/UBSan, `-Wall -Wextra -Werror -Wconversion -Wsign-conversion` | 212 checks passed |
| Hosted tests on the changed dispatcher: InitFonts, GetResource, banked-services, banked-trap-set | 214, 183, 619,707 and 701,974 checks passed (see note below on trap-set) |
| 286 build; PC sources under Open Watcom `-we`; link | clean; payload 41,838 of 43,008 bytes |
| Mac ROM, repo layout and stack checks | 17,688 of 65,536 bytes |
| New authored SysError suite, both targets | 6 cases each pass; guest-visible state byte-identical across targets |
| InitFonts authored suite on the SysError build | 10 cases pass on both targets |
| GetResource authored suite on the SysError build | 9 cases pass on both targets |
| InitResources regression | 24 authored cold boots and 6 selected-disk trials passed |
| Resource-fork reference regression | 18 paired cold boots passed |
| SetApplBase regression | 20 paired boots passed |
| Resource-map regression | paired trials passed |
| Screen-size regression with the selected disk | passed |
| Service-boundary suite with the selected disk | passed (bounded observation) |
| Installed 286 continuation classifier, unchanged from the InitFonts slice | authored controls and three selected-disk cold starts passed |
| 286 installer floppy on a blank 21,411,840-byte disk | installed disk SHA-256 equals the manifest's; the blank input unchanged |
| Selected disk, both targets, three repeats each | SysError returned; repeated identically |

The six authored cases are the greeting called twice (the second with a nonzero
high word in D0), another code, a zero low word, a RAM routine that owns the trap
and returns, a RAM-patched first call followed by the greeting through the saved
entry, and a patch followed by a refused code. Each returning case checks that
D0, D1, A0, A1 and the stack pointer come back as the sentinels the caller loaded;
each refusing case checks that execution stops at the target terminal with the
caller's guard byte unchanged. Frozen suites ran against the new build with their
Windows hash pins and receipt writing replaced by a private harness that still
checks both twins, the sources against the tree and the disk hash. The
banked-trap-set test is an existing file that fails `-Werror=misleading-indentation`
under this GCC; it was built without that one diagnostic as `-Wno-error=` and is
unchanged by this slice.

On the selected System Disk, the Mac target enters SysError at cycle 236,416,418,
returns at 236,418,134 and issues the next trap at 236,418,400, which the Mac
startup refuses at 269,682,052. The decoded trap word of that next request, read
three times, is `A000` (`_Open`); authored control disks carrying `A000`, `A002`,
`A8FE`, `A912`, `A9A0` and no trap after SysError each reported exactly that word,
or none. The 286 enters SysError at cycle 177,532,527, reaches its next step at
177,534,983 and again at 177,697,042, and the dispatcher refuses the following
service with the terminal at 184,464,320 (a policy stop, not a named service). The
disk's SHA-256 was `1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647`
before and after, and the carrier copy was unchanged. Only documented argument
fields, trap words and our own service boundaries were observed, and no disk bytes
are recorded here. Authored disks are synthetic fixtures; neither result type
establishes physical behavior, complete ROM parity or boot acceptance.

Corrected during the work, not counted as qualification: a hosted test first
referenced constants from the InitFonts test that this service does not have; the
chain-patch bytes in that test carried the InitFonts token; a duplicate local
label in the authored caller source; and an earlier InitFonts run's lesson that
probe-building suites must run from a clean output directory was applied again.

## Not run

The pinned Windows build and its qualification, `Test-ScreenSizeCaller.py` and
`Test-StartupSystemName.py` (both pin the earlier exact ROM and manifest),
`ChecksumRetry`, `ServiceLabels` and `Files`, the repository guard, CMake
registration of the new hosted tests, and Tilt's `test_*` scripts. Provided for the
Windows run:

```powershell
python -B scripts/Test-StartupSysError.py --build $build --emulator $qualified --sequence-emulator $sequence --service-observer $observer --qualification-sha256 $digest --m68k-bin $m68k --output $syserror --disk $disk
python -B scripts/Test-PC286InitContinuation.py --kit $build --emulator $sequence --disk $disk --output $continuation
```

`$build` is a fresh `Test-DiskStartupBuild.py` output whose `report.json` digest is
`$digest`; the other variables are defined in the
[SetApplBase receipt](system-disk-set-appl-base-20261211.md). The CMake block gains
one more executable for `tests/banked-sys-error.c` (test name
`m68k.banked-sys-error`), registered like `classick_banked_get_resource_tests`.
`provenance/sources.md` carries a SRC-0641 section.

| Artifact | SHA-256 |
| --- | --- |
| Mac ROM (Linux developer build) | `ffc81e5611c0e60c68312db4c085266f5354259f55d7cc2111e8956810bbbc7c` |
| 286 installer | `901f653c3f915b718504f705ae737b3a8b7bede949b2916f8c8a849a3daeb3e8` |
| Installed 286 disk | `ba41d7a7efc850b115560ffb2d5896f62f870aac21391394e660c11ed3741996` |
| Manifest | `84983941ee30518a093bc3ca0d6788ae2ca75a0ce39b0084118e3db4483234ff` |
| Authored plus selected-disk SysError report | `a9548f50e6f205748b6dfccf200de2ffdfd602f7f2ee7fb339666307912b6d3a` |
| 286 continuation report | `bf519a230f36e636783c53cdb94f762aa5ac8c2770093451ea8add2621b6daaa` |

## Limits and next blocker

The next implementation blocker is the data-fork open of the System file and reads
of it, then the managers the startup depends on: QuickDraw drawing, Window, Menu,
Event, Dialog, Control, TextEdit and Desk, and the Segment Loader. Drawing the
greeting and text additionally needs a Font Manager and an original or
mounted-medium font interpretation that the project lists as not yet implemented
([parity record](original-rom-parity-20261119.md)). Writes and persistence,
System/Finder startup, full original-ROM and native-286 parity, human provenance
review (including the System Error Handler pages in SRC-0641) and physical
qualification remain open. x64 stays paused. Claude (Sonnet 5.5) did the work
directly; effort was not metered apart from tool waits. Existing unrelated
checkout edits are preserved.
