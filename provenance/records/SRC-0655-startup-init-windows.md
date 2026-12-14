<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0655 - InitWindows, MoreMasters, zone record and Scrap Manager published interfaces

2026-12-13. Apple's published *Inside Macintosh: Toolbox Essentials*, Window Manager chapter, describes
`InitWindows` as the call that initializes the Window Manager, creates its port and draws the desktop and the empty
menu bar, and names the Window Manager's low-memory globals (`WindowList` `$9D6`, `WMgrPort` `$9DE`, `GrayRgn`
`$9EE`, `DeskPattern` `$A3C`, `DeskHook` `$A6C`, `MBarHeight` `$BAA`) in the published global-variable
table, whose trap-word list also gives `A912`, `A036`, `A9F9` and `A9FC`. *Imaging With QuickDraw* (the same sources as
SRC-0654) gives the `GrafPort` field order and sizes and the initial settings `OpenPort` writes. The published text
does not give the desktop pattern's bits or the shape of the screen corners and the menu bar (SPEC-0174 W1).

Apple's published *Inside Macintosh: Memory* describes `MoreMasters` (it allocates another block of master pointers
in the current zone, as many as the zone record's `moreMast` field says, 64 in an application heap and 32 in the
system heap by default, with the result in `D0` and `MemErr`) and the heap zone record, whose first field is `bkLim`
(the byte after the zone's usable space) and whose `moreMast` field sits at offset 20.

Apple's published *Inside Macintosh: More Macintosh Toolbox*, Scrap Manager chapter (the copy at dev.os9.ca, pages
MoreToolbox-124, -128 and -130), describes the scrap information record (`scrapSize`, `scrapHandle`, `scrapCount`,
`scrapState`, `scrapName`), its low-memory globals (`ScrapSize` `$960` through `ScrapName` `$96C`), the meaning of
`scrapState` (positive in memory, zero on disk, negative uninitialized), that `InfoScrap` returns a pointer to the
record and calls `ZeroScrap` when the scrap is uninitialized, and that `ZeroScrap` empties the scrap or creates it in
memory and returns `noErr`, `ioErr` or `memFullErr`.

The initial value of `ScrapState` on a freshly started system is not given by those pages (SPEC-0178 S1).

**Disclosure.** No implementation decision here depends on instruction bytes, and no instruction byte of the
selected disk's Finder was read in this slice (SRC-0651 lists the four earlier ones). The Finder's use of
`moreMast` was seen as register values at `_MoreMasters` and as the data addresses it read between two checkpoints under
BootHush (`--mac-transfer-origin`, documented data accesses only); the first `_LoadSeg` that the profile refuses was
diagnosed from this project's own service state (status code and sizes the service computed). The three clean-room
excluded kinds of material (Apple's ROM source, other emulators' source, disassemblies) turned up in web search results
and were not used.
