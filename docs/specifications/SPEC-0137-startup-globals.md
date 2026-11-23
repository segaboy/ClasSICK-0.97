<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0137 - Four startup pointers on the 128 KiB guest

Prepare the following pointer values in a writable contiguous guest RAM
window anchored at $0100. Offsets and meanings follow SRC-0624.

| Pointer | Global address | Guest pointer value |
| --- | ---: | ---: |
| MemTop | $0108 | $00020000 |
| SoundBase | $0266 | $0001FD00 |
| ROMBase | $02AE | $00400000 |
| ScrnBase | $0824 | $0001A700 |

Each store changes exactly four bytes in Macintosh byte order. Reject null
and windows shorter than $728 bytes without modifying memory. On the PC the
caller supplies the corresponding guest RAM backing. The ROM pointer is a
guest address, and publishing it alone provides no services at that address.
Call before guest execution with exclusive access. Interrupt-visible atomicity
and original pre-entry initialization order are outside this contract.

## Internal-floppy startup

After the internal drive supplies valid boot blocks, the standalone Mac
ROM and installed 286 additionally write the 16-bit Macintosh drive number
1 to BootDrive at $0210. The four-pointer initializer keeps its original
contract for other callers. The floppy initializer applies the same null
and short-window checks before publishing any of its five values.

Apple's final May 1985 Software Supplement, LoNumeric.Text (April 12),
places a two-byte boot-drive number after the clock longword. The published
1985 Inside Macintosh locates that longword at $020C (III-231), identifies
the internal drive as 1 (III-239), and specifies the drive-number input to
PBMountVol (II-103). Publishing the word before boot-block entry is the
project's compatibility inference. The [selected-disk trial](../development/system-disk-boot-drive-20261122.md)
tests that choice. [1985 supplement](https://www.vintagecomputer.ca/files/Apple/Macintosh/developer/MacSupplement-May.1985.pdf)
and [published Inside Macintosh](https://puyoman.net/documentation/Inside_Macintosh.pdf).
