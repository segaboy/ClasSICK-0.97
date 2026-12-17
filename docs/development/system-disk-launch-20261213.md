<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# System Disk Launch, FlushEvents and LoadSeg on the Macintosh 128K (Linux developer build)

On December 13, a Linux developer build of the Mac startup ROM implemented `_Launch` (`A9F2`),
`_FlushEvents` (`A032`) and, later the same day, `_LoadSeg` (`A9F0`, SPEC-0171, see the last section). Under a Linux BootHush the selected System Disk's request for the file named
"Finder" is served: the Finder's resource fork becomes the first resource file, its A5 world and
segment 1 are built, its preload resources are loaded, and the Finder **starts running**. Its first
Toolbox request is `_FlushEvents` (D0 `0000FF7F`), which returns; its next request is `_InitGraf`
(`A86E`), which the profile does not serve, so the Mac stops there. **Nothing has booted:** no
window, menu, cursor or desktop exists, and what remains between this point and a System/Finder
boot is the QuickDraw, Window, Menu, Event, Dialog and Control Managers and their assets, which is a
very large job. These are developer-build results: the pinned Windows qualification for this slice has
not been run, and the 286 does not serve `_Launch` (it refuses it as before, and its near segment
has about 3,857 bytes left). Results here say "with by-name lookup only", "with A04F as a no-op scope
boundary", "with Detach and Release leaking" and "with a bump allocator" where the earlier slices
require it; this slice adds "with routine offsets counted after the segment header" (L9) and
"with an empty event queue" (SPEC-0170). No caller or runtime was patched to make the selected-disk
trials proceed.

## Implemented scope

SPEC-0169 / SPEC-0170 / SPEC-0171, SRC-0651 / SRC-0652 / SRC-0653, IMPL-0201 / IMPL-0202 / IMPL-0203,
TEST-0263 / TEST-0264 / TEST-0265.

| Situation | Effect |
| --- | --- |
| `_Launch` with a launch parameter block naming an existing file with CODE 0 and CODE 1 and a zero parameter word | resident map linked in front of the System map, `CurApRefNum` 62, `CurrentA5`, `CurStackBase`, `CurApName`, `CurJTOffset`, `ApplLimit` set, jump table rows of segment 1 loaded (target = segment payload + 4 + routine offset), preload resources loaded, entry with `SR` `$2700` and zero registers (A5, A7 set) |
| Missing file, damage, capacity, nonzero parameter word, a launch while one runs | refused through the existing stop, no guest change |
| `_FlushEvents` (`A032`) | D0's low word 0, nothing else changes |
| `_LoadSeg` (`A9F0`) from an unloaded entry of the application's jump table | the segment's CODE resource is loaded (or reused when resident), every entry its header names becomes a loaded entry, and the caller continues at the loaded entry with its registers and return address intact |
| `_LoadSeg` for a segment the file lacks, a damaged header or any entry that is not a waiting entry of that segment | refused through the existing stop, no guest change |
| The application returns | lands on a stub that issues `A9F4` (`_ExitToShell`), which is not served |
| 286 | unchanged: refuses `A9F2` |

Decisions L5 to L10 (SPEC-0169) and F6 (SPEC-0170) are open. Two need attention first. **L9 supersedes
SPEC-0032 LK-3 and SPEC-0168 L3**: routine offsets count from after the four-byte segment header; the
basis is a black-box observation plus ambiguous published wording, with the disclosure in SRC-0651 (four
bytes of Finder code were read while diagnosing, and no decision depends on them; their addresses were
withdrawn on 2026-12-17, see the [correction receipt](clean-room-corrections-20261217.md)).
**L10 loads preload resources at launch**, which the System map still refuses.

## Verification (Linux developer build; not the pinned Windows qualification)

| Check actually executed | Result |
| --- | --- |
| `tests/startup-segment.c`, strict flags, ASan and UBSan (GCC 11.4, Linux) | 69 checks passed |
| `tests/startup-launch-core.c`, same flags | 656 checks passed (553 for Launch, 103 added for `_LoadSeg`) |
| Deliberate defects in the preload code (scratch copies) | eight caught; the ninth led to a stronger step-1 check, whose old form is now caught |
| Earlier hosted suites (get-file-info 641, compact-mem 590, detach 256, release 200, rdrvr 318, init-appl-zone 258, sys-error 212, init-fonts 214, get-resource 183, banked-services 619,707, trap-set 701,974, get-resource-core 806, resource-map 2,155, get-file-info-core 55, heap) | all pass |
| Authored Launch suite (`Test-StartupLaunch` functions through a private runner): `launch-finder`, `file-absent`, `parameter-word` on the Mac and on the 286 | Mac: the application's transcript matches every hand-derived value; both negatives stop at the refusal with no write. 286: all three stop at POST `$D2` with the guard intact |
| Five deliberately wrong expectations (row address off by two and by the old header rule, `ApplLimit`, preload handle, SP) | each caught |
| Authored `_LoadSeg` cases `load-segment` and `load-segment-absent` on the Mac and on the 286 | Mac: the transcript matches every hand-derived value (jump table rows, master pointer, payload bytes, registers, SP, return address, both callee markers); the absent-segment case stops at the refusal with the table unchanged. 286: both stop at POST `$D2` with the guard intact (at the refused `_Launch`; the 286 never reaches `A9F0`) |
| Four deliberately wrong `_LoadSeg` expectations (segment address, A5, SP, block) and ten deliberate defects in the core | each caught |
| Earlier authored suites on both targets (GetResource, InitFonts, SysError, data fork, NewHandle, InitApplZone, A04F, ReleaseResource, DetachResource, CompactMem, GetFileInfo) and the frozen suites (InitResources, ForkReference, ResourceMap, ServiceBoundary, SetApplBase, PC286InitContinuation, six `run_dsb` shards, blank-disk install) | all pass, twin builds identical |
| Selected disk, Mac, ordered checkpoints through `GetFileInfo`, `_Launch`, `_FlushEvents`, the next gateway entry and the stop; two cold runs, repeated after `_LoadSeg` was added | identical: `_Launch` at cycle 359,202,456, `_FlushEvents` at 737,387,940, next gateway entry (`A86E`) at 737,388,156, stop at 737,388,942 (the new service moved nothing the disk reaches) |
| Selected disk hash before and after | `1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647`, unchanged |
| Pinned Windows build and qualification, `Test-Repository.ps1`, `Test-ScreenSizeCaller`, `Test-StartupSystemName`, CMake registration of the new hosted tests and `Test-StartupLaunch.py` | **not run** |

## Identities

* Source: ClasSICK-0.97 branch `claude/init-fonts` at `ee95197` plus uncommitted work; boothush branch
  `claude/linux-build` at `57c5e40`. Linux BootHush SHA-256 `d347b43a94d51e1b3f317b764d7ffca6b19470ebfd335f3810667e8acfe7d426`.
* Mac ROM `disk-startup-mac128k.rom` SHA-256 `30c8f0a257275c8f361d207bd86da7891aeef87735c5c253a4271216db98761e`
  (26,696 bytes used, with `_LoadSeg`; `8e6cee08d8c462ced8567266d534e2e647f13ca88ec3c2ece7857de79d5ce0d2` and 25,192 bytes before it); 286 installer `fa463044e618f3f394c098a863b3d8885f0f945d43aa8cbb95d19c0efbfa2805`
  (payload 46,430 bytes, installer ceiling 51,712); two builds from the same tree were identical.
* m68k GCC 11.4.0 (Ubuntu 22.04 cross toolchain), Open Watcom snapshot for the 286, hosted GCC 11.4.0.
  These are not the pinned toolchains.
* What was observed on the selected disk: only the request order, trap words, the documented arguments
  of the calls and the Finder's own memory-mapped low-memory and A5 values; no resource or code bytes
  were read beyond the four disclosed in SRC-0651.

## Limits and next step

The Finder stopped at `_InitGraf` when this slice was written; the [InitGraf receipt](system-disk-init-graf-20261213.md)
serves it (with original placeholder assets) and the next request is `_InitWindows`. SPEC-0042 already lists default cursor and pattern assets and the
QuickDraw global initialization as out of scope, and the workflow forbids inventing assets, so the
next step needs an owner decision: approve a source for the standard patterns and the arrow cursor,
and then the QuickDraw, font and glyph work that follows (`decisions_needed`). Independent of that,
`_UnloadSeg`, `_ExitToShell`, a resource search chain for the application's map and an
event source are the other services a launched application needs.

## LoadSeg (SPEC-0171)

`_LoadSeg` is the call an unloaded jump table entry makes. It is implemented on the Mac with the shared core
`cs_launch_load_segment` and the glue `cs_mac_load_seg`, and it is checked three ways: 656 hosted checks, the
authored two-segment application on the Mac, and the selected disk's unchanged request order. The selected
disk's Finder has not reached a segment call yet, so the service has not been observed against it; the
published description is the only source for the stack after the call (decision L11) and for the condition
codes (L12), which the owner should confirm. The Mac ROM now uses 26,696 of its 65,536 bytes; the 286 is
unchanged (payload 46,430 bytes, about 3,857 bytes of near-segment headroom).
