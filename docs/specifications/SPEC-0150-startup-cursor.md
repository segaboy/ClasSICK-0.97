<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0150 - Cursor nesting before graphics initialization

Both developer targets accept `$A852` (HideCursor) and `$A853` (ShowCursor).
Use the guest's big-endian signed word at `$08D0` as the counter. A hide
decrements it and a show increments it up to zero. Both procedures take
no arguments or result. [Documented interfaces and full drawing behavior](../../provenance/records/SRC-0632-startup-cursor-level.md).

The startup environment has no drawn cursor or saved background. Seed the
level to −1 for this profile. Saturate a hide at −32768. Treat a corrupt
positive level as zero before applying the requested operation. These
boundary choices are project behavior. The visible cursor bitmap, its
background, cursor movement and InitCursor remain separate work.

GetTrapAddress on slots `$52` and `$53` returns callable handlers.
SetTrapAddress may replace either. The default handler calls the live
longword at `$0800` or `$0804`, initially the target's native level
operation. Saved directory handlers follow changes to those hooks. A saved
level operation remains directly callable. Native handlers preserve the
general registers, condition codes and caller's stack on ordinary return.
A guest patch receives a subroutine return address and controls its own
register results. This specification covers the two ordinary Toolbox
words, the active startup memory map and supported guest execution mode.
