<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0171 - LoadSeg (`A9F0`) for the Mac startup profile

2026-12-13; SRC-0653 / IMPL-0203 / TEST-0265. A launched application reaches code in its other
segments through the jump table. An entry that has not been used is in the unloaded form
(SPEC-0032, SPEC-0168): a routine offset word, `3F3C` (push a word), the segment number and `A9F0`.
The caller's `JSR` lands on the `3F3C`, the segment number is pushed and `_LoadSeg` is called. The
service loads the segment, rewrites every entry its header names to the loaded form (segment number,
`4EF9`, the 32-bit address of the routine) and resumes at the loaded entry's `JMP`.

Shared core: `cs_launch_load_segment` in `personality/system1/startup-launch.c`.

| Situation | Effect |
| --- | --- |
| An unloaded entry of the launched application's own jump table, whose CODE resource is present and sound | the CODE resource is read into the application zone (one block, master pointer, reference record updated as for any loaded resource), every entry in the header's run becomes a loaded entry (address = payload + 4 + routine offset, SPEC-0168 L9), the heap cursor advances, and the caller continues at the loaded entry |
| The segment's resource is already resident (the preload attribute, or an earlier call) | the same block is reused: no allocation, the entries convert from it |
| Registers | every data and address register, A5 and A7 apart from the stack effect below, are as they were at the trap |
| Stack | the segment number is consumed: the routine starts with the return address of the call that reached the entry on top of the stack, as it would after a `JSR` that went straight to a loaded entry |
| Anything else | refused through the existing stop with no guest change (see L14) |

Decisions, all open and needing the owner:

* **L11** - the published text says the Segment Manager runs the entry's last six bytes and that the
  stack pointer then "points to the user return address". It does not spell out the segment number's
  fate. This service consumes it, which is the only reading under which a routine returns correctly.
* **L12** - the condition codes after the call are whatever the ROM's trap gateway hands the service
  (cleared in practice); only the status register's system byte (supervisor, mask) is preserved. The
  authored test compares only that byte.
* **L13** - a resource that is already resident is reused rather than reloaded, so a preload attribute
  on a CODE resource has the effect the published description of preloading implies.
* **L14** - the refusals: the entry is outside the jump table, not on an eight-byte boundary, not
  unloaded or names another segment than the one pushed; the segment number is zero or the file has
  no such CODE resource; the resource is in the system heap, too short, damaged or has a header that
  names rows outside the table or that do not include the caller's entry; another entry outside the run still
  waits for the same segment; the application zone has no room below `ApplLimit`; a read fails.
  Not served: `_UnloadSeg` (A9F1; whether its argument is the entry or the entry plus two is
  ambiguous in the published text), `_Chain`, `_ExitToShell`, purging or moving a segment (the bump
  allocator never frees), a second application, and `_LoadSeg` before `_Launch`.

The 286 does not serve `_LoadSeg`: its payload and near segment are unchanged. The
[receipt](../development/system-disk-launch-20261213.md) lists the checks.
