<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# System Disk InitWindows, MoreMasters, the Scrap Manager and the first LoadSeg on the Macintosh 128K (Linux developer build)

On December 13, a Linux developer build of the Mac startup ROM implemented `_InitWindows` (`A912`, SPEC-0174), `_MoreMasters`
(`A036`, SPEC-0175), the zone records they read (SPEC-0176), the application-map-first `_GetResource` (SPEC-0177) and
`_ZeroScrap` / `_InfoScrap` (`A9FC` / `A9F9`, SPEC-0178). Under a Linux BootHush the selected System Disk's Finder now
gets through `_InitWindows`, six `_MoreMasters`, `_ZeroScrap`, `_GetResource` and `_InfoScrap`, and then calls `_LoadSeg` for
segment 2, which the profile refuses **for lack of memory**: segment 2's code is 32,384 bytes and the application zone
of SPEC-0146 has 19,544 free. **Nothing has booted:** there is no menu, event loop, cursor, text or Finder window, and the desktop
is a placeholder (SPEC-0174 W1). These are developer-build results: the pinned Windows qualification has not been run, and the 286
serves none of these calls (it refuses `_Launch` as before).

## Implemented scope

SPEC-0174 to SPEC-0178, SRC-0655, IMPL-0205, TEST-0267.

| Call | Effect |
| --- | --- |
| `_InitWindows` | the Window Manager port, three region handles (150 bytes from the system zone), five globals and `MBarHeight`, and a placeholder desktop (gray pattern, rounded corners, plain 20-pixel bar) drawn on the screen; refused with no guest change before `_InitGraf`, twice, or when memory is short |
| `_MoreMasters` | takes `moreMast * 4` bytes from the current zone; `D0` and `MemErr` carry the result; `memFullErr` changes nothing else |
| zone records | 54 bytes at each zone's band: `bkLim` and `moreMast` only |
| `_GetResource` after `_Launch` | the application's map first, then the System map; `sysHeap` resources go to the system zone; an absent resource gives NIL and -192 |
| `_ZeroScrap`, `_InfoScrap` | the scrap record at `$960`, seeded uninitialized (-1); created in memory from a zero-size system-zone handle; a scrap on disk is refused |

## What stops the Finder: LoadSeg memory (decision H1)

| Quantity | Value |
| --- | --- |
| Segment requested | 2 (`CODE` 2 is 32,384 bytes, `$7E80`) |
| Application zone allocator cursor / limit at the call | `$12F2C` / `$17B84`: 19,544 bytes free |
| Application zone if it were completely empty (`$10080` to `$17B84`) | 31,620 bytes: still too small |

Under SPEC-0146 the region through `$9FFF` is reserved for low memory, ROM data, the startup stack and loaded startup code, the system
zone is `$A000` to `$10000` and the application zone `$10000` to `$1A700` (the A5 world, the jump table and the stack come out of its top).
Real 128K machines place the system heap much closer to low memory (not sourced in SRC-0655; the owner should confirm), so a different placement is possible. A quick
private experiment that merely moved the two boundaries did not work (the profile stopped early), so this is a design change, not a constant swap.
Owner decision **H1**, options:

* **A** - a Mac-only heap placement (new SPEC superseding SPEC-0146 for the Mac; the frozen suites' expected addresses change with the owner's approval; the 286 installer is unaffected).
* **B** - a shared change for both targets (changes the 286 installer's identity digest and needs both targets re-qualified).
* **C** - a larger-RAM Mac profile in BootHush (changes the machine identity from the 128K).
* **D** - accept the stop at `_LoadSeg`.

## Verification (Linux developer build; not the pinned Windows qualification)

| Check actually executed | Result |
| --- | --- |
| Hosted tests, strict flags, ASan and UBSan (GCC 11.4, Linux): `startup-window` | 143 checks passed |
| `startup-quickdraw` (rerun) | 96 checks passed |
| `startup-zone`, `startup-scrap` | all checks passed |
| Authored suite, 25 cases on the Mac and on the 286 (list in TEST-0267) | all pass (the 286 stops at its refused-launch state for the authored applications) |
| Authored suites for NewHandle (4), ReleaseResource (4), DetachResource (5), CompactMem (4), GetFileInfo (9), SysError (6), data fork (8), InitApplZone (4), RDrvr install (3), authored (9), fonts (10) | all pass on both targets |
| Frozen suites: `Test-StartupResourceMap`, `Test-StartupServiceBoundary`, `Test-StartupInitResources` (24 cold boots), `Test-StartupForkReference` (18), `Test-StartupSetApplBase` (20), `Test-PC286InitContinuation` (with the disk) | all pass on the twin builds |
| Disk-startup build shards (six) | all "generated-controls-pass" |
| Blank-disk install on the final build | the blank image unchanged; installed image `8edb48f5c0b83030ac5c7ff554f4aef910182e7f98e85499d927a76135336ce9` equals the manifest |
| Scrap mutants (12 in the ROM) and chain mutants (6) | 11 and 5 caught; the other two change no outcome (one turned into a tighter bound) |
| Selected disk, Mac, two cold runs, ordered checkpoints | identical, 42 checkpoints: ... `_Launch` 359,202,842; `_FlushEvents` 737,387,412; `_InitGraf` 737,390,848; second `_InitFonts` 737,400,316; `_InitWindows` 739,693,148; six `_MoreMasters` 740,708,796 to 740,734,906; `_ZeroScrap` 740,740,228; `_GetResource` 740,748,582 (returns 742,839,848); `_InfoScrap` 742,843,258; `_LoadSeg` 742,848,852; stop 745,274,794 |
| Selected disk hash before and after | `1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647`, unchanged |
| Pinned Windows build and qualification, `Test-Repository.ps1`, `Test-ScreenSizeCaller`, `Test-StartupSystemName`, `Test-StartupLaunch.py` through its own command line, CMake registration of the new hosted tests and cases | **not run** |

## Identities

* Source: ClasSICK-0.97 branch `claude/init-fonts` at `ee95197` plus uncommitted work; boothush branch `claude/linux-build` at
  `57c5e40`. Linux BootHush SHA-256 `d347b43a94d51e1b3f317b764d7ffca6b19470ebfd335f3810667e8acfe7d426`.
* Mac ROM `disk-startup-mac128k.rom` SHA-256 `05d2695e2c68ee8d7d6c89181bbcb84f790cc050c365ecc1580164d538b45778`
  (31,124 bytes used; 27,864 at the InitGraf slice); 286 installer `fa463044e618f3f394c098a863b3d8885f0f945d43aa8cbb95d19c0efbfa2805`
  (payload 46,430 bytes, BSS 11,153, unchanged); two builds from the same tree (twins) were identical, ROM, manifest and installer.
* m68k GCC 11.4.0 (Ubuntu 22.04 cross toolchain), Open Watcom snapshot for the 286, hosted GCC 11.4.0. These are not the pinned
  toolchains. The startup C stack bound (5,120 bytes for the sum of all frames) is at 5,004 in this build and 5,076 in the
  resource-probe build, so the next service that adds a C frame must shrink another (the allocator reply and the locate plan are
  now shared static objects in the resource work section) or the bound must be revisited. The resource work section is `$1400` bytes.
* Editing a shared header (`startup-heap.h`) or `startup-globals.c` changes the 286 installer's identity digest; the new code is in
  Mac-only files for that reason.
* What was observed on the selected disk: only the request order, trap words, the documented arguments of the calls, our own service
  state, and the Finder's registers at trap entries; no resource or code bytes were read beyond the four disclosed in SRC-0651.

## Decisions needed from the owner

H1 above first, because it blocks any further Finder progress. Then W1 to W5 (SPEC-0174: the placeholder assets and their approval scope,
corner radius and bar, the `GrafPort` length, the current port, the unwritten globals), M1 (SPEC-0175), Z1 to Z3 (SPEC-0176),
C1 (SPEC-0177) and S1 to S3 (SPEC-0178). The earlier open decisions (SPEC-0172 Q1 to Q4 and the rest) remain open.
