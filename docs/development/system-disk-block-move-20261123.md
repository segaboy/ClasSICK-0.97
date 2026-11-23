<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# The original System Disk returns from BlockMove

On November 23 the 64 KiB replacement Macintosh ROM mounted System Disk
690-5003-C, handled its BlockMove request and returned to disk code in all
three read-only BootHush cold boots. On the November 22 build the same call
was the first unimplemented service. The installed 286 now handles the same
trap in authored guest programs. Its original-disk startup stops earlier.

## What ran on the owner's disk

| Normal build | Observed in each of three cold boots |
| --- | --- |
| Macintosh 128K | Mount succeeded. The CPU entered BlockMove at cycle 10,706,624, reached the successful return at 10,707,526 and reached the trap's exception return at 10,707,668. A single ordered run and independent cold replays agreed on all three boundaries. |
| Macintosh continuation | The CPU reached the ROM's common stop at cycle 10,708,438, before the next Line-A trap. The two loaded boot sectors completed 917 instructions, up from 912. The shared stop address alone cannot identify what transferred control there. |
| Installed 286 | The interpreter entered dispatch 36 and halted with POST $D2 before reaching BlockMove. The preceding [286 diagnostic](m68k-register-alu-20261122.md) localized this boundary to guest PC $80E6. |

A separately built diagnostic recognized 15 authored controls, including
a caller that required a correct overlapping BlockMove before making a
PBRead request. On the owner's disk it observed no unhandled trap in three
12-million-cycle boots. The normal Mac trial ran to 16 million modeled cycles.
System and Finder startup remain open on both targets.

## What the generated callers verified

The installer created the expected fixed disk and all 60 generated cold
boots passed across both targets. The five new caller programs per target
checked overlapping and aliased RAM, a 32 KiB bank crossing, odd addresses,
return state, refusals and replacing and restoring the trap. An independent
caller checked the copied bytes and made another trap call on both machines.
Seven supplemental Mac trials included a direct call through GetTrapAddress,
a 65,540-byte overlapping copy, and reading bytes from the ROM itself.
The installed 286 currently supports RAM sources. See the [test cases](block-move-20261123.md),
[service contract](../specifications/SPEC-0149-startup-block-move.md) and
[qualification record](../../provenance/records/TEST-0240-startup-block-move.md).

## Reproduction identities

The two independent packages were byte-identical. The selected trial
verified the inputs and preserved the supplied disk's hash.

| Input, build or report | SHA-256 |
| --- | --- |
| Original System Disk DC42 | `1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647` |
| Mac ROM | `de892365523c63d5f162b3f168db5104717d9dfccc59552eff9f28130d4a30f7` |
| 286 installer | `25650ac6df8526e04af5341e58aebf375d11c44abdeff0d68286bae30ff49708` |
| Installed disk | `db8079df0833911f5e3df6e980571ec2033ae8ec1bb62533a9f111b4adc8eafa` |
| Build manifest | `37a5f20faf9fa7f23e513ddbd4665c8e1f4f8d697756def9ec02b8dac5c6eac9` |
| Paired qualification | `6abbe8043ec3b93e684853fc40994e9073ae25f5d478eacef628fd8cfea153a2` |
| Normal original-disk trial | `f46697f886ee54af1d0b2b86ea68bb2adc0ba14a82db63d4054e1ab9ab679b10` |
| Unhandled-service diagnostic qualification | `051b08ce76d087b789ebb9ef36520c555e24fc2d342411e3e643442b940e33b1` |
| Unhandled-service diagnostic on original disk | `07fcfc2aabb4f6166c07bb1aee96e104441b83ae17e2dd148979bbd9c28361b3` |
