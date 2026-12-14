<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0259 - Paired DetachResource controls and disk continuation

2026-12-12; SPEC-0165 / IMPL-0197 / SRC-0647. Five authored cold boots per target pass on
a Linux BootHush with a Linux developer build. They cover detaching a loaded resource (the
map's handle field becomes NIL, the master pointer and the block stay, argument popped,
ResErr 0), a second detach and a release of the detached handle (resNotFound, nothing else
changes), a reload of the detached resource under a new handle, a release followed by a
detach of the same handle, refusals for a NIL handle and a NewHandle block before and after
GetResource has cached the map (resNotFound each time), a RAM routine on slot `$192` that
owns the call while the saved native entry still detaches when called directly, and a call
before InitResources, which stops with guest state unchanged. Guest state is byte-identical
across the Mac ROM and the 286 runtime. Run against the previous build, which refuses
A992, the cases fail on the Mac. A hosted dispatcher test
(`tests/banked-detach-resource.c`, 256 checks, under sanitizers) covers profile gating, both
words under the new profile, patches, wrong directory targets, the disjoint thunk layout (a
negative control with the old token fails) and every refusal; the other hosted dispatcher
tests, the shared core test and the startup-heap test pass unchanged. The paired
disk-startup build suite (six shards), the earlier authored suites (GetResource, InitFonts,
SysError, data fork, NewHandle, InitApplZone, A04F and ReleaseResource), the InitResources,
fork-reference, SetApplBase, resource-map, service-boundary and 286-continuation
regressions pass on the new build, and the installer on a blank disk reproduces the
manifest. Three original-disk starts per target return from DetachResource; the disk then
requests the remaining `INIT` IDs 1 to 31 in order, detaching IDs 1 and 2, and asks for
`A44C` (CompactMem on the system heap), which the profile refuses. These are
developer-build results, labelled "with Detach and Release leaking"; the pinned Windows
qualification has not been run.
[Exact identities, commands and limits](../../docs/development/system-disk-detach-resource-20261212.md).
