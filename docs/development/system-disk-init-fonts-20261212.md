<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# System Disk InitFonts on Macintosh 128K and installed 286 (Linux developer build)

On December 12, a Linux developer build of both targets answered InitFonts
($A8FE) by loading the system font resource from the mounted System Disk, and
returned. Under a Linux BootHush, the selected System Disk's InitFonts call
returned on both targets, and the next request on the Mac target is SysError
($A9C9), which is not yet implemented. These are developer-build results: the
pinned Windows qualification suites for this slice have not been run, and Finder
and the System desktop have not booted. No caller or runtime was patched to make
the selected-disk trials proceed.

## Implemented scope

SPEC-0158 / SRC-0640 / IMPL-0189 / TEST-0251. InitFonts is a procedure with no
arguments and no result. It reads 'FONT' ID 12 (family 0 at size 12, by the
published ID rule) through the same lookup, placement and publication as
GetResource (SPEC-0157), then returns with every register and the stack
unchanged. It interprets nothing in the font and draws nothing; the repository
carries no font data, and the payload comes from the mounted medium.

| Situation | Effect | ResErr | Heap and map |
| --- | --- | --- | --- |
| 'FONT' 12 present, first call | returns after loading | unchanged | one block (master pointer plus payload), record handle set, cursor advanced once |
| Already resident (repeat call, or loaded earlier by GetResource) | returns | unchanged | no read, no allocation |
| 'FONT' 12 absent, or not enough heap | terminal stop; nothing published | unchanged | unchanged |
| Malformed map, payload read failure, preload/indirect attribute, corrupt handle, call before InitResources | terminal stop; nothing published | unchanged | unchanged |

The sysHeap attribute ($40) selects the system zone; otherwise the current zone.
The Mac ROM publishes a native entry at trap slot $0fe through a stub that mirrors
the GetResource stub. The installed 286 publishes native token $40002e with an
authored A8FE/RTS thunk; the banked dispatcher gained a no-argument callback, and
since a RAM patch for a no-argument procedure cannot pop its own return address,
a patch that does so is refused with state unchanged. RAM patches keep
precedence and the saved original stays callable. GetResource's Mac and 286 code
was refactored so both services share one load path; its observable behavior is
unchanged (see the regression results below).

Open decisions, with the encoded defaults: D1 uses the published ID rule (family
x 128 + size) and the system font as family 0 at size 12; D2 does not read or write
the system-font low-memory variables because no published address was confirmed;
D3 leaves ResErr alone; D4 stops when the font is absent or the heap is full,
because the procedure has no way to report failure; D5 preserves D0-D1, A0-A1, SR
and the stack. The Font Manager sources are in SRC-0640; a human provenance
reviewer must still confirm their pages.

## Verification

Everything below ran under a Linux BootHush (`d347b43a94d51e1b3f317b764d7ffca6b19470ebfd335f3810667e8acfe7d426`,
built from the Linux port committed locally as BootHush `c871714` on
`claude/linux-build`) on ClasSICK `191afde` plus this slice's uncommitted changes
(branch `claude/init-fonts`). The toolchain is the private Linux developer
wrapper described in the [GetResource receipt](system-disk-get-resource-20261211.md):
Ubuntu GCC 11.4 with GNU binutils 2.46 for m68k-unknown-elf, and the Open Watcom
snapshot of 2026-10-01. This is not the qualified toolchain. Two independent
builds produced byte-identical ROM, installer, installed disk and manifest.

| Check actually executed | Result |
| --- | --- |
| Hosted banked dispatcher test for InitFonts (`tests/banked-init-fonts.c`), ASan/UBSan, `-Wall -Wextra -Werror -Wconversion -Wsign-conversion` | 214 checks passed |
| Existing hosted tests on the changed dispatcher: GetResource lean core, GetResource dispatcher, banked-services, banked-trap-set | 781, 183, 619,707 and 701,974 checks passed |
| 22 PC sources under Open Watcom `-we`; 286 link | clean; payload 41,324 of 43,008 bytes |
| Mac ROM, repo layout and stack checks | 17,488 of 65,536 bytes |
| New authored InitFonts suite, both targets | 10 cases each pass; guest-visible state, including the four registers across each call, byte-identical across targets |
| GetResource authored suite after the shared-code refactor | 9 cases each pass on both targets, state byte-identical |
| InitResources regression | 24 authored cold boots and 6 selected-disk trials passed |
| Resource-fork reference regression | 18 paired cold boots passed |
| SetApplBase regression | 20 paired boots passed |
| Resource-map regression | paired trials passed |
| Screen-size regression with the selected disk | passed |
| Service-boundary suite with the selected disk | passed (bounded observation) |
| 286 installer floppy on a blank 21,411,840-byte disk | installed disk SHA-256 equals the manifest's; the blank input unchanged |
| Installed 286 continuation classifier (updated here) | authored controls, both authored returns and three selected-disk cold starts passed |
| Selected disk, both targets, three repeats each | InitFonts returned; repeated identically |

The ten authored cases are a RAM routine that owns the trap (nothing loads),
present in the system heap, present in the application heap, a RAM-patched first
call followed by a call through the saved native entry, absent, no memory, late
read error, malformed length, corrupt handle and call before InitResources. Each
returning case also checks that ResErr stays at its earlier -192 after a miss and
that the registers D0, D1, A0 and A1 come back as the sentinels the caller loaded.
The late-read case places the map in the second allocation block so a fault on the
payload-only sector can surface only after InitResources succeeds. Frozen suites
ran against the new build with their Windows hash pins and receipt writing
replaced by a private harness that still checks both twins, the sources against
the tree and the disk hash.

The installed-286 continuation test changed because InitFonts is now native: it
no longer expects InitFonts as the first refused service. Its authored return
now makes an InitWindows ($A912) call after InitResources, which is classified by
name, and a second authored return puts InitFonts in front of it on a map with no
'FONT' 12 and expects a policy stop that is not reported as a named service.

On the selected System Disk, the Mac target enters InitFonts at cycle 95,822,976,
returns at 236,413,444 and issues the next trap at 236,413,528, which the Mac
startup refuses at 236,414,152. The decoded trap word of that next request, read
three times, is `A9C9` (SysError); a set of authored control disks carrying
`A002`, `A9C9`, `A011`, `A057`, `A9A0` and no trap after InitFonts each reported
exactly that word, or none. The 286 enters InitFonts at cycle 163,361,529, reaches
the publish step at 176,728,133, and its dispatcher refuses the next service at
176,848,176 with the terminal at 177,345,356; SysError is not in the SPEC-0144
service catalog, so the 286 reports an unnamed unhandled trap. (The sequence
output labels the 286 publish step `init_fonts_publish_pc`; it is the shared
GetResource publish checkpoint.) Only documented argument fields, trap words and
our own service boundaries were observed; the disk's SHA-256 was
`1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647` before and
after, and no disk bytes are recorded here. Authored disks are synthetic
fixtures; neither result type establishes physical behavior, complete ROM parity
or boot acceptance.

Corrected during the work, not counted as qualification: a first authored
InitFonts caller did not fit in the two startup sectors until its recording code
was shared between calls; the dispatcher test's first version assumed a RAM patch
for a no-argument procedure could pop its own return address, which the active
window does not allow; the corrupt-handle expectation had to read back the handle
planted before the first request; the resource-probe build picked up stale headers
from an old scratch copy of the repository two directories above the build output,
so the frozen suites that build probes were run from a clean directory.

## Not run

The pinned Windows build and its qualification (`Test-DiskStartupBuild.py`, the
standard suite), `Test-ScreenSizeCaller.py` and `Test-StartupSystemName.py` (both
pin the earlier exact ROM and manifest), `ChecksumRetry`, `ServiceLabels` and
`Files` (no runnable entry point, or a harness tied to its own build), the
repository guard, CMake registration of the three new hosted tests, and Tilt's
`test_*` scripts. Provided for the Windows run:

```powershell
python -B scripts/Test-StartupInitFonts.py --build $build --emulator $qualified --sequence-emulator $sequence --service-observer $observer --qualification-sha256 $digest --m68k-bin $m68k --output $initfonts --disk $disk
python -B scripts/Test-PC286InitContinuation.py --kit $build --emulator $sequence --disk $disk --output $continuation
```

`$build` is a fresh `Test-DiskStartupBuild.py` output whose `report.json` digest is
`$digest`; the other variables are defined in the
[SetApplBase receipt](system-disk-set-appl-base-20261211.md). The CMake block of the
GetResource handoff gains one more executable for `tests/banked-init-fonts.c`,
registered exactly like `classick_banked_get_resource_tests`
(`tests/banked-init-fonts.c` plus `personality/system1/banked-services.c`, linked
with `classick_memory`, C11, the same warning flags, test name
`m68k.banked-init-fonts`). `provenance/sources.md` carries a SRC-0640 section.

| Artifact | SHA-256 |
| --- | --- |
| Mac ROM (Linux developer build) | `9431f9cbb764d2b161905c0590d2ad56e1cfbd14403934b8bde92dad082ebd6b` |
| 286 installer | `29ef3168fa4eebba54ed825e463d906ab0f2da2c41bea211f613e758603f3164` |
| Installed 286 disk | `1225e673d4df993929eeaccb7eecb327c5ccc5a0051d1015aa6dc3e29e6d79a6` |
| Manifest | `93ba91714c995b18f5e103a7fb2de703c9c3b82f394732e786949109dd4a1fbe` |
| Authored InitFonts report | `c1a81197a801c4d9ad70868a07f4fe333a9729768ec2a502368d4cf85117ac66` |
| Selected-disk trial report | `56982c9f4dc5c652f24ba576f973f66a8a7812bfcd3b7aac0b8bc025433412ea` |
| 286 continuation report | `1fbad616edf2f051c499f20e64e0af37f3e96ed33cfbbf0fa2d72940b2820c8f` |

## Private exploration beyond InitFonts

The earlier private scratch build (outside the repository, no result above depends
on it) logged the sequence after InitFonts on the selected disk: SysError ($A9C9)
with D0 = 40, which the published system-error table names as the "Welcome to
Macintosh" greeting, then `_Open` ($A000) of the file named "System" on volume 0
with read permission and no resource-fork flag, which the startup Open service
defers. The same scratch build found that the System resource map holds 'FONT' 12
(found, 2,940 bytes, system-heap attribute), which is what the repository build
now loads.

## Limits and next blocker

The next implementation blocker is SysError with the greeting code, then a
data-fork Open and reads of the System file, then the managers the startup depends
on: QuickDraw drawing, Window, Menu, Event, Dialog, Control, TextEdit and Desk,
and the Segment Loader. Drawing text additionally needs a Font Manager and an
original or mounted-medium font interpretation that the project lists as not yet
implemented ([parity record](original-rom-parity-20261119.md)). Writes and
persistence, System/Finder startup, full original-ROM and native-286 parity, human
provenance review (including the Font Manager pages in SRC-0640) and physical
qualification remain open. x64 stays paused. Claude (Sonnet 5.5) did the work
directly; effort was not metered apart from tool waits. Existing unrelated
checkout edits are preserved.
