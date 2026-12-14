<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0184 - InitAllPacks (`A9E6`) for the Mac startup profile

2026-12-14; SRC-0656 / IMPL-0206 / TEST-0268. `PROCEDURE InitAllPacks`, no argument. Trap index `$1E6`. Published (SRC-0656): it loads
the packages into memory. The profile serves no package routine, so no package can be called and none is loaded: the call is accepted
with no effect. No register, flag or memory byte changes.
