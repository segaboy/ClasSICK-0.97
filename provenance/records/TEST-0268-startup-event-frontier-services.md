<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0268 - Checks for the heap placement and the seven Mac startup services

2026-12-14; SPEC-0179 to SPEC-0187 / IMPL-0206 / SRC-0656. `tests/startup-mac-services.S` and `scripts/Test-StartupMacServices.py`
hold nine authored Mac cases: DisposHandle of NIL twice (flags, registers, `MemErr`, the allocator's cursor) and of a live handle
(refused), TEInit in the application and the system zone (handle, master pointer, `$AB0`, the next block) and with no room (refused,
`$AB4` untouched), InitDialogs (the argument reaches `$A8C`, NIL clears it, SP restored), InitAllPacks (every register, the flags and
`$A8C` unchanged), SetCursor (the 68 bytes at `$844`, the 148-byte span around them otherwise untouched) and its two refusals (odd
record, record overlapping `TheCrsr`). Four deliberate defects (an allocator offset, a register sentinel, the sentinel span and the cursor
bytes) are each caught.

`tests/startup-launch.S` and `scripts/Test-StartupLaunch.py` now hold 29 authored applications: the four new ones are `appl-limit`
(flags, registers, `ApplLimit` after a lower request, a NewPtr that fits under the old limit and fails under the lowered one, a request
far above the stack clamped to `CurStackBase` minus 8 KB and the same NewPtr then succeeding), `appl-limit-odd`, `appl-limit-low` (both
refused) and `get-cursor` (an application cursor, a System-file cursor, a repeat, a `sysHeap` cursor and an absent ID). All 29 pass on
the Mac; on the 286 the authored applications stop at the refused launch as before.

Every address literal of the old layout in the existing tests was updated by hand (`startup-heap`, `startup-zone`,
`startup-resource-map` hosted tests and the authored NewPtr, NewHandle, InitApplZone, CompactMem, RDrvrInstall, GetResource,
InitFonts, mount and launch callers). On the selected disk the request order now continues past `_LoadSeg` of segments 2 and 3 and
`_GetResource` through `_SetApplLimit`, `_NewHandle` with a negative size, `_DisposHandle` of NIL, `_TEInit`, `_InitDialogs`,
`_InitAllPacks`, `_GetCursor`, `_SetCursor` and `_ShowCursor`, then stops at `_EventAvail` (`A971`), which is not served. Developer-build
results (Linux BootHush and compilers); the pinned Windows qualification has not been run.
[Exact identities, commands and limits](../../docs/development/system-disk-event-frontier-20261214.md).
