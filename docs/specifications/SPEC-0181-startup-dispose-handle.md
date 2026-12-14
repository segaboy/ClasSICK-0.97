<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0181 - DisposHandle (`A023`) of NIL for the Mac startup profile

2026-12-14; SRC-0656 / IMPL-0206 / TEST-0268. `PROCEDURE DisposeHandle(h: Handle)`, `A0` = handle, `D0.W` = result. Trap index `$23`.
Published (SRC-0656): the result codes are `noErr` and `memWZErr`; the published result-code tables list `nilHandleErr` (-109) as an
illegal operation on a NULL handle; published guidance describes disposing of the NIL that a failed allocation returned as safe.

The profile has no block release yet, so only a NIL handle is served: `MemErr` and `D0` become -109 (sign-extended), nothing else
changes (the allocator's cursor, every other register, `A0`, the caller's `X` flag; `N`/`Z` follow `D0.W`). Any other handle is
refused through the stop with no guest byte changed. The selected disk's Finder calls it with NIL straight after an allocation
that failed with `memFullErr` (a negative size).
