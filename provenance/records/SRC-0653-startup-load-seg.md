<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0653 - LoadSeg published interface

2026-12-13. Apple's published *Inside Macintosh: Runtime Architectures* (the Segment Manager and the
jump table, as cited in SRC-0650): an unloaded entry's `MOVE.W #n,-(SP)` pushes the segment number
and `_LoadSeg` loads the segment, locks it, takes the handle's pointer and adds the entry's offset
word; the Segment Manager converts all of the segment's entries, found through the segment header, to
the loaded form and then executes the last six bytes of the entry; when the code is reached by a
`JSR` the stack pointer points to the user return address. Apple's published *Inside Macintosh:
Processes* describes the same manager and its related calls (`UnloadSeg`, locking and the
high-memory loading option, which this profile does not model). The trap word `A9F0` comes from
Apple's published trap list. The stack handling after the call and the condition codes are not
specified (SPEC-0171 L11 and L12).

Search results for this call again listed Apple's ROM source mirror, a third-party Rust crate and an
emulator project. None was opened and nothing from them was used. No Apple or Microsoft code, ROM or
media instruction bytes, disassembly or emulator code informed the implementation, and no further
observation of the selected disk was made for this slice: the Finder has not yet reached a segment
call.

Claude (Sonnet 5.5) wrote and tested the change from original project code and authored byte
fixtures, working in a Linux developer environment.
[Canonical receipt](../../docs/development/system-disk-launch-20261213.md).
