<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# System Disk startup to the first text request on the Macintosh 128K (Linux developer build)

On December 14, a Linux developer build of the Mac startup ROM implemented the Event Manager's null event (`_GetNextEvent` `A970`, `_EventAvail`
`A971`, SPEC-0188), `_GetWMgrPort` (`A910`, SPEC-0189), `_OpenPort`, `_SetPort` and `_GetPort` (`A86F`, `A873`, `A874`, SPEC-0190), `_NewRgn`,
`_RectRgn` and `_SetRectRgn` (`A8D8`, `A8DF`, `A8DE`, SPEC-0191) and the four text-setting calls `_TextFont`, `_TextFace`, `_TextMode` and `_TextSize`
(`A887` to `A88A`, SPEC-0192). Under a Linux BootHush the selected System Disk's Finder now gets through all of them and then calls `_CharWidth`
(`A88D`) with the character `$0020`, which needs the metrics of the current font. **Nothing has booted:** there is no clock, mouse or keyboard, no
menu, no text and no Finder window. These are developer-build results: the pinned Windows qualification has not been run, and the 286 serves none of
these calls.

## Implemented scope

| Call | Effect |
| --- | --- |
| `_GetNextEvent`, `_EventAvail` | FALSE and a null event: `when` the long at `Ticks`, `where` the long at `Mouse`, modifiers button-up; no event source exists, so `Ticks` never advances |
| `_GetWMgrPort` | the long at `WMgrPort` through the variable; refused before `_InitWindows` |
| `_OpenPort`, `_SetPort`, `_GetPort` | a 108-byte port from the InitPort table with two 14-byte region blocks from the current zone; thePort follows |
| `_NewRgn`, `_RectRgn`, `_SetRectRgn` | ten-byte rectangular regions only; an empty rectangle makes the empty region |
| `_TextFont`, `_TextFace`, `_TextMode`, `_TextSize` | one field of the current port each; nothing is drawn |

## What stops the Finder: text (decision T1)

The request is `_CharWidth` of the space character in the font the Finder just selected with `_TextFont` 3. Answering it, and everything after it (the menu
bar's titles, window titles, file names, `_GetFontInfo`, `_StringWidth`, `_DrawString`), needs a font: the character widths, the heights and the glyph
images of a `FONT` resource. Decision W1 covers original placeholder shapes for the desktop, not text, font or glyph data, so the profile stops here.
Owner decision **T1**, options:

* **A** - read the `FONT` resources of the selected disk's own System file at run time (the disk is the owner's private input and nothing is copied into the repository); the code follows the published bitmap-font record, so no font byte enters the repository and no Apple code is used.
* **B** - original placeholder metrics and glyph shapes authored for this project (a labelled fixed-width stand-in); the Finder would draw placeholder text.
* **C** - neither: the profile stays at this stop.

The Event Manager null event also leaves a second owner decision open: the clock, the vertical-retrace interrupt (decision S5: `_Launch` hands the application
SR `$2700` under SPEC-0034, so no interrupt can arrive until something unmasks it) and the mouse and keyboard need BootHush's scheduled guest input.

## Finding: the stack-sum bound was exhausted (decision S4, resolved by the call-graph depth bound)

The linked-function sum of SPEC-0187 was **5,112 of 5,120 bytes** with these services, so the next Mac service would have broken the build, although the
services are never on one call chain. It already broke the **frozen ResourceMap suite**: its test-only probe build links two more functions
(`cs_startup_resource_map_open`, a 356-byte frame holding a copy of a directory entry, and `cs_mac_map_probe_read`, 72) and summed to **5,540**, so
`Build-DiskStartup.py` stopped with "C frames exceed startup stack reservation". I did not loosen the check, and I asked the owner (S4):

* **A** - a call-graph depth bound in `Build-DiskStartup.py`, checked per assembly entry against the stack it runs on, with a reviewed callback-target table (the principled check).
* **B** - make room: move the mount work area and the private stack (a layout change, SPEC-0179 again) so both budgets grow.
* **C** - shrink the two large frames: `find_matching` (384, a whole directory entry on the stack) and `cs_launch_prepare` (392); each is shared code with hosted tests.

**The owner chose A.** SPEC-0187 now states the rule (per-entry depth against the stack the entry runs on: service 1,002 bytes, reset 5,120, probe 3,072, guest stack
reported only; unresolved register calls and cycles fail the build). The new check found a genuine overflow that the sum could not see: `_Launch` needed 1,292 bytes on the
1,002-byte service stack, so about 290 bytes ran into the idle mount staging buffer below it, because `cs_launch_prepare` (392 bytes of locals) was live under the directory
search. Splitting that function (a 24-byte map header while the search runs; the checks and span helpers are leaves before it; the large frame starts after it) brings `_Launch` to **984
bytes** and `cs_mac_init_resources` is 952. The margins are 18 and 50 bytes. The 286 installer is unchanged (the split is Mac-only code).

## Verification (Linux developer build; not the pinned Windows qualification)

| Check actually executed | Result |
| --- | --- |
| Authored Mac-only services (TEST-0269): 16 cases | all pass; a changed modifiers value is caught |
| Authored launch suite: 35 cases on the Mac and on the 286 (six new) | all pass; a changed text size is caught |
| Hosted `startup-quickdraw` (130 checks), banked services, startup heap, resource map (2,155), get-resource core (806), get-file-info core (55) | all pass |
| Authored suites for NewHandle (4), InitApplZone (4), RDrvr install (3), authored (9), fonts (10), ReleaseResource (4), DetachResource (5), CompactMem (4), GetFileInfo (9), data fork (8), SysError (6), on the final ROM | all pass on both targets |
| Frozen suites on twin builds of the final ROM: ServiceBoundary, InitResources (24 cold boots), ForkReference (18), SetApplBase (20), PC286InitContinuation, the six build shards | all pass |
| Frozen **ResourceMap** suite on the final ROM | passes (its probe build runs on its own 3 KiB stack, which the depth bound checks); it failed before the depth bound |
| Blank-disk 286 install | installed image matches the manifest |
| Hosted `startup-launch-core` (656 checks; an untracked file whose old-layout addresses I translated to the SPEC-0179 layout, and whose "world that cannot fit" case now needs 0xF000 bytes of globals because the application zone is larger) | pass |
| Hosted `startup-window` (143), `startup-zone`, `startup-scrap`, `startup-segment` (69), `startup-quickdraw` (130) | all pass |
| Selected disk, Mac | stops at `_CharWidth` after about 1,481,251,422 cycles; the disk's hash is unchanged |
| Pinned Windows build and qualification, `Test-Repository.ps1`, `Test-ScreenSizeCaller`, `Test-StartupSystemName`, `Test-StartupLaunch.py` and `Test-StartupMacServices.py` through their own command lines, CMake registration | **not run** |

## Identities

* Source: ClasSICK-0.97 branch `claude/init-fonts` at `ee95197` plus uncommitted work; boothush branch `claude/linux-build` at `57c5e40`. Linux BootHush
  SHA-256 `d347b43a94d51e1b3f317b764d7ffca6b19470ebfd335f3810667e8acfe7d426`.
* Mac ROM `disk-startup-mac128k.rom` SHA-256 `c6b2f3f8ed03ff37ad274d873e4362909efbde2612b2acd95694ce8651957faf` (36,172 bytes used; the first slice of this receipt measured
  `9a17bda5...` with the frame-sum check); 286 installer `15280a74eb7d1515d0b453dcf66826f6679e57a7b7be97a55ed43941bd640155` (unchanged); `_Launch` depth 984 of 1,002.
* m68k GCC 11.4.0 (Ubuntu 22.04 cross toolchain), Open Watcom snapshot for the 286, hosted GCC 11.4.0: not the pinned toolchains.
* Selected disk (read-only, a private runtime input): SHA-256 `1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647`, checked before and after.

## Limits

Nothing here is a Finder or System boot. The ROM's and the frozen suites' pinned digests change and must be requalified on Windows. The selected disk was
observed only through trap words, register values, stack arguments and this project's own service state. The earlier receipt
([the first Event Manager frontier](system-disk-event-frontier-20261214.md)) describes the stop at `_EventAvail`, which this slice served.
