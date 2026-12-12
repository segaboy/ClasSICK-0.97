<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0251 - Paired InitFonts controls and disk continuation

2026-12-12; SPEC-0158 / IMPL-0189 / SRC-0640. Ten authored cold boots per target
pass on a Linux BootHush with a Linux developer build: a RAM routine owning the
trap, present (system and application heap), a RAM-patched first call followed by
the saved entry, absent, no memory, late read error, malformed length, corrupt
handle and call before InitResources, with D0-D1/A0-A1 and ResErr checked and
byte-identical guest state across the Mac ROM and the 286 runtime. A hosted
dispatcher test passes 214 checks under sanitizers; the GetResource core and
dispatcher tests, banked-services and banked-trap-set pass unchanged, and the
nine GetResource cases still pass on both targets after the shared-code refactor.
The InitResources, fork-reference, SetApplBase, resource-map, screen-size and
service-boundary regressions pass on the new build, and the installed-286
continuation test was updated for the native service. Three original-disk starts
per target return from InitFonts; the next request is SysError ($A9C9). These are
developer-build results; the pinned Windows qualification has not been run.
[Exact identities, commands, corrected test assumptions and limits](../../docs/development/system-disk-init-fonts-20261212.md).
