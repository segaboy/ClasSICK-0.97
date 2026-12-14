<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0204 - InitGraf service and InitFonts after Launch

2026-12-13; SPEC-0172 / SPEC-0173 / SRC-0654 / TEST-0266. `personality/system1/startup-quickdraw.c/.h`
add the shared core `cs_quickdraw_init`, which validates its geometry and the spans it must not
overwrite and then writes the published globals with original placeholder patterns and cursor (SPEC-0172
Q1). On the Mac, `cs_mac_init_graf` in `arch/m68k/disk-startup-get-resource.S` and
`cs_mac_init_graf_request` in `platform/mac128k/disk-startup.c` check the call, take the pointer from
the stack and the application's A5 and stack base from low memory, and register slot `$06E` for the word
`A86E` only. The same file gains `resource_chain_context` and `application_lacks`, which let
`cs_mac_init_fonts_request` serve the call while the application's map is on top (SPEC-0173); two scratch
objects sit in the resource work section so the C stack bound is kept, and `startup-launch.c` passes a small
`launch_view` to its memory helpers instead of copying the whole input (no change in behavior; the 656 launch checks
pass). `scripts/Build-DiskStartup.py`
lists the new source and the checkpoint `init_graf_pc`. No third-party code or protected payload was
imported. Claude wrote and verified the change; human provenance review and physical behavior remain
separate. [Builds, tests and limits](../../docs/development/system-disk-init-graf-20261213.md).
