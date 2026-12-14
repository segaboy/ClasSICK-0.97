<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0177 - GetResource over the application's map and the System map

2026-12-13; SRC-0654 / SRC-0655 / IMPL-0205 / TEST-0267. After `_Launch` (SPEC-0169) the application's resource map is
on top of the System map. The Resource Manager searches the most recently opened file first and the System file last
(SRC-0654), so `_GetResource` (`A9A0`) now searches the application's map and falls through to the System map; SPEC-0173
applied the same order to `_InitFonts`.

| Situation | Effect |
| --- | --- |
| The resource exists in the application's map | that one is returned, even when the System map has one with the same type and ID |
| It exists only in the System map | the System map's resource is returned |
| In neither | handle NIL, `ResErr` -192 (`resNotFound`) |
| A resource whose attributes include `sysHeap` (`$40`) | loaded into the system zone, whichever map holds it |
| Any other resource | loaded into the current zone (the application's after `_InitApplZone`) |
| A resource that is already resident | the same handle is returned and nothing is read or changed |

The application's resident map lives in the free part of the system zone, so the bound that keeps a map inside RAM
now compares the map's end with the system zone's allocator cursor (`heap.system_next`); the earlier code compared it
with the application zone's cursor, which was a weaker bound for that map. `_ReleaseResource` (SPEC-0164) and `_DetachResource`
(SPEC-0165) are unchanged: they still see the context they had before and are not extended to the application's map.

Decision, open and needing the owner:

* **C1** - the search order of SPEC-0173 N1 (the application's map, then the System map; only these two files exist) is
  applied to `_GetResource` as well. Everything else is as SPEC-0157 describes for the System map.

The 286 does not serve `_GetResource` after `_Launch`. The [receipt](../development/system-disk-init-windows-20261213.md)
lists the checks.
