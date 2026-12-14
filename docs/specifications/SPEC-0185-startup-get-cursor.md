<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0185 - GetCursor (`A9B9`) for the Mac startup profile

2026-12-14; SRC-0656 / IMPL-0206 / TEST-0268. `FUNCTION GetCursor(cursorID: INTEGER): CursHandle`. Trap index `$1B9`. Frame at the
original SP: the return address (4), the cursor ID (2) and the four-byte result slot. Published (SRC-0656): it returns a handle to the
`CURS` resource with that ID, reading it into memory if necessary, and NIL when the resource cannot be read.

The profile serves it as `_GetResource` of type `CURS` (SPEC-0157, SPEC-0177): the application's map first and then the System file's,
a `sysHeap` resource in the system zone, the same handle on a second call, NIL with `ResErr` -192 (`resNotFound`) for an absent ID,
and the same refusals. It decodes no cursor image and shows nothing.
