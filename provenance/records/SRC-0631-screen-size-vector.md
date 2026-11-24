<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0631 - Screen-size vector and cursor service identities

Daniel K. Allen, *On Macintosh Programming: Advanced Techniques*,
Addison-Wesley, 1990, chapter 1, printed p. 20, lists `JScrnSize` at
`$0810`. It places `JScrnAddr` and `JInitCrsr` at the adjacent addresses
`$080C` and `$0814`. The published symbol table establishes those names
and locations. The result registers, memory outputs and stack convention
of the original Macintosh routine remain open. [Published edition](https://vintageapple.org/macprogramming/pdf/On_Macintosh_Programming_Advanced_Techniques_1990.pdf).

Apple's final Macintosh Software Supplement Update, distributed with the
July 2, 1985 developer letter, includes the June 14 Trap List. Its entries
for HideCursor and ShowCursor give trap words `$A852` and `$A853`.
These public interface identifiers distinguish two neighboring services
in the diagnostic observer. [Published supplement](https://www.vintagecomputer.ca/files/Apple/Macintosh/developer/MacSupplement-May.1985.pdf).

Apple's published *Inside Macintosh* (1985, SRC-0071), pp. I-114 and III-230,
identifies the System resource filename and the low-memory variable
`SysResName` at `$0AD8`. SRC-0617 records the later published boot-header
field widths. The selected disk's use of these interfaces was measured
separately. [Boot-header sources](SRC-0617-published-boot-header-fields.md) and
[original-disk trial](../../docs/development/system-disk-screen-vector-20261124.md).
