<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0254 - Paired NewHandle controls and disk continuation

2026-12-12; SPEC-0161 / IMPL-0192 / SRC-0643. Four authored cold boots per target
pass on a Linux BootHush with a Linux developer build: handles of an odd size, a
CLEAR size, zero length, SYS, and SYS plus CLEAR, with the fill bytes around each
CLEAR payload showing exactly which bytes are zeroed; exhaustion (a huge size, a
negative size, one byte too many once the master pointer is added, an exact fit
and then no room) with a NIL handle and an undisturbed heap; a RAM routine that owns
slot $22; and a RAM routine on NewPtr's slot that NewHandle ignores. D0's high word,
D1, A1, the memory-error word and the condition codes are checked, and guest state
is byte-identical across the Mac ROM and the 286 runtime. A hosted heap test
(`tests/startup-heap.c`, under sanitizers) covers the allocator, including every
boundary above; the five dispatcher tests pass unchanged. The paired disk-startup
build suite (including its NewPtr cases), the data-fork, GetResource, InitFonts and
SysError authored suites, and the InitResources, fork-reference, SetApplBase,
resource-map, screen-size, service-boundary and 286-continuation regressions pass on
the new build; the installer on a blank disk reproduces the manifest. Three
original-disk starts per target return from NewHandle; the next request is `A02C`,
which the profile refuses. These are developer-build results; the pinned Windows
qualification has not been run.
[Exact identities, commands and limits](../../docs/development/system-disk-new-handle-20261212.md).
