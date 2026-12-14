<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0267 - InitWindows, MoreMasters, zone record, GetResource chain and Scrap Manager checks

2026-12-13; SPEC-0174 to SPEC-0178 / IMPL-0205 / SRC-0655. Hosted tests, strict flags, ASan and UBSan:
`tests/startup-window.c` (143 checks: every written byte of the port, the three regions, the five globals and the
screen, the rounded corners, the refusals and the kept spans), `tests/startup-zone.c`, `tests/startup-scrap.c` (field
values, wrap, stale size and name before creation, guard bytes) and the rerun of `tests/startup-quickdraw.c` (96 checks).

`tests/startup-launch.S` and `scripts/Test-StartupLaunch.py` now hold 25 authored applications. The new ones are
`init-windows` (fourteen registers distinct before and after, the 150 bytes of port and regions, the globals, the
whole screen in two halves), `init-windows-lower`, `init-windows-nograf`, `init-windows-twice`, `init-windows-a5`,
`more-masters` with `-full`, `-count`, `-sys` and `-bad`, `scrap`, `scrap-zero-first`, `scrap-disk`, `scrap-disk-info`,
`scrap-full` and `get-resource-chain` (seven resources over the two maps: application only, both files, a `sysHeap`
resource in each map, a resident repeat, an absent one and the preload). All 25 pass on the Mac; on the 286 the authored
applications stop at the refused launch as before. Twelve deliberate defects in the scrap service and its state
are each caught except one that changes no outcome (writing the name field as zero), and six in the chain
are caught except one that changes no outcome and was turned into a tighter bound in the code.

On the selected disk the request order is now `_InitGraf`, `_InitFonts`, `_InitWindows`, six `_MoreMasters`, `_ZeroScrap`,
`_GetResource`, `_InfoScrap`, `_LoadSeg` of segment 2 (refused for lack of memory) and the stop; two cold runs agree
on all 42 checkpoints and the disk's hash is unchanged. Developer-build results (Linux BootHush, Linux m68k and
hosted compilers); the pinned Windows qualification has not been run.
[Exact identities, commands and limits](../../docs/development/system-disk-init-windows-20261213.md).
