<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0269 - Checks for the event, port, region and text-setting services

2026-12-14; SPEC-0188 to SPEC-0192 / IMPL-0207 / SRC-0657. `tests/startup-mac-services.S` and `scripts/Test-StartupMacServices.py` gain seven authored
Mac cases (16 in all): `event` (EventAvail and GetNextEvent: FALSE, a null event at the Ticks and Mouse values the caller set, registers, flags and
stack), `event_odd`, `event_low` and `event_mouse` (refused with the record untouched), `wmgr` (GetWMgrPort) and `wmgr_noport`, `wmgr_odd` (refused).
`tests/startup-launch.S` and `scripts/Test-StartupLaunch.py` gain a tenth application with six cases (35 in all): `port-services` (InitGraf, OpenPort,
GetPort, NewRgn, RectRgn, SetRectRgn twice, the four Text calls, InitWindows, GetWMgrPort, SetPort and GetPort: the port record byte for byte from the
InitPort table, both region blocks, the allocator's cursor, the empty region, a rectangle and an empty rectangle, the text fields, registers and flags
after OpenPort and after the Text calls, the stack) and the refusals `port-nograf`, `port-odd`, `port-text-nothing`, `port-bad-region` and
`port-no-window-port`. `tests/startup-quickdraw.c` gains 34 checks of `cs_quickdraw_open_port` (130 in all). On the Mac every case passes; on the 286 the
authored applications stop at the refused launch as before. A changed expected value in `event` (the modifiers) and in `port-services` (the text size)
is caught. The selected disk, the launch suite, the frozen ServiceBoundary, InitResources, ForkReference, SetApplBase and PC286InitContinuation suites, the six build shards and
the earlier authored suites pass on the final ROM. The frozen ResourceMap suite failed the old stack-sum bound (5,540 of 5,120); after the owner's decision S4 the build checks call-graph depth per stack (SPEC-0187), the `_Launch` overflow it found is fixed (984 of 1,002 bytes), and ResourceMap passes with the rest on the rebuilt ROM. Developer-build results (Linux BootHush and compilers); the pinned Windows qualification has not been run.
[Exact identities, commands and limits](../../docs/development/system-disk-text-frontier-20261214.md).
