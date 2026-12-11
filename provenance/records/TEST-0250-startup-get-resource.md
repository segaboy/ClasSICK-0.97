<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0250 - Paired GetResource controls and disk continuation

2026-12-11; SPEC-0157 / IMPL-0188 / SRC-0639. Nine authored cold boots per
target pass on a Linux BootHush with a Linux developer build: absent, present
(system and application heap), memory full, patched, late read error, malformed
length, corrupt handle and call before InitResources, with byte-identical guest
state across the Mac ROM and the 286 runtime. A hosted core test passes 781 checks
under sanitizers. The InitResources, fork-reference, SetApplBase and resource-map
regressions pass on the new build. Three original-disk starts per target pass this
service; the next unimplemented request is InitFonts. These are developer-build
results; the pinned Windows qualification has not been run.
[Exact identities, commands, corrected test assumptions and limits](../../docs/development/system-disk-get-resource-20261211.md).
