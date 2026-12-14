<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0198 - CompactMem on both target adapters

2026-12-12; SPEC-0166 / SRC-0648 / TEST-0260. The shared startup heap
(`personality/system1/startup-heap.c/.h`) gained `cs_startup_compact_mem`, which applies the
same zone and limit validation the NewPtr and InitApplZone paths use (now one static helper)
and returns the room left in the selected zone; it accepts only the words `A04C` and `A44C`.
The native 68000 adapter (`platform/mac128k/disk-startup.c`,
`arch/m68k/disk-startup-reset.S`) adds two stubs at trap slot `$4C`, one per word, that call a
C helper, clear the memory-error word, return the room in D0 and restore every other
register with the flags of a word test of D0. The native 286 callback
(`platform/pc286/disk-startup.c`, `personality/system1/banked-services.c/.h`, token
`0x400042`, a new `cs_s1_banked_compact_mem_step` profile that is a superset of the
DetachResource profile) performs the same steps in the heap callback that serves NewPtr,
with the same guarded memory-error write and without touching A0. Patches win, both words
read the same directory slot, and earlier profiles keep refusing them. The disk-startup
build script and the disposable resource probe name the new step function and the stub
symbols. No third-party code or protected payload was imported. Claude wrote and verified
the change; human provenance review and physical behavior remain separate.
[Builds, tests and limits](../../docs/development/system-disk-compact-mem-20261212.md).
