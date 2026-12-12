<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0191 - Data-fork Open and Close on both target adapters

2026-12-12; SPEC-0160 / SRC-0642 / TEST-0253. The decision is a small state
machine in `personality/system1/startup-open.c/.h`: `cs_startup_open_data` runs the
existing lookup and, for a found file whose request meets the admitted shape,
records the fork's start, logical and physical lengths and issues reference 32 in a
compact `cs_startup_data_fork` slot (the Mac RAM layout leaves no room for a full
directory entry, so a minimal entry is re-derived when a later service needs it).
`cs_startup_close_check` and `cs_startup_close_data` implement the Close rules. The
native 68000 adapter (`platform/mac128k/disk-startup.c`,
`arch/m68k/disk-startup-reset.S`) adds the `_Close` stub and request, registers it
at trap slot $01 and extends the data-fork branch of the existing Open request. The
native 286 callback (`platform/pc286/disk-startup.c`,
`personality/system1/banked-services.c/.h`, token `0x400020`) shares one function
for Open, OpenRF, GetEOF and Close; state is committed only after the guard check
passes, and a refused request changes nothing. Patches win; saved originals remain
callable. Unaccepted requests stop through the existing terminal. No third-party
code or protected payload was imported. Claude wrote and verified the change; human
provenance review and physical behavior remain separate.
[Builds, tests and limits](../../docs/development/system-disk-data-fork-20261212.md).
