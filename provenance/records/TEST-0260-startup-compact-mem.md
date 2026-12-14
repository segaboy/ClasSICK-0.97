<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0260 - Paired CompactMem controls and disk continuation

2026-12-12; SPEC-0166 / IMPL-0198 / SRC-0648. Four authored cold boots per target pass on a
Linux BootHush with a Linux developer build. They cover both words in an empty zone
(the room equals what NewPtr would be offered), after a failed allocation (the
memory-error word returns to 0), after NewPtr and NewHandle blocks in each zone, with a
negative, zero and huge D0, with the system zone made current (the plain word then names
it), under a lowered ApplLimit and a limit below the cursor (D0 = 0, Z set), with every
other register, TheZone and the cursors unchanged, with a RAM routine on slot `$4C` owning
both words while NewPtr is untouched, and with a RAM routine on NewHandle while CompactMem
and NewPtr stay native. Guest state is byte-identical across the Mac ROM and the 286
runtime. Run against the previous build, which refuses A44C, the cases fail on the Mac. A
hosted dispatcher test (`tests/banked-compact-mem.c`, 590 checks, under sanitizers) covers
profile gating (a negative control that admits the words one profile early fails), both
words and every neighbouring flag combination, patches, wrong directory targets and every
refusal; a heap-core test covers the room calculation and refusals. The other hosted
dispatcher tests, the shared core test and the startup-heap test pass unchanged. The paired
disk-startup build suite (six shards), the earlier authored suites (GetResource, InitFonts,
SysError, data fork, NewHandle, InitApplZone, A04F, ReleaseResource and DetachResource), the
InitResources, fork-reference, SetApplBase, resource-map, service-boundary and
286-continuation regressions pass on the new build, and the installer on a blank disk
reproduces the manifest. Three original-disk starts per target return from CompactMem; the
disk then asks for BlockMove twice and for GetFileInfo (`A00C`), which the profile refuses.
These are developer-build results, labelled "with a bump allocator"; the pinned Windows
qualification has not been run.
[Exact identities, commands and limits](../../docs/development/system-disk-compact-mem-20261212.md).
