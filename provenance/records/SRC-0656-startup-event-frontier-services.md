<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0656 - SetApplLimit, DisposeHandle, TEInit, InitDialogs, InitAllPacks, GetCursor and SetCursor published interfaces

2026-12-14. Apple's published *Inside Macintosh: Memory* (Memory Manager) describes `SetApplLimit` (the limit goes to the
low-memory global `ApplLimit`, the application zone can grow only up to the byte before it, and a zone already extending past the limit
is not cut back) and `DisposeHandle` (register form: handle in `A0`, result in `D0`, `noErr` or `memWZErr`). Technical Notes IMERRATA02
and TN1070 add that `SetApplLimit` enforces a minimum stack (`DefltStack`, 8 KB without Color QuickDraw) and silently lowers a limit that
would leave less. The published result-code tables list `nilHandleErr` (-109), an illegal operation on a NULL handle, and published
programming guidance says `DisposeHandle` of NIL is safe.

The published *Inside Macintosh* cross-reference of low-memory globals and Technical Note 082 describe `TEInit` (it allocates a handle for
the TextEdit scrap) and `TEScrpHandle` (`$AB4`) and `TEScrpLength` (`$AB0`; the ROMs use the high word). The published Dialog Manager
chapter describes `InitDialogs(resumeProc)` and its globals `ResumeProc` (`$A8C`), `DABeeper` (`$A9C`), `DAStrings` (`$AA0`),
`ANumber` (`$A98`) and `ACount` (`$A9A`); the Package Manager chapter says `InitAllPacks` loads the packages into memory; the Toolbox
Utilities chapter describes `GetCursor(cursorID)` as returning a handle to the `CURS` resource, reading it in if necessary; the QuickDraw
reference gives the cursor record (sixteen words of image, sixteen of mask and the hot spot, 68 bytes) and the global `TheCrsr` (`$844`).

What the published text does not give: the initial contents of the TextEdit hook globals, whether `InitDialogs` writes any global other than
those named above, and any effect of `InitAllPacks` that a program can observe without calling a package routine (SPEC-0182 to SPEC-0184).

**Disclosure.** The selected disk's Finder was observed only through trap words, register values and stack arguments at each request,
name strings passed as arguments, and this project's own service state; no instruction byte of its code was read in this slice (SRC-0651
lists the earlier four). Search results for these services repeatedly surfaced Apple's leaked ROM source mirror, a third-party Rust
reimplementation and other emulators' sources, which this project's policy excludes; none was opened or used.
