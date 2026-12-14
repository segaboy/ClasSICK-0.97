<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0206 - Heap placement, seven Mac startup services and linked-function stack accounting

2026-12-14; SPEC-0179 to SPEC-0187 / SRC-0656 / TEST-0268. `personality/system1/startup-heap.h` holds the new zone constants and
`startup-heap.c`, `startup-launch.c`, `startup-zone.c` and `platform/mac128k/disk-startup.c` check the system zone's end where they
checked the application zone's start (SPEC-0179). In `platform/mac128k/disk-startup.c`: `cs_mac_set_appl_limit_request`,
`cs_mac_dispos_handle_request`, `cs_mac_te_init_request`, `cs_mac_init_dialogs_request`, `cs_mac_get_cursor_request` (through
`load_resource`) and `cs_mac_set_cursor_request`, each with a dispatch flag in the policy guard and a trap-table entry; the glue is in
`arch/m68k/disk-startup-reset.S` (SetApplLimit, DisposHandle, TEInit, InitAllPacks) and `disk-startup-get-resource.S` (InitDialogs,
GetCursor, SetCursor). `scripts/Build-DiskStartup.py` now compiles with `-ffunction-sections`, links with `--gc-sections` and counts only
linked functions against the stack reservation, and `arch/m68k/mac-rom.ld` keeps `.mount_stack` (SPEC-0187). The Mac-only files change
the Mac ROM; the 286 installer shares the zone constants, so its identity changes (payload 46,426 bytes, was 46,430; BSS 11,153) and
needs requalification. No third-party
code or protected payload was imported. Claude wrote and verified the change; human provenance review and physical behavior remain
separate. [Builds, tests and limits](../../docs/development/system-disk-event-frontier-20261214.md).
