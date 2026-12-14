<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0654 - InitGraf published interface

2026-12-13. Apple's published *Inside Macintosh: Imaging With QuickDraw* (the chapter on Basic
QuickDraw, fetched as Apple's developer-site PDF): `PROCEDURE InitGraf(globalPtr: Ptr)` initializes
QuickDraw; its argument points at `thePort`; the globals are stored in reverse order from high to low
addresses (`thePort`, `white`, `black`, `gray`, `ltGray`, `dkGray`, `arrow`, `screenBits`, `randSeed`);
their initial settings are NIL, all white, all black, a 50 percent gray, a 25 percent gray, a 75 percent
gray, the standard arrow cursor, the entire main screen and 1; the assembly-language call passes the
address four bytes below A5 and InitGraf stores the pointer to `thePort` at the location A5 points to.
The cursor record is 68 bytes (sixteen data words, sixteen mask words and a hot spot), the bitmap record
14 bytes (base address, row bytes and the bounds), and the published offsets follow from those sizes.
The published text does not give the pattern or cursor bits (SPEC-0172 Q1). The trap word `A86E` comes
from Apple's published trap list.

For SPEC-0173: Apple's published *Inside Macintosh: More Macintosh Toolbox* (the Resource Manager chapter)
and the earlier volumes say that a resource search covers the open resource files in reverse order of
opening, so the most recently opened file is searched first, and that the system resource file, being
opened first, is searched last.

Search results for these calls again listed Apple's ROM source mirror, a third-party Rust crate and
emulator projects. None was opened and nothing from them was used. No Apple or Microsoft code, ROM or
media instruction bytes, disassembly or emulator code informed the implementation. The selected disk was
observed only through BootHush checkpoints and the documented argument fields of the calls it makes
(the trap words, the registers and the stack arguments); no resource or code bytes were read.

Claude (Sonnet 5.5) wrote and tested the change from original project code, original placeholder
patterns and authored byte fixtures, working in a Linux developer environment.
[Canonical receipt](../../docs/development/system-disk-init-graf-20261213.md).
