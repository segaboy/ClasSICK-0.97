<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0195 - A04F accepted with no effect on both target adapters

2026-12-12; SPEC-0163 / SRC-0645 / TEST-0257. The native 68000 adapter
(`platform/mac128k/disk-startup.c`, `arch/m68k/disk-startup-reset.S`) publishes a
routine at trap slot $4F that is a single `rts`; the ROM dispatcher's own word test of D0
sets the flags and its own rule restores A0. The native 286 callback
(`platform/pc286/disk-startup.c`, `personality/system1/banked-services.c/.h`, token
`0x400038`, a new `cs_s1_banked_rdrvr_install_step` profile that is a superset of the
InitApplZone profile) enters the heap callback for the word, which checks the commit guard,
leaves D0 and every other register as found, sets the flags from D0's low word, advances
the program counter and writes only the trap-return frame the dispatcher always writes.
Patches win. Earlier profiles keep refusing the word as before. The disk-startup build
script and the disposable resource probe name the new step function. No third-party code
or protected payload was imported. Claude wrote and verified the change; human provenance
review and physical behavior remain separate.
[Builds, tests and limits](../../docs/development/system-disk-rdrvr-install-20261212.md).
