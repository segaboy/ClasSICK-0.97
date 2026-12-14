<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0173 - InitFonts after Launch for the Mac startup profile

2026-12-13; SRC-0654 / IMPL-0204 / TEST-0266. SPEC-0158 serves `_InitFonts` (`A8FE`) while the System
map is the only resource map. After `_Launch` (SPEC-0169) the application's map is on top of it
(`TopMapHndl`, `CurMap` 62), which is where the selected disk's Finder issues its second `_InitFonts`.

The Resource Manager searches the most recently opened file first and the System file last
(SRC-0654). The request therefore applies one more test to the call: the application's resident map
is searched for `'FONT'` ID 12, and only when it has none does the service proceed exactly as
SPEC-0158 describes against the System map (load the resource if it is not resident, otherwise change
nothing; no result, no error channel, registers and `ResErr` untouched).

| Situation | Effect |
| --- | --- |
| After `_Launch`, the application's map is on top, `CurMap` names it, the System map is next, and the application's map has no `'FONT'` 12 | as SPEC-0158: nothing is read or changed when the font is already resident, otherwise it is loaded from the System map |
| The application's map has a `'FONT'` 12, or any other state differs (another map on top, another current file, a link that does not lead to the System map, a frame that overlaps a map) | refused through the existing stop with no guest change |

Decisions, all open and needing the owner:

* **N1** - the search order above is the published one; only the first two files of the chain exist.
* **N2** - an application font resource would be the one found, which this profile does not load, so it
  is refused rather than ignored.
* **N3** - the check reads the application's map only, through the same locator as `_GetResource`, and
  never reads font data.

Everything in SPEC-0158 (D1 to D5) still applies. The 286 is unchanged.
