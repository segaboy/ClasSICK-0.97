<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0205 - InitWindows, MoreMasters, zone records, GetResource chain and Scrap Manager services

2026-12-13; SPEC-0174 to SPEC-0178 / SRC-0655 / TEST-0267. Four new Mac-only cores and their glue. `personality/system1/startup-window.c/.h`
(`cs_window_init`) validates its geometry and writes the Window Manager port, three region handles, five low-memory
globals and the placeholder desktop (SPEC-0174 W1); `startup-zone.c/.h` (`cs_startup_zone_records`) writes the two zone
records (SPEC-0176); `startup-scrap.c/.h` holds the scrap record's field logic (SPEC-0178). In
`platform/mac128k/disk-startup.c`, `cs_mac_init_windows_request`, `cs_mac_more_masters_request` and
`scrap_request` (with the wrappers `cs_mac_info_scrap_request` and `cs_mac_zero_scrap_request`) check each call and
take memory from the shared allocator; `load_resource` now searches the application's map first (SPEC-0177) and its
map-end bound compares with the system zone's cursor. The glue is in `arch/m68k/disk-startup-get-resource.S` and the
build script lists the new sources and the checkpoints `info_scrap_pc`, `zero_scrap_pc` and `load_seg_pc`.

Three build facts follow from this work. The startup stack bound is the sum of all C frames (5,120 bytes), so the services
share one allocator reply and the chain's locate plan sits in the resource work section, which brought the sum to
5,004 (5,076 in the resource-probe build). The resource work section grew from `$1000` to `$1400` bytes and the ROM's
variables now begin at `$BAC` because `MBarHeight` (`$BAA`) belongs to the guest (SPEC-0174). All new code is in
Mac-only files, so the 286 installer's identity digest did not change. No third-party code or protected payload was
imported. Claude wrote and verified the change; human provenance review and physical behavior remain separate.
[Builds, tests and limits](../../docs/development/system-disk-init-windows-20261213.md).
