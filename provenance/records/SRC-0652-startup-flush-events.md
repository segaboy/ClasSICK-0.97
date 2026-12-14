<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0652 - FlushEvents published interface

2026-12-13. Apple's published *Inside Macintosh: Toolbox Essentials*, Event Manager reference
(`FlushEvents`): the event mask is in the low word of D0 and the stop mask in its high word; the call
removes events matching the mask from the queue, stops at an event matching the stop mask, and
returns 0 in the low word of D0 if all matching events were removed, otherwise the code of the event
that stopped the removal. Events that do not match the mask are left alone, and with no events queued
nothing is removed. The text does not say what D0's high word holds on exit (decision F6 in SPEC-0170).
The trap word `A032` comes from Apple's published trap list.

Search results for this call listed Apple's ROM source mirror and Usenet excerpts, and one excerpt
quoted text from a change log in that mirror. None was opened, nothing from them was used, and no
decision depends on them. No Apple or Microsoft code, ROM or media instruction bytes, disassembly or
emulator code informed the implementation.

Claude (Sonnet 5.5) wrote and tested the change from original project code and authored byte
fixtures, working in a Linux developer environment.
[Canonical receipt](../../docs/development/system-disk-launch-20261213.md).
