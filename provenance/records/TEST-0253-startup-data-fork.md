<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0253 - Paired data-fork Open/Close controls and disk continuation

2026-12-12; SPEC-0160 / IMPL-0191 / SRC-0642. Eight authored cold boots per target
pass on a Linux BootHush with a Linux developer build: open, close, reopen and
close again; an Open with no buffer; an Open of an empty data fork; a second Open
while the slot is live (refused); a buffer pointer outside guest RAM (refused);
write permission (refused); Close of a never-opened, zero and unknown reference
(rfNumErr), then the right reference, then an already closed one; and a RAM routine
that owns `_Close` while the saved native entry still closes for real. Registers,
condition codes and every untouched parameter-block field are checked, and guest
state is byte-identical across the Mac ROM and the 286 runtime. The paired
disk-startup build suite (92 cold cases, including the earlier Open controls),
the five hosted dispatcher tests (212, 214, 183, 619,707 and 701,974 checks under
sanitizers), the GetResource, InitFonts and SysError authored suites, and the
InitResources, fork-reference, SetApplBase, resource-map, screen-size,
service-boundary and 286-continuation regressions pass on the new build; the
installer on a blank disk reproduces the manifest. Three original-disk starts per
target return from the data-fork Open and Close; the next request is `A722`, which
the profile refuses. These are developer-build results; the pinned Windows
qualification has not been run.
[Exact identities, commands and limits](../../docs/development/system-disk-data-fork-20261212.md).
