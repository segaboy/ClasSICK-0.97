<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# System Disk startup past LoadSeg to the Event Manager, on the Macintosh 128K (Linux developer build)

On December 14, a Linux developer build of the Mac startup ROM moved the startup heap (SPEC-0179, decision H1) and implemented
`_SetApplLimit` (`A02D`), `_DisposHandle` of NIL (`A023`), `_TEInit` (`A9CC`), `_InitDialogs` (`A97B`), `_InitAllPacks` (`A9E6`),
`_GetCursor` (`A9B9`) and `_SetCursor` (`A851`) (SPEC-0180 to SPEC-0186). Under a Linux BootHush the selected System Disk's Finder now loads
segments 2 and 3 through `_LoadSeg`, gets through those services and `_ShowCursor`, and then calls `_EventAvail` (`A971`), which is not
served, so the profile stops there. **Nothing has booted:** there is no event source, menu, text, Finder window or visible cursor. These
are developer-build results: the pinned Windows qualification has not been run, and the 286 serves none of these calls.

## What changed

| Item | Effect |
| --- | --- |
| Heap placement (SPEC-0179, H1) | system zone `$4000` to `$7600`, application zone `$A000` to `$1A700`; `_SetApplBase` starts at or above `$A000` are refused |
| `_SetApplLimit` | after `_Launch`: stores the limit in `ApplLimit`, lowers it to `CurStackBase` minus 8 KB when higher, refuses an odd limit or one below the allocator's cursor |
| `_DisposHandle` | a NIL handle gives -109 in `MemErr` and `D0`; any other handle is refused |
| `_TEInit`, `_InitDialogs`, `_InitAllPacks` | an empty handle in `TEScrpHandle`; the resume procedure in `ResumeProc`; no effect |
| `_GetCursor`, `_SetCursor` | `_GetResource` of type `CURS`; the 68-byte record copied to `TheCrsr`, nothing drawn |
| Stack accounting (SPEC-0187) | only linked functions count against the 5,120-byte reservation: 4,516 in the ROM, 4,944 in the resource-map probe build (before: 5,116 and 5,188) |

## What stopped the Finder: the Event Manager

(Superseded: the [next slice](system-disk-text-frontier-20261214.md) serves a null event and stops at the first text request.)

The selected disk's request order after `_LoadSeg` is `_GetResource`, `_SetApplLimit`, `_NewHandle` with a negative size (memFullErr),
`_DisposHandle` of NIL, `_TEInit`, `_InitDialogs` with a NIL resume procedure, `_InitAllPacks`, `_GetCursor` of ID 4, `_SetCursor`,
`_ShowCursor` and `_EventAvail` with the everyEvent mask (`$FFFF`). Serving it needs an event queue, a time source (`Ticks`), a mouse
and a keyboard, which BootHush can feed through scheduled guest input, and then a visible cursor. A null event for an empty queue is
the least a first slice must return; what the Finder does with it is not yet known.

Beyond the event loop the Finder will need `_InitMenus`, the Menu Manager, window drawing and text. Text needs font and glyph data
that the owner has not approved (decision W1 covers only the placeholder desktop), so the work will stop there for an owner decision.

## Verification (Linux developer build; not the pinned Windows qualification)

| Check actually executed | Result |
| --- | --- |
| Hosted tests, strict flags: `startup-heap`, `startup-zone`, `startup-resource-map` (2,155), `startup-scrap`, `startup-window` (143), `startup-quickdraw` (96), `startup-segment` (69), `startup-globals`, `startup-get-resource-core` (806); banked services | all pass |
| Authored Mac-only services (TEST-0268): 9 cases | all pass; four deliberate defects each caught |
| Authored launch suite: 29 cases on the Mac and on the 286 (four new: `appl-limit`, `appl-limit-odd`, `appl-limit-low`, `get-cursor`) | all pass |
| Authored suites for NewHandle (4), RDrvr install (3), authored GetResource (9), fonts (10), ReleaseResource (4), DetachResource (5), CompactMem (4), InitApplZone (4), GetFileInfo (9), data fork (8) | all pass on both targets |
| Frozen suites: `Test-StartupResourceMap`, `Test-StartupServiceBoundary`, `Test-StartupInitResources`, `Test-StartupForkReference`, `Test-StartupSetApplBase`, `Test-PC286InitContinuation` (with the disk) | all pass on twin builds |
| Disk-startup build shards (six) | all "generated-controls-pass" |
| Blank-disk install on the final build | the blank image unchanged; installed image `ee5fd4a7c7da1a8552fd6bff90cd0cac3dd186bcf8e3ab96e59f1f0e0b479d4e` equals the manifest |
| Selected disk, Mac | stops at `_EventAvail` after 1,479,112,436 cycles; the disk's hash is unchanged |
| Pinned Windows build and qualification, `Test-Repository.ps1`, `Test-ScreenSizeCaller`, `Test-StartupSystemName`, `Test-StartupLaunch.py` and `Test-StartupMacServices.py` through their own command lines, CMake registration of the new hosted tests and cases | **not run** |

## Identities

* Source: ClasSICK-0.97 branch `claude/init-fonts` at `ee95197` plus uncommitted work; boothush branch `claude/linux-build` at `57c5e40`.
  Linux BootHush SHA-256 `d347b43a94d51e1b3f317b764d7ffca6b19470ebfd335f3810667e8acfe7d426`.
* Mac ROM `disk-startup-mac128k.rom` SHA-256 `33b96d8dcddbfc29d0c40b00471b0354f04750053379c14b27f0507785a21c01` (31,600 bytes used);
  286 installer `15280a74eb7d1515d0b453dcf66826f6679e57a7b7be97a55ed43941bd640155` (payload 46,426 bytes, BSS 11,153); two builds from the same
  tree were byte-identical.
* m68k GCC 11.4.0 (Ubuntu 22.04 cross toolchain), Open Watcom snapshot for the 286, hosted GCC 11.4.0: not the pinned toolchains.
* Selected disk (read-only, a private runtime input): SHA-256 `1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647`, checked
  before and after.

## Limits

The ROM, the 286 installer and the frozen suites' pinned digests change and must be requalified on Windows; the pinned `Test-Screen*` and
`Test-StartupSystemName` hashes change with them. Nothing here is a Finder or System boot. The selected disk was observed only through
trap words, register values, stack arguments, name strings and this project's own service state.
