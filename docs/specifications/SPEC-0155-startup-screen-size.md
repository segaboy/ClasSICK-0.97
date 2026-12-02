<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0155 - Screen dimensions during Macintosh 128K disk startup

At handoff, the normal Mac and installed 286 publish a callable, replaceable
68k address in the longword JScrnSize at $0810. The saved entry remains
callable through a RAM hook. The 286 maps this leaf for reading and
execution and keeps the low-memory vector writable.

| Offset from entry SP | Caller supplies | Entry writes |
| --- | --- | --- |
| 0 | Return address | Resumes at that address |
| 4 | Pointer to an aligned writable word | 342 pixels, inferred height |
| 8 | Pointer to a separate aligned writable word | 512 pixels, observed width |

The output words must be outside the active call frame. The callee removes
the two pointer arguments and returns with SP advanced by 12 bytes from
entry. It preserves D0-D7 and A0-A6. Condition codes are unspecified.
The caller owns the conversion from width to bytes per row.

The first destination's meaning and size remain provisional. The selected
disk places it in an eight-byte scratch area. Its observed use of the
second destination and stack balance constrain the other parts of this
contract. [Published interfaces](../../provenance/records/SRC-0637-startup-screen-size.md)
and [boot trials](../development/system-disk-screen-size-20261202.md).
