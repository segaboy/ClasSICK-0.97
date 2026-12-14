<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0178 - InfoScrap (`A9F9`) and ZeroScrap (`A9FC`) for the Mac startup profile

2026-12-13; SRC-0655 / IMPL-0205 / TEST-0267. After `_InitWindows` and `_MoreMasters` the selected disk's Finder calls
`FUNCTION ZeroScrap: LongInt` and then `FUNCTION InfoScrap: PScrapStuff`. The frame is the return address (4) and the
four-byte result slot, eight bytes in all. Slots `$1FC` and `$1F9`.

Published facts used (SRC-0655): the scrap information record sits at the low-memory globals `ScrapSize` (`$960`,
long: size in bytes), `ScrapHandle` (`$964`, long: handle when the scrap is in memory, otherwise NIL), `ScrapCount`
(`$968`, word: changes whenever `ZeroScrap` is called), `ScrapState` (`$96A`, word: positive when in memory, zero when
on disk, negative when uninitialized) and `ScrapName` (`$96C`, long: the file name when on disk). `InfoScrap` returns a
pointer to that record and calls `ZeroScrap` when the scrap is uninitialized. `ZeroScrap` empties the scrap whether
it is in memory or on disk, creates it in memory when none exists, and returns `noErr` (0), `ioErr` (-36) or
`memFullErr` (-108).

The 16-byte record is seeded when the startup disk is loaded: every byte zero except `ScrapState`, which is -1
(uninitialized). `cs_startup_scrap_*` in `personality/system1/startup-scrap.c` holds the field logic.

| `ScrapState` at the call | `_ZeroScrap` | `_InfoScrap` |
| --- | --- | --- |
| Negative (uninitialized) | a zero-size handle is taken from the system zone (word `A522`), then: size 0, handle set, `ScrapCount` + 1, state 1, name NIL; result 0 | the same creation; result `$960` |
| Positive (in memory) | size 0, `ScrapCount` + 1; handle and state kept; result 0 | nothing changes; result `$960` |
| Zero (on disk) | refused through the existing stop with no guest byte changed | the same |

An allocation refused for lack of memory, a call before `_Launch`, a bad caller address and a bad stack are refused
the same way. `ScrapCount` wraps at 16 bits.

Decisions, all open and needing the owner:

* **S1** - `ScrapState` is seeded -1 (uninitialized) rather than 0. With 0 the Finder did not call `ZeroScrap` at all on
  the selected disk; with -1 it calls it first and then `InfoScrap`, which matches the published description of a
  first-use scrap. This is a port decision about a global the published text does not give an initial value for.
* **S2** - the scrap is created in memory and `ScrapName` stays NIL; `ScrapCount` increases by one on each creation and
  each `ZeroScrap` of an existing scrap, not on `InfoScrap` of an existing one.
* **S3** - a scrap on disk needs the Clipboard file and a volume write, which the profile does not serve, so it is
  refused rather than approximated.

`PutScrap`, `GetScrap`, `LoadScrap` and `UnloadScrap` are not implemented. The 286 serves neither call. The
[receipt](../development/system-disk-init-windows-20261213.md) lists the checks.
