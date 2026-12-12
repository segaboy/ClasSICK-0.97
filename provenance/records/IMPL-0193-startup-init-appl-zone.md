<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0193 - InitApplZone on both target adapters

2026-12-12; SPEC-0162 / SRC-0644 / TEST-0255. The reset is `cs_startup_init_appl_zone`
in `personality/system1/startup-heap.c`: it returns the application cursor to its
initial value and touches nothing else. The native 68000 adapter
(`platform/mac128k/disk-startup.c`, `arch/m68k/disk-startup-reset.S`) publishes a
stub at trap slot $2C that calls a small C helper, which resets the cursor, stores
the application zone as TheZone and clears the memory-error word, then returns with
every register but D0's low word preserved. The native 286 callback
(`platform/pc286/disk-startup.c`, `personality/system1/banked-services.c/.h`, token
`0x400036`, a new `cs_s1_banked_init_appl_zone_step` profile) extends the branch that
already serves SetApplBase: it preflights the memory-error and TheZone writes,
commits only after the guard check, then stores both and resets the cursor. Patches
win. Earlier profiles keep refusing the word as before. No third-party code or
protected payload was imported. Claude wrote and verified the change; human
provenance review and physical behavior remain separate.
[Builds, tests and limits](../../docs/development/system-disk-init-appl-zone-20261212.md).
