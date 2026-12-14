<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0257 - Paired A04F acceptance controls and disk continuation

2026-12-12; SPEC-0163 / IMPL-0195 / SRC-0645. Three authored cold boots per target pass on
a Linux BootHush with a Linux developer build. They check acceptance only, never driver
installation: after allocations in both zones, a failed request and a switch of the
current zone to the system zone, three A04F calls with D0 low words of zero, negative and
positive change nothing (D0, A0, D1, A1, the memory-error word, TheZone and both
allocation cursors) and show the flags of a word test of D0; a RAM routine that owns slot
$4F runs in place of the acceptance; and a RAM routine on InitApplZone's slot does not
affect A04F. Guest state is byte-identical across the Mac ROM and the 286 runtime. Run
against the previous build, which refuses A04F, the first case fails. A hosted dispatcher
test (`tests/banked-rdrvr-install.c`, 318 checks, under sanitizers) covers profile gating,
patches, wrong directory targets and every refusal; the other hosted dispatcher tests and
the startup-heap test pass unchanged. The paired disk-startup build suite (six shards),
the earlier authored suites (GetResource, InitFonts, SysError, data fork, NewHandle and
InitApplZone), the InitResources, fork-reference, SetApplBase, resource-map,
service-boundary and 286-continuation regressions pass on the new build, and the
installer on a blank disk reproduces the manifest. Three original-disk starts per target
return from A04F; the next request is `A9A3`, which the profile refuses. These are
developer-build results, labelled "with A04F as a no-op scope boundary"; the pinned
Windows qualification has not been run.
[Exact identities, commands and limits](../../docs/development/system-disk-rdrvr-install-20261212.md).
