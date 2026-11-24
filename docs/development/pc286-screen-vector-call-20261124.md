<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# The installed 286 calls address zero after reading the screen-size vector

In three cold boots of the unchanged installed 286 runtime, the original
System Disk mounted its volume and called BlockMove. Five guest dispatches
after the native BlockMove entry, the interpreter was still executing in
the loaded startup sectors. Its previous step's final memory access was a
four-byte data read at `$0810`. The next step made a register-indirect
subroutine call to zero. This explains how execution left the boot sectors
before the previously measured terminal at `$0144`. The observation gives
no result convention for the missing screen-size routine.
[Previous terminal measurement](word-multiply-20261123.md).

| Installed 286 boundary | Modeled cycles, each of three cold starts |
| --- | ---: |
| Native BlockMove entry | 145,436,652 |
| Fifth subsequent dispatcher entry, before the call | 146,112,318 |
| Sixth subsequent dispatcher entry, guest PC zero | 146,294,447 |

The runner uses the four-byte guest PC from the qualified product map.
At each of up to six dispatcher visits it compares the PC to zero and the
startup sector address range. For the transition to zero, cold replays
restricted to the single intervening guest step locate the product's
jump/call handler and its address-register-indirect path. The committed
branch and subroutine flags were both set. At the preceding dispatcher
entry the runner compares ten bytes of the native report's address, access
and width metadata to the fixed tuple `($810, data read, 4)`. No guest
register or contents of the vector are sampled. The two consecutive
operations do not, by themselves, prove register data flow.
[Observer and generated cases](../../scripts/Test-PC286ZeroTransfer.py).

Six authored disks qualified the observation. An absolute jump, absolute
subroutine call, register-indirect call and stack return each reached
zero. The native handler, call flag and address-resolution path distinguished
the four cases. A register-indirect call after
an authored load from `$0810` also matched the metadata comparison. A
loop in the startup sectors completed six dispatcher visits without reaching
zero. Each control first executed an actual zero-length BlockMove.

The existing final product map locates the native dispatcher at `$14E7F`,
BlockMove at `$15EED`, jump/call at `$11843`, RTS at `$11F9C`, the
ordinary branch at `$11FFD` and the counted branch at `$11D18`.
The register-indirect path is at `$11DE4` within `control_address_`.
At the existing report base `$1FFC2`, the Watcom layout places the address,
access and width fields at offsets `$24/$28/$2C` and the two flags at
`$2E/$30`. The observer uses these addresses only with the pinned build.

| Identity | SHA-256 |
| --- | --- |
| Normal installed disk | `86b7f95f1b95090a1f773bdd9a055ea45be58e2cc21bd087cbb1e12f1a38caa8` |
| Normal 286 runtime payload | `573afcb182e0f217cea6e450db4a62db4770a9fc25bab599f3efd6aa6872f6ae` |
| BootHush | `543767ae09f39d330803c05bd34311b3b3f485e53f00ec814c54c82d9c8a329f` |
| Six generated cases and three selected runs | `aa6e0b461e3fc8354177b999b197e877a3596ed38fb5e1866f652fcd3fa68f45` |
