<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# System Disk InitGraf and the second InitFonts on the Macintosh 128K (Linux developer build)

On December 13, a Linux developer build of the Mac startup ROM implemented `_InitGraf` (`A86E`, SPEC-0172)
and let `_InitFonts` (`A8FE`) run while the application's resource map is on top of the System map (SPEC-0173).
Under a Linux BootHush the selected System Disk's Finder now gets past `_InitGraf` and a second `_InitFonts`;
its next request is `_InitWindows` (`A912`), which the profile does not serve, so the Mac stops there.
**Nothing has booted:** no window, menu, cursor or desktop exists, and what remains is the Window, Menu, Event,
Dialog and Control Managers, text drawing and the assets behind them, which is a very large job. These are
developer-build results: the pinned Windows qualification has not been run, and the 286 serves neither call
(it refuses `_Launch` as before). Results here say "with original placeholder patterns and cursor" (SPEC-0172 Q1)
and "with a bump allocator", and the earlier slices' qualifiers still apply.

## Implemented scope

SPEC-0172 / SPEC-0173, SRC-0654, IMPL-0204, TEST-0266.

| Situation | Effect |
| --- | --- |
| `_InitGraf` by a launched application, A5 equal to `CurrentA5`, an even pointer inside the A5 world | the published QuickDraw globals are written below the pointer (130 bytes), the pointer is stored at A5, nothing is drawn, every register and the stack are preserved apart from the argument bytes |
| `_InitGraf` before `_Launch`, with another A5, an out-of-world pointer, a span touching the call's frame | refused through the existing stop, no guest change |
| `_InitFonts` after `_Launch`, the application's map on top and holding no `'FONT'` 12 | as SPEC-0158 against the System map: nothing read or changed when the font is resident, otherwise it is loaded |
| `_InitFonts` with a `'FONT'` 12 in the application's map, or any other chain | refused through the existing stop, no guest change |

Decisions Q1 to Q4 (SPEC-0172) and N1 to N3 (SPEC-0173) are open. **Q1 needs attention first**: the patterns and
the arrow are original placeholders, and the owner's approval covers only those kinds of assets, not font or
glyph data.

## Verification (Linux developer build; not the pinned Windows qualification)

| Check actually executed | Result |
| --- | --- |
| `tests/startup-quickdraw.c`, strict flags, ASan and UBSan (GCC 11.4, Linux) | 96 checks passed |
| Thirteen deliberate defects in the core (scratch copies) | each caught |
| Authored suite (`Test-StartupLaunch` functions through a private runner), nine cases on the Mac and on the 286: `launch-finder`, `file-absent`, `parameter-word`, `load-segment`, `load-segment-absent`, `init-graf`, `init-graf-bad`, `init-fonts-absent`, `init-fonts-app` | Mac: every transcript and memory range matches the hand-derived values (130-byte globals, the cell at A5, the font block, registers, SP); the negatives stop at the refusal. 286: all stop at POST `$D2` with the guard intact (at the refused `_Launch`) |
| Fifteen deliberately wrong expectations, and a defect that makes the application-map test always true | each caught (the second by `init-fonts-app`) |
| Earlier hosted suite `startup-launch-core` after the `launch_view` change below | 656 checks passed |
| Earlier authored suites on both targets (SysError, GetResource, InitFonts, data fork, NewHandle, InitApplZone, A04F, ReleaseResource, DetachResource, CompactMem, GetFileInfo) and the frozen suites (InitResources, ForkReference, ResourceMap, ServiceBoundary, SetApplBase, PC286InitContinuation, six `run_dsb` shards, blank-disk install) | all pass, twin builds identical |
| Selected disk, Mac, ordered checkpoints through `_Launch`, `_FlushEvents`, `_InitGraf`, the second `_InitFonts` and the stop; two cold runs | identical: `_Launch` at cycle 359,202,476, `_FlushEvents` 737,386,960, `A86E` 737,387,176, `_InitGraf` served at 737,390,290, `A8FE` 737,396,724, then the stop at 739,690,442 at the request `A912` (`_InitWindows`) |
| Selected disk hash before and after | `1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647`, unchanged |
| Pinned Windows build and qualification, `Test-Repository.ps1`, `Test-ScreenSizeCaller`, `Test-StartupSystemName`, CMake registration of the new hosted test and the new cases | **not run** |

## Identities

* Source: ClasSICK-0.97 branch `claude/init-fonts` at `ee95197` plus uncommitted work; boothush branch
  `claude/linux-build` at `57c5e40`. Linux BootHush SHA-256 `d347b43a94d51e1b3f317b764d7ffca6b19470ebfd335f3810667e8acfe7d426`.
* Mac ROM `disk-startup-mac128k.rom` SHA-256 `0713d81bb4777fcfbdee090351aebdc4e870c5def730710464efd978aaf461a1`
  (27,864 bytes used; 26,696 before this slice); 286 installer `fa463044e618f3f394c098a863b3d8885f0f945d43aa8cbb95d19c0efbfa2805`
  (payload 46,430 bytes, unchanged); two builds from the same tree were identical.
* m68k GCC 11.4.0 (Ubuntu 22.04 cross toolchain), Open Watcom snapshot for the 286, hosted GCC 11.4.0. These are not the
  pinned toolchains. The startup C stack bound (5,120 bytes for the sum of all frames) has 100 bytes to spare in this build and 28 in
  the resource-probe build; two scratch objects (the InitGraf input and the unused locate plan) sit in the resource
  work section and `startup-launch.c` now passes a small `launch_view` (guest base and the protected spans) to its memory
  helpers instead of a copy of the whole input, which cut `_LoadSeg`'s frame from 256 to 172 bytes. The next service that
  adds a C frame must shrink another or the bound must be revisited.
* What was observed on the selected disk: only the request order, trap words, the documented arguments of the calls
  and the Finder's own memory-mapped low-memory and A5 values; no resource or code bytes were read beyond the four
  disclosed in SRC-0651.

## Limits and next step

The Finder stops at `_InitWindows`. That call creates the Window Manager's port and window list, paints the desktop and
the menu bar and shapes the screen's corners, so it needs drawing primitives and an owner decision on the assets it
draws (the desktop pattern, the corner shapes, the menu bar's look), after which `_InitMenus`, `_TEInit`,
`_InitDialogs` and the event calls follow. Text needs font and glyph data, which no approval covers. Independent of
that, `_UnloadSeg`, `_ExitToShell`, a resource search chain for the application's map in `_GetResource`,
`_ReleaseResource` and `_DetachResource`, and an event source remain.
