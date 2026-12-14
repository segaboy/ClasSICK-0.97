<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0166 - CompactMem ($A04C, $A44C) in the startup profile

2026-12-12; SRC-0648 / IMPL-0198 / TEST-0260. This extends the disk-startup developer
profile only, on top of DetachResource (SPEC-0165), ReleaseResource (SPEC-0164), the A04F
scope boundary (SPEC-0163), InitApplZone (SPEC-0162), NewHandle (SPEC-0161) and the
startup heap (SPEC-0146).

`FUNCTION CompactMem(cbNeeded: Size): Size` is an OS trap, slot `$4C`. The caller puts the
number of bytes it wants room for in D0 and the trap returns, in D0, the size of the largest
block that could be allocated after compaction. The routine slides unlocked relocatable
blocks together, stops at nonrelocatable or locked blocks, never purges and never allocates.
It acts on the current zone; setting bit 10 of the trap word (`A44C`, `_CompactMem ,SYS`)
selects the system zone instead.

| Situation | Effect |
| --- | --- |
| `A04C` | D0 becomes the room left in the current zone (TheZone at `$118`): its end less the allocation cursor, 0 when the cursor is at or past the end; the memory-error word at `$0220` becomes 0 |
| `A44C` | the same for the system zone, whatever TheZone says |
| D0 on entry (the size wanted, `$800000` for "the whole zone", or any other value) | ignored; the result is the same for every value |
| A zone with room (a fresh application zone `$1A700 - $10080`, the system zone `$10000 - $A080` before use) | the result is exactly the size a NewPtr in that zone would be offered |
| A full zone, or an application limit (ApplLimit `$130`) at or below the cursor | D0 = 0, the Z flag set |
| Every register but D0 | kept, A0 included; only D0 changes |
| Condition codes | a word test of D0's low word (Z when it is 0, N when bit 15 is set, V and C clear, X kept) |
| The zone itself | unchanged: the cursors, TheZone, ApplLimit and every block are untouched, nothing is moved, purged or allocated |
| `A24C`, `A64C`, `A84C`, `A14C` and every other flag combination or neighbouring slot | refused through the existing stop with guest state unchanged |
| A RAM patch on slot `$4C` | the patch runs in place of the service for both words and owns the registers; NewPtr, NewHandle and InitApplZone keep their own slots |
| Earlier profiles | refuse both words exactly as before |

The startup allocator is a bump allocator: it never frees and has no block headers, so
there is no fragmentation and no relocatable block that could move. Compaction therefore
has nothing to do, and the largest block that could be allocated is simply the room left in
the zone, which is also what the existing NewPtr rule uses (a request succeeds when its size
does not exceed the limit less the cursor). Apple's page lists noErr as the only result
code, so the memory-error word is 0 on every call.

The Mac directory publishes a native ROM entry at slot `$4C`. The installed 286 publishes
native token `$400042`, served by the callback that already serves NewPtr, NewHandle,
InitApplZone and A04F, and its banked dispatcher admits the two words only in the profile
that publishes that token (a superset of the DetachResource profile). The token has no thunk
bytes, like the NewPtr token: the call is made by trap word, so the disjoint-thunk check
(SPEC-0165) is unaffected.

Decisions encoded here and open for the owner: C1, the argument is ignored because nothing
can be compacted and the answer does not depend on it; C2, the result is the zone's remaining
capacity (the size NewPtr would accept) rather than a smaller figure that allows for master
pointers or alignment; C3, only the two words with the plain and SYS flags are served and
every other flag is refused instead of being given a meaning; C4, the memory-error word is
cleared even when the zone is full, since CompactMem itself did not fail. Results that rely
on these rules say "with a bump allocator". The
[receipt](../development/system-disk-compact-mem-20261212.md) separates authored callers from
the selected-disk observation. No physical or complete System/Finder compatibility claim
follows.
