<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0165 - DetachResource ($A992) in the startup profile

2026-12-12; SRC-0647 / IMPL-0197 / TEST-0259. This extends the disk-startup developer
profile only, on top of ReleaseResource (SPEC-0164), the A04F scope boundary (SPEC-0163)
and GetResource (SPEC-0157).

`PROCEDURE DetachResource(theResource: Handle)` is Toolbox trap slot `$192`. The caller
pushes the four-byte handle and the trap pops it; nothing is returned in a register.
Detaching a resource takes the handle out of the Resource Manager's bookkeeping but leaves
the memory and the handle itself alone.

| Situation | Effect |
| --- | --- |
| Handle was returned by GetResource (it is the handle field of a reference record in the cached resource map) | that record's handle field becomes NIL; the master pointer, the block and its bytes are untouched; ResErr becomes 0; the argument is popped |
| The same handle again, or a ReleaseResource of it after the detach | the map no longer holds it, so it is "not a resource handle": nothing changes except ResErr, which becomes resNotFound (-192) |
| ReleaseResource of a handle, then DetachResource of the same handle | the record still holds the handle, so the detach succeeds: record handle NIL, master pointer unchanged (already NIL), ResErr 0 |
| NIL, an odd value, a block from NewHandle or any value that no reference record holds | nothing changes except ResErr, which becomes resNotFound (-192); the argument is popped |
| Called before any GetResource has run (no resource handle can exist) | resNotFound (-192), nothing else changes |
| Called before InitResources ran (no map at all) | the profile stops through the existing refusal terminal with guest state unchanged, as GetResource does |
| A RAM patch on slot `$192` | the patch runs in place of the service and owns the argument; the saved native entry, called directly, detaches as above and moves its own return address |
| A later GetResource of a detached resource | the record's handle is NIL, so the resource is loaded again into a new block under a new handle; the old block and handle stay allocated and valid (the allocator cannot free) |

The bump allocator never frees and Detach releases nothing, so both zone cursors are
unchanged by the call itself; only a reload allocates. DetachResource writes nothing else:
the other records, the resource data, the memory-error word at `$0220` (only the ResErr
word at `$0A60` changes), TheZone and the allocation cursors are untouched.

Apple's page lists the result codes noErr, resNotFound and resAttrErr but does not say
which case produces which. The profile gives resNotFound to a handle that is not a
resource handle. resAttrErr belongs to a resource whose `resChanged` attribute is set; the
profile never sets that attribute (nothing writes a resource back), so the code is not
reachable here and is never returned.

The Mac directory publishes a native ROM entry at slot `$192`. The installed 286 publishes
native token `$40003E`, served by the callback that serves GetResource and ReleaseResource,
and its banked dispatcher admits the word only in the profile that publishes that token (a
superset of the ReleaseResource profile, which keeps its own slot and token). Earlier
profiles refuse A992 exactly as before. Saved-entry tokens that serve guest-visible thunk
bytes must be at least four bytes apart: the first choice, `$40003C`, lay inside
ReleaseResource's thunk and fetched its RTS, so a direct call did nothing. A hosted check now
requires every thunk range to be disjoint.

Decisions encoded here and open for the owner: T1, a handle that is not a resource handle
gets resNotFound (Apple's text lists the code without pairing it); T2, a detached handle is
no longer a resource handle, so Release or Detach of it afterwards gets resNotFound; T3, a
later GetResource reloads under a new handle and the old block is leaked; T4, a handle
released earlier can still be detached because the map still holds it (as R1 in SPEC-0164).
Results that rely on these rules say "with Detach and Release leaking". The
[receipt](../development/system-disk-detach-resource-20261212.md) separates authored callers
from the selected-disk observation. No physical or complete System/Finder compatibility
claim follows.
