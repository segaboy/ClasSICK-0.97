<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0164 - ReleaseResource ($A9A3) in the startup profile

2026-12-12; SRC-0646 / IMPL-0196 / TEST-0258. This extends the disk-startup developer
profile only, on top of the A04F scope boundary (SPEC-0163) and GetResource (SPEC-0154).

`PROCEDURE ReleaseResource(theResource: Handle)` is Toolbox trap slot `$1A3`. The caller
pushes the four-byte handle and the trap pops it; nothing is returned in a register.

| Situation | Effect |
| --- | --- |
| Handle was returned by GetResource (it appears in a reference record of the cached resource map) | the handle's master pointer is set to NIL; the reference record keeps its handle field; ResErr becomes 0; the argument is popped |
| The same handle again | the same effect (it is idempotent): master pointer still NIL, ResErr 0 |
| NIL, an odd value, a block from NewHandle or any other value that no reference record holds | nothing changes except ResErr, which becomes resNotFound (-192); the argument is popped |
| Called before any GetResource has run (no resource handle can exist) | resNotFound (-192), nothing else changes |
| Called before InitResources ran (no map at all) | the profile stops through the existing refusal terminal with guest state unchanged, as GetResource does |
| A RAM patch on slot `$1A3` | the patch runs in place of the service and owns the argument; the saved native entry, called directly, releases as above and moves its own return address |

The bump allocator never frees: the released block stays allocated and both zone cursors
are unchanged, so the memory is leaked rather than reused. ReleaseResource writes nothing
else: the map, other handles, the resource data bytes, the memory-error word at `$0220`
(except the ResErr word at `$0A60`), TheZone and the allocation cursors are untouched. A
reference record whose resource attributes the profile does not support never reaches a
handle (GetResource refuses it first), so the attribute rules for released resources are
not exercised here.

A later GetResource for a released resource would find a NIL master pointer behind the
cached handle. Reloading is not implemented: the existing refusal ("corrupt resident
handle") stops the profile instead of reading the medium again. Nothing in the selected
disk's startup is known to need it.

The Mac directory publishes a native ROM entry at slot `$1A3`. The installed 286 publishes
native token `$40003A`, served by the callback that serves GetResource, and its banked
dispatcher admits the word only in the profile that publishes that token (a superset of
the A04F profile). Earlier profiles refuse A9A3 exactly as before.

Decisions encoded here and open for the owner: R1, a second release of the same handle
succeeds rather than failing (Apple's text does not say; the handle is still in the map);
R2, a block from NewHandle is "not a resource handle" and gets resNotFound; R3, the
memory is leaked and not reclaimed, because the startup allocator has no free; R4, no
reload after release. If R1 is rejected the profile can refuse a handle whose master
pointer is already NIL; nothing else depends on it. Results that rely on these rules say
"with ReleaseResource leaking". The [receipt](../development/system-disk-release-resource-20261212.md)
separates authored callers from the selected-disk observation. No physical or complete
System/Finder compatibility claim follows.
