<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0192 - NewHandle on both target adapters

2026-12-12; SPEC-0161 / SRC-0643 / TEST-0254. The allocation is
`cs_startup_new_handle` in `personality/system1/startup-heap.c`: it validates the
NewHandle word, adds the four master-pointer bytes (and the two-byte minimum for a
zero size) to the request, and reuses `cs_startup_new_ptr`'s cursor, zone and
exhaustion rules, so NewPtr, GetResource and NewHandle draw from the same
cursors. The native 68000 adapter (`platform/mac128k/disk-startup.c`,
`arch/m68k/disk-startup-reset.S`) adds four stubs at trap slot $22 that push the
flagged word and join NewPtr's existing entry, writes the master pointer, and
zeroes the payload for CLEAR. The native 286 callback
(`platform/pc286/disk-startup.c`, `personality/system1/banked-services.c/.h`,
token `0x400034`, a new `cs_s1_banked_new_handle_step` profile) shares NewPtr's
callback: it preflights the master-pointer and payload writes, commits only after
the guard check, and publishes the handle in A0. Patches win. Earlier profiles keep
refusing the words as before. No third-party code or protected payload was
imported. Claude wrote and verified the change; human provenance review and
physical behavior remain separate.
[Builds, tests and limits](../../docs/development/system-disk-new-handle-20261212.md).
