<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0657 - Event Manager, Window Manager port, QuickDraw port, region and text-setting published interfaces

2026-12-14. Apple's published *Inside Macintosh* Event Manager chapter describes the event record (`what`, `message`, `when`, `where`,
`modifiers`, with bit 7 of the modifiers set while the mouse button is up), the event masks, GetNextEvent (it returns FALSE when no event of the
requested kinds is available, with a null event in the record, and calls the Desk Manager first), and EventAvail (the same, but an available event
stays in the queue); the null event carries the time, the mouse location and the modifier state. The low-memory globals `Ticks` (`$16A`) and `Mouse`
(`$830`) are in the published global-variable table.

The Window Manager chapter describes GetWMgrPort (it returns the Window Manager port). The QuickDraw chapter gives the GrafPort record (device, portBits,
portRect, visRgn, clipRgn, bkPat, fillPat, pnLoc, pnSize, pnMode, pnPat, pnVis, txFont, txFace, txMode, txSize, spExtra, fgColor, bkColor, colrBit,
patStretch, picSave, rgnSave, polySave, grafProcs: 108 bytes) and InitPort's table of initial values, and describes OpenPort (allocates visRgn and
clipRgn, initializes the record, makes it current), SetPort, GetPort, NewRgn (a new empty region, a handle in the current zone), RectRgn and
SetRectRgn (a region made the rectangle, or empty for an empty rectangle), the region record's two published fields `rgnSize` and `rgnBBox` and the
calls TextFont, TextFace, TextMode and TextSize (each sets one field of the current port).

What the published text does not give: the contents of a region beyond `rgnSize` and `rgnBBox`, and what `message` holds in a null event (the
profile writes zero).

**Disclosure.** The selected disk's Finder was observed only through trap words, register values and stack arguments at each request. Seven trap
words were read (A971, A910, A86F, A8D8, A8DF, A887 and A88D) with their stack arguments; no instruction byte of its code was read in this slice. The last
request, CharWidth (`A88D`) with the argument `$0020`, needs the metrics of the current font, which is the glyph data question left to the owner.
Search results for these services were not used.
