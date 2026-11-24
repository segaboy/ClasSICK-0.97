<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# Screen-size callback experiments on the Macintosh 128K

Eight alternatives for the return value of the screen-size callback at
`$0810` reached the same next Line-A entry and the same ROM stop on the
selected System Disk. The test establishes that the indirect call can return.
The original callback's result convention remains unresolved. Daniel K.
Allen lists the address as `JScrnSize` in chapter 1, p. 20 of
[*On Macintosh Programming: Advanced Techniques* (1990)](https://vintageapple.org/macprogramming/pdf/On_Macintosh_Programming_Advanced_Techniques_1990.pdf).
The entry gives its name and address.

The runner takes the byte-identified developer ROM from commit
`08e31a27a917338f558981fb5d0adb3479f97e8f` and makes disposable diagnostic
copies. Each copy installs an authored callback at the vector immediately
before the disk handoff. All return with RTS. Separate authored boot sectors
check the register sentinels, return stack, scalar geometry or reads of known
fields in a ROM-resident rectangle or bitmap. Then each callback runs twice
against the same read-only System Disk.
[Diagnostic runner](../../scripts/Test-MacScreenSizeCandidates.py).

| Callback result | Registers differing from transparent RTS at the next Line-A entry |
| --- | --- |
| Preserve all registers | None |
| Packed 342-by-512 Point in D0 | D0 |
| Framebuffer byte count in D0 | None |
| Width 512 in D0, height 342 in D1 | D1 |
| Pointer to an authored Rect or BitMap in D0 | D0 |
| Pointer to an authored Rect or BitMap in A0 | A0 |

In every trial the next Line-A entry occurred seven instructions and 114
modeled cycles after reaching the callback's RTS. The normal ROM stop
followed at 47 instructions and 616 cycles from that same RTS. BootHush
recorded no data reads from either returned structure through the stop,
with no dropped reads. These checks cover register differences and reads
of the supplied structures. They leave caller-owned output buffers, guest
memory writes and later consumption open. The production ROM retains its
previous SHA-256.

Report SHA-256 is
`dda8370cf9b3fe878738e7a63508e64620cf1417733ee2d6e07db9cb20a6c69c`.
It records the normal ROM, build manifest, BootHush executable, selected disk,
all eight diagnostic images, generated callers and runner hashes.
