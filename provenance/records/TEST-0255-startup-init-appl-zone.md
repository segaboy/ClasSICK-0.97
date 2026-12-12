<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0255 - Paired InitApplZone controls and disk continuation

2026-12-12; SPEC-0162 / IMPL-0193 / SRC-0644. Four authored cold boots per target
pass on a Linux BootHush with a Linux developer build: a reset after blocks in
both zones, a failed request and a switch of the current zone to the system zone
(the application cursor returns to the zone's start, the system cursor keeps its place,
TheZone returns to the application zone and the memory-error word clears); a lowered
ApplLimit that still bounds the zone after the reset, with exhaustion forgotten and a
repeated call changing nothing; a RAM routine that owns slot $2C and runs in place of
the service (the cursor is not reset); and a RAM routine on NewHandle's slot that
InitApplZone ignores. D0's high word, A0, D1, A1, the memory-error word, TheZone and
the condition codes are checked, and guest state is byte-identical across the Mac ROM
and the 286 runtime. A hosted heap test (`tests/startup-heap.c`, under sanitizers)
covers the cursor reset, and a hosted dispatcher test
(`tests/banked-init-appl-zone.c`, 258 checks) covers profile gating, patches, wrong
directory targets and every refusal; the five older dispatcher tests pass unchanged.
The paired disk-startup build suite, the NewHandle, data-fork, GetResource, InitFonts
and SysError authored suites, and the InitResources, fork-reference, SetApplBase,
resource-map, screen-size, service-boundary and 286-continuation regressions pass on
the new build; the installer on a blank disk reproduces the manifest. Three
original-disk starts per target return from InitApplZone; the next request is `A04F`,
which the profile refuses. These are developer-build results; the pinned Windows
qualification has not been run.
[Exact identities, commands and limits](../../docs/development/system-disk-init-appl-zone-20261212.md).
