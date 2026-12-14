<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0197 - DetachResource on both target adapters

2026-12-12; SPEC-0165 / SRC-0647 / TEST-0259. The shared core
(`personality/system1/startup-get-resource.c/.h`) already walks the cached map's reference
records (`cs_startup_get_find_record`, IMPL-0196). The native 68000 adapter
(`platform/mac128k/disk-startup.c`, `arch/m68k/disk-startup-get-resource.S`) shares its
ReleaseResource routine with the new one, which publishes a routine at trap slot `$192`: it
finds the handle in the cached map, clears the record's handle field instead of the master
pointer, sets the memory-error word and moves the return address up over the argument. The
native 286 callback (`platform/pc286/disk-startup.c`,
`personality/system1/banked-services.c/.h`, token `0x40003e`, a new
`cs_s1_banked_detach_resource_step` profile that is a superset of the ReleaseResource
profile) performs the same steps with guarded reads and writes and the caller-PC move for a
saved-entry call. Patches win, each word reads its own directory slot, and earlier profiles
keep refusing the word. A hosted check requires the 286's thunk tokens to own disjoint byte
ranges. The disk-startup build script and the disposable resource probe name the new step
function. No third-party code or protected payload was imported. Claude wrote and verified
the change; human provenance review and physical behavior remain separate.
[Builds, tests and limits](../../docs/development/system-disk-detach-resource-20261212.md).
