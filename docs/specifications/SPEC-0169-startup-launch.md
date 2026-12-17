<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0169 - Launch (`_Launch`, A9F2) for the startup profile (Mac only)

2026-12-13; SRC-0651 / IMPL-0201 / TEST-0263. The Mac 128K startup ROM serves `_Launch` for one
application file: it opens the file's resource fork as a second resource file, builds the A5 world
from segment 0, loads segment 1, loads the preload resources and starts the application. The
shared core is `personality/system1/startup-launch.c/.h` (over SPEC-0168's layout rules); the
Mac glue is `cs_mac_launch_request` and the `cs_mac_launch` entry. The 286 runtime does not serve
`A9F2` and refuses it as before (its near segment has no room, see the Project note on the 286
scaling decision).

| Situation | Effect |
| --- | --- |
| A0 points at a launch parameter block: a pointer to a Pascal file name and a parameter word of 0; the file exists with a usable resource fork, segment 0 and segment 1 | the new resource file is the first file searched (`TopMapHndl`, `CurMap`, reference 62); `CurApRefNum`, `CurrentA5`, `CurStackBase`, `CurApName`, `CurJTOffset` and `ApplLimit` are set; segment 1 is in the application zone with its jump table rows converted; execution starts in the first routine with `SR` `$2700`, every register zero except A5 and A7, and a return address on the stack that leads to the unserved `_ExitToShell` |
| Missing file, damaged fork or map, a missing or malformed CODE 0 or CODE 1, a jump table row that is not an unloaded entry for a segment, memory that does not fit, a nonzero parameter word, an unreadable medium, or a call made when an application already runs | refused through the existing stop with no guest change (no word, register or heap cursor moves) |

Decisions encoded here and open for the owner, each flagged for human provenance review:

* L5, the stack. The Memory Manager keeps a default 8 KB between the stack's limit and the A5
  world on machines without Color QuickDraw; no figure for the 128K is published, so `ApplLimit`
  is the A5 world's low edge less 8,192 bytes.
* L6, the entry state. No published text gives the registers or the status register at the first
  instruction; this keeps the repository's own profile (SPEC-0034): `SR` `$2700`, all registers
  zero except A5 and A7.
* L7, the parameter word must be 0; other values name behavior this profile does not define.
* L8, reference number 62: the third file-control-block position (System 2, an open data fork 32).
* L9, routine offsets count from the first byte after the four-byte segment header. This
  **supersedes SPEC-0032 LK-3 and decision L3 of SPEC-0168**, which counted the header. The published
  text says only "from the beginning of its segment" and the header is part of the resource, so the
  wording is ambiguous. The evidence for the change is a black-box observation: with the header counted
  the selected disk's Finder executes an illegal instruction at its first address, and with the header
  not counted it runs a normal startup sequence that begins with `_FlushEvents`. The disclosure for how
  that was diagnosed is in SRC-0651. The core, the hosted tests and the authored suite all follow L9.
  The owner must confirm L9 or point to a published statement of the rule. 2026-12-17: no eligible
  published statement was found among the project's admitted sources. The 1985 book's page II-61,
  reviewed under SRC-0130, led LK-3 to the literal reading that counts the header while leaving the
  question open (AL-2, LQ-2), and later manuals cannot settle 1984 behavior. L9 stays open for the owner ([correction receipt](../development/clean-room-corrections-20261217.md)).
* L10, resources with the preload attribute (`$04`) load when the file opens, in map order, into the
  zone their attributes name; CODE 0 is consumed directly and CODE 1 is loaded by the launch itself, so
  neither loads again. A `sysRef` resource (`$80`) is still refused. The selected disk's Finder has
  preload resources; loading them reads the medium and accounts for most of the launch's time under
  BootHush.

Not implemented: `_LoadSeg` (`A9F0`, segments other than 1), `_UnloadSeg`, `_ExitToShell`, `_Chain`,
indirect launches, a search chain for `GetResource`, `ReleaseResource` and `DetachResource` that reads
the application's map first (they still require the System map on top), and an event source. The
application's last return, and any A9F4, reach the profile's stop.

The [receipt](../development/system-disk-launch-20261213.md) lists what was run. No System or Finder
boot claim follows.
