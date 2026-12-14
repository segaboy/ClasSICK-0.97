<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0196 - ReleaseResource on both target adapters

2026-12-12; SPEC-0164 / SRC-0646 / TEST-0258. The shared core
(`personality/system1/startup-get-resource.c/.h`) gained `cs_startup_get_find_record`, which
walks the reference records of the cached resource map in file order and stops at the
first the caller accepts, and `cs_startup_get_handle_inside`, which checks that a handle
block is even and lies wholly inside allocated heap. The native 68000 adapter
(`platform/mac128k/disk-startup.c`, `arch/m68k/disk-startup-get-resource.S`) publishes a
routine at trap slot `$1A3` that reads the handle from the frame, finds it in the cached
map, clears its master pointer, sets the memory-error word and moves the return address up
over the argument. The native 286 callback (`platform/pc286/disk-startup.c`,
`personality/system1/banked-services.c/.h`, token `0x40003a`, a new
`cs_s1_banked_release_resource_step` profile that is a superset of the A04F profile)
performs the same steps with guarded reads and writes and the caller-PC move for a
saved-entry call. Patches win, and earlier profiles keep refusing the word. The
disk-startup build script and the disposable resource probe name the new step function. No
third-party code or protected payload was imported. Claude wrote and verified the change;
human provenance review and physical behavior remain separate.
[Builds, tests and limits](../../docs/development/system-disk-release-resource-20261212.md).
