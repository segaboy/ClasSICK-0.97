<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0174 - InitWindows (`A912`) for the Mac startup profile

2026-12-13; SRC-0655 / IMPL-0205 / TEST-0267. A launched application that has called `_InitGraf` (SPEC-0172) next calls
`PROCEDURE InitWindows`: it initializes the Window Manager, creates the Window Manager port and the desktop region and
draws the desktop and the empty menu bar. The trap word is `A912`, slot `$112`. The frame is the four-byte return
address only; there is no argument and no result.

Shared core: `cs_window_init` in `personality/system1/startup-window.c`. The Mac request is `cs_mac_init_windows_request`
in `platform/mac128k/disk-startup.c` with the glue `cs_mac_init_windows` in `arch/m68k/disk-startup-get-resource.S`.

What the call writes, all inside four blocks taken from the system zone (word `A51E`: a nonrelocatable block with the
system-heap flag) and the published low-memory globals:

| Object | Value written |
| --- | --- |
| Window Manager port (108 bytes, `WMgrPort` `$9DE` points at it) | the published `OpenPort` initial settings over the whole main screen: `portBits` base `ScrnBase`, row bytes 64, bounds (0, 0, 342, 512); `portRect` the same; `visRgn` and `clipRgn` handles; `bkPat` white, `fillPat` black, `pnPat` black; `pnSize` (1, 1); `pnMode` `patCopy` (8); `txMode` `srcOr` (1); `fgColor` 33 (`blackColor`), `bkColor` 30 (`whiteColor`); every other field zero |
| `visRgn` | rectangular region (0, 0, 342, 512) |
| `clipRgn` | rectangular region (-32768, -32768, 32767, 32767) |
| `GrayRgn` (`$9EE` holds its handle) | rectangular region (20, 0, 342, 512): the screen below the menu bar |
| Each region handle | 14 bytes: the master pointer (4), then the size word 10 and the bounding rectangle (8) |
| `WindowList` (`$9D6`) | 0: no windows |
| `DeskPattern` (`$A3C`, 8 bytes) | `AA 55` repeated: the placeholder 50 percent gray of SPEC-0172 |
| `DeskHook` (`$A6C`) | 0: no application routine paints the desktop |
| `MBarHeight` (`$BAA`) | 20 |
| The screen (`ScrnBase`, 21,888 bytes) | rows 0 to 18 white, row 19 black, rows 20 to 341 the desktop pattern (row `y` uses byte `y & 7`), and four black rounded screen corners of radius 8 |

The port record, the three region handles and the five globals are the only guest objects written besides the screen;
the current port (`thePort`), the cursor, the menu list, the event queue and every other Window Manager global are
not touched. Registers and the stack are as before the call.

| Situation | Effect |
| --- | --- |
| After `_Launch` and `_InitGraf`, `A5` equal to `CurrentA5` and the pointer at `A5` leading to a QuickDraw record whose `screenBits.baseAddr` is `ScrnBase`, no earlier successful `_InitWindows` | the objects above, the allocator cursor advanced past the four blocks (port 108 plus three handles of 14 is 150 bytes) |
| Before `_Launch`, before `_InitGraf` (or with another A5, an odd or out-of-world pointer, or a QuickDraw record for another screen), a second call, a bad caller address, an allocation refused for lack of memory, a span that touches the call's own stack frame | refused through the existing stop with no guest byte changed and the allocator cursor untouched: the cursor moves only after the core has succeeded |

Placement note: `MBarHeight` (`$BAA`) lies inside the range where the ROM's own variables used to begin (`$B00`). The
ROM's one `.data` object, the GetResource state, is now padded with four bytes the ROM never touches, so every other ROM
variable begins at `$BAC` and the guest's `MBarHeight` is not overwritten when reset copies `.data` (`Build-DiskStartup.py`
requires `__data_end >= $BAC`).

Decisions, all open and needing the owner:

* **W1** - the published text fixes the sizes and the initial settings of the port but not the desktop pattern or
  the shape of the screen's corners and menu bar. The pattern (the placeholder of SPEC-0172 Q1), the four rounded
  corners and the plain bar are original placeholders authored for this project. The owner's reply of December 13
  ("Keep going. Don't stop until this thing is bootable.") was read as approval of exactly these three kinds of shapes and of
  nothing more: it does not cover font or glyph data, text, or any other asset. Replace them with an approved source
  when there is one.
* **W2** - the corner radius is 8, the menu bar is a plain 20-pixel white band with a black line along row 19 (no
  title, no apple, no text), and `GrayRgn` is a rectangle that does not include the rounded corners. Original choices.
* **W3** - the published `GrafPort` table gives 108 bytes; some later interfaces describe a longer record (116
  bytes). The 108-byte layout above is used and the extra fields are not modeled.
* **W4** - `thePort` is left as `InitGraf` set it (NIL). The published text says the Window Manager port is
  opened by the call; whether it also becomes the current port is not settled by the passages read here.
* **W5** - `PaintWhite`, `SaveUpdate` and the other Window Manager globals are not written; a second `_InitWindows` is
  refused rather than redone; the port and regions are taken from the system zone (`A51E`) and the bump allocator
  of SPEC-0146 moves only after success.

The 286 does not serve `_InitWindows`: its payload and near segment are unchanged. The
[receipt](../development/system-disk-init-windows-20261213.md) lists the checks.
