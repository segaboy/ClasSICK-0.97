<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0207 - Event Manager null event, window-port, QuickDraw port, region and text-setting services

2026-12-14; SPEC-0188 to SPEC-0192 / SRC-0657 / TEST-0269. In `platform/mac128k/disk-startup.c`: `cs_mac_get_next_event_request` (both event
traps), `cs_mac_get_wmgr_port_request`, `cs_mac_open_port_request`, `cs_mac_set_port_request`, `cs_mac_get_port_request` (with `port_cell`, which finds
thePort the way `_InitWindows` does), `cs_mac_new_rgn_request`, `cs_mac_rect_rgn_request`, `cs_mac_set_rect_rgn_request` and
`cs_mac_text_{font,face,mode,size}_request`, each with a dispatch flag in the policy guard and a trap-table entry. The shared core is
`cs_quickdraw_open_port` in `personality/system1/startup-quickdraw.c` (the window core `cs_window_init` still writes its own port, the same record: they
should be merged when that code is next changed). The glue is three macros in `arch/m68k/disk-startup-get-resource.S`: `one_long_argument`,
`procedure_arguments` (a procedure with N argument bytes) and the NewRgn and GetNextEvent routines. No third-party code or protected payload was imported.
Claude wrote and verified the change; human provenance review and physical behavior remain separate.
[Builds, tests and limits](../../docs/development/system-disk-text-frontier-20261214.md).
