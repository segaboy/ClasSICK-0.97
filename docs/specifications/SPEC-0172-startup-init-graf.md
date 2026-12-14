<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0172 - InitGraf (`A86E`) for the Mac startup profile

2026-12-13; SRC-0654 / IMPL-0204 / TEST-0266. A launched application's first QuickDraw call is
`PROCEDURE InitGraf(globalPtr: Ptr)`: it receives a pointer to the cell named `thePort`, which the
published interface places at the top of the QuickDraw globals, and it fills the globals below that
cell and stores the pointer at the location A5 holds. The trap word is `A86E`, slot `$06E`.

Shared core: `cs_quickdraw_init` in `personality/system1/startup-quickdraw.c`. The Mac request is
`cs_mac_init_graf_request` in `platform/mac128k/disk-startup.c` with the glue `cs_mac_init_graf` in
`arch/m68k/disk-startup-get-resource.S`.

| Field (offset from `globalPtr`) | Value written |
| --- | --- |
| `thePort` (0) | 0 (NIL) |
| `white` (-8) / `black` (-16) | eight bytes of `$00` / eight bytes of `$FF` |
| `gray` (-24) | `AA 55` repeated: half of the bits set |
| `ltGray` (-32) | `11 44` repeated: a quarter of the bits set (original placeholder, Q1) |
| `dkGray` (-40) | `EE BB` repeated: three quarters set, the complement of `ltGray` (original placeholder, Q1) |
| `arrow` (-108, 68 bytes) | a 16 by 16 image of an arrow, a mask that is that image dilated by one pixel in every direction, hot spot (0, 0) (original placeholder, Q1) |
| `screenBits` (-122, 14 bytes) | base address `ScrnBase` (`$824`), row bytes 64, bounds 0, 0, 342, 512 |
| `randSeed` (-126) | 1 |
| the cell at A5 | `globalPtr` |

The 130 bytes from `globalPtr - 126` to `globalPtr + 4` are exactly the fields above; nothing else in
memory is written, the screen is not drawn on, and no cursor is shown.

| Situation | Effect |
| --- | --- |
| A launched application whose A5 equals `CurrentA5` and whose pointer is even and lies between `CurStackBase + 126` and `A5 - 4` | the globals above, the cell at A5 set to the pointer, every register and the stack as they were apart from the four argument bytes the callee removes |
| Anything else (before `_Launch`, another A5, an odd or out-of-range pointer, a span that touches the call's own stack frame, a bad caller address) | refused through the existing stop with no guest change |

Decisions, all open and needing the owner:

* **Q1** - the published text fixes the sizes, offsets and densities of the patterns and the cursor
  but not their bits. The patterns and the cursor above are original placeholders authored for this
  project. The owner's reply of December 13 ("Keep going") was read as approval of exactly this and of
  nothing more: it does not cover font data or glyph images. Replace them with an approved source when
  there is one.
* **Q2** - all registers (including the condition codes) are preserved, which is stricter than the
  Pascal convention requires.
* **Q3** - `A5` must equal the published `CurrentA5` and the pointer must lie inside the application's
  A5 world, so the call cannot write outside the world the launch built.
* **Q4** - the 206-byte `QDGlobals` record some later interfaces describe is not modeled; only the
  published fields above exist, and `thePort` is NIL (SPEC-0042 already lists the default assets and the
  global initialization as out of scope of the earlier slices).

The 286 does not serve `_InitGraf`: its payload and near segment are unchanged. The
[receipt](../development/system-disk-init-graf-20261213.md) lists the checks.
