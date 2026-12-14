<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0201 - Launch core and Mac glue

2026-12-13; SPEC-0169 / SRC-0651 / TEST-0263. `personality/system1/startup-launch.c/.h`
(`cs_launch_prepare`) reads the named file's resource fork as a second resource file through the
existing map, locate and stream code, makes its map resident, builds the A5 world from segment 0
(`startup-segment.c`), loads segment 1 and converts its jump table rows, loads the preload
resources, and only then publishes the low-memory globals and heap cursors, so every failure leaves
guest state unchanged. `startup-resource-init.c` gained a flag that admits the preload attribute for
the new map, and `startup-get-resource.c` accepts it for a map attached by a launch; the System map
still refuses it. The Mac glue (`platform/mac128k/disk-startup.c`, `arch/m68k/disk-startup-get-resource.S`)
validates the call, runs the core on the private stack and loads the entry state with `rts`; the RESWORK
region of `mac-rom.ld` was extended for the launch variables and the staging map. The 286 runtime is
unchanged except that shared code grew by 66 bytes. No third-party code or protected payload was imported.
Claude wrote and verified the change; human provenance review and physical behavior remain separate.
[Builds, tests and limits](../../docs/development/system-disk-launch-20261213.md).
