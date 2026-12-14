<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0176 - Zone records of the two startup zones

2026-12-13; SRC-0655 / IMPL-0205 / TEST-0267. Apple's published Memory Manager text describes a heap zone as
beginning with a zone record, and says `_MoreMasters` allocates as many master pointers as the record's `moreMast`
field gives (SPEC-0175). SPEC-0146 reserved the first `$80` bytes of each zone and left them zero, which this
specification supersedes for the first 54 bytes of each band. The record gives the call the count it needs and
the zone's published end (`bkLim`). No allocation address moves.

`cs_startup_zone_records` in `personality/system1/startup-zone.c` writes 54 bytes at the start of each band when the
startup disk is loaded:

| Zone | Band address | `bkLim` (offset 0) | `moreMast` (offset 20) | Every other field |
| --- | --- | --- | --- | --- |
| System | `$A000` | `$10000` | 32 | 0 |
| Application | `$10000` | `$1A700` (`HeapEnd`) | 64 | 0 |

Behavior:

* `_MoreMasters` reads `moreMast` at call time (SPEC-0175).
* `_InitApplZone` discards the application zone's contents but does not rewrite its record, so a value a program has
  stored in the record is kept.
* Only `_MoreMasters` reads the record, and only loading the startup disk writes it; the allocator of SPEC-0146 and the
  other services of the earlier slices do not touch it.
* Nothing in the record other than the two fields above is maintained: no free-byte count, no handle or purge
  bookkeeping, no `zcbFree` or `heapData`.

Decisions, all open and needing the owner:

* **Z1** - only `bkLim` and `moreMast` carry values; a program that reads any other field sees zero.
* **Z2** - `moreMast` is read at call time rather than copied when the zone is created.
* **Z3** - `_InitApplZone` does not reinitialize the record; `bkLim` of the system zone is `$10000` and of the
  application zone `$1A700`, the profile's two fixed boundaries.

The 286 has no zone records. The [receipt](../development/system-disk-init-windows-20261213.md) lists the checks.
