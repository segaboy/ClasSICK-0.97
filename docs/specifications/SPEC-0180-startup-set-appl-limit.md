<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0180 - SetApplLimit (`A02D`) for the Mac startup profile

2026-12-14; SRC-0656 / IMPL-0206 / TEST-0268. `PROCEDURE SetApplLimit(zoneLimit: Ptr)`; the register form takes the limit in `A0`
and returns the result in `D0`. Trap index `$2D`. Published (SRC-0656): the call sets `ApplLimit` (`$130`), the zone can grow only up to
the byte before it, and a zone already past the limit is not cut back; Technical Notes IMERRATA02 and TN1070 add that it enforces a
minimum stack (`DefltStack`, 8 KB without Color QuickDraw) and silently lowers a limit that would leave less.

The profile serves it after `_Launch` only. The limit must be even. It is lowered to `CurStackBase` (`$908`) minus 8 KB, the stack
`_Launch` reserves (SPEC-0171), when it is higher. A limit below the allocator's cursor is refused through the stop with no guest
byte changed, because the profile cannot model a zone that already extends past its limit. A served call stores the limit in
`$130`, sets `MemErr` to zero and returns `noErr` in `D0` (all 32 bits); every other register and the caller's `X` flag are kept
and `N`/`Z` follow `D0.W`. The new limit bounds the application zone's allocations exactly as `$130` always did.
