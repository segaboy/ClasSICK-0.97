<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0258 - Paired ReleaseResource controls and disk continuation

2026-12-12; SPEC-0164 / IMPL-0196 / SRC-0646. Four authored cold boots per target pass on
a Linux BootHush with a Linux developer build. They cover releasing a loaded resource
(master pointer cleared, the map's handle field and the heap otherwise unchanged, argument
popped, ResErr 0) and releasing it a second time; refusals for a NIL handle, a NewHandle
block before and after GetResource has cached the map (resNotFound each time, nothing else
changes); a RAM routine on slot `$1A3` that owns the call while the saved native entry
still releases when called directly; and a call before InitResources, which stops with
guest state unchanged. Guest state is byte-identical across the Mac ROM and the 286
runtime. Run against the previous build, which refuses A9A3, every case fails on the Mac.
A hosted dispatcher test (`tests/banked-release-resource.c`, 200 checks, under sanitizers)
covers profile gating, patches, wrong directory targets and every refusal; the shared core
test (`tests/startup-get-resource-core.c`, 806 checks) gained the record walk and the
handle-block check; the other hosted dispatcher tests and the startup-heap test pass
unchanged. The paired disk-startup build suite (six shards), the earlier authored suites
(GetResource, InitFonts, SysError, data fork, NewHandle, InitApplZone and A04F), the
InitResources, fork-reference, SetApplBase, resource-map, service-boundary and
286-continuation regressions pass on the new build, and the installer on a blank disk
reproduces the manifest. Three original-disk starts per target return from ReleaseResource;
the next request is GetResource of an `INIT` resource, after which the selected disk asks
for `A992`, which the profile refuses. These are developer-build results, labelled "with
ReleaseResource leaking"; the pinned Windows qualification has not been run.
[Exact identities, commands and limits](../../docs/development/system-disk-release-resource-20261212.md).
