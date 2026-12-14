<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0182 - TEInit (`A9CC`) for the Mac startup profile

2026-12-14; SRC-0656 / IMPL-0206 / TEST-0268. `PROCEDURE TEInit`, no argument. Trap index `$1CC`. Published (SRC-0656): it allocates a
handle for the TextEdit scrap and sets up the private scrap (and some hook globals); the globals `TEScrpHandle` (`$AB4`) and
`TEScrpLength` (`$AB0`, a long of which the ROMs use the high word) hold the handle and the scrap's size.

The profile allocates one empty relocatable block (a zero-size handle: four bytes of master pointer and a two-byte block) in the
current zone, stores the handle at `$AB4`, clears the long at `$AB0` and sets `MemErr` to zero. The hook globals are left alone, and
no TextEdit routine is served, so any later TextEdit call is refused. An allocation that fails stops the profile with `$AB4`
untouched. Every register and the caller's flags are kept.
