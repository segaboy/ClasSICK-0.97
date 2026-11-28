<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# Original System Disk directory lookup and screen-size caller

The replacement ROM and installed 286 now read each visited MFS directory
sector once per file search. On the original startup-screen miss, that saves
23,857,482 modeled Mac cycles and 439,402 modeled 286 cycles. Both continuing
diagnostics still reach InitResources. The normal builds reach the earlier
screen-size call. Finder startup remains open.

## Where the lookup time went

The previous reader reloaded a sector when the next directory entry occupied
the same sector. The new search decodes those entries from the sector it
already read. The extent of the catalog and its integrity checks are unchanged.
A new invocation reads from the drive again, including after an I/O error.

| Target | Nov 27 cycles | Nov 28 cycles | Reduction |
| --- | ---: | ---: | ---: |
| Mac 128K | 55,345,642 | 31,488,160 | 43.1% |
| Installed native 286 | 1,461,612 | 1,022,210 | 30.1% |

These are intervals from native PBOpen entry to the Mac dispatcher's
exception return or the 286's resumed 68k dispatch. On each target the same
disk ran through the returning screen-size diagnostic three times. All three
trials agreed. Models have different cycle accounting, so make before/after
comparisons within a target. [Prior run](system-disk-open-20261127.md).

Two normal builds matched byte for byte. The 65,536-byte image contains
11,428 bytes of linked ROM. The installed 286 payload is 31,052 bytes.
All 44 authored cold-boot cases passed on each target. The host MFS
suite passed 113,215 checks under C99, C11 release and the address/undefined
behavior sanitizers. Four 286 and five Mac MFS controls also passed.
An authored three-entry first sector verifies that reaching the third name
costs one provider read. Missing a name over two sectors costs two reads.

## Original System Disk

The selected 690-5003-C disk retained SHA-256
`1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647`.
With the returning callback, the first declined service was InitResources
on three Mac starts and three installed-286 starts. The 286 reached that
service at modeled cycle 153,085,026. The Mac test classified the first
unhandled Toolbox request independently of the 286 report.

## What the disk passes to the screen-size routine

The [caller experiment](../../scripts/Test-ScreenSizeCaller.py) pins the
November 27 Mac ROM. BootHush commit
`9f9b3e1b6f378af537406fba4e63067fd315ee6a` can record the addresses and
widths of data writes alongside reads. In the short interval after
BlockMove, the disk wrote two four-byte slots to the stack before calling
the routine at `$0810`. On entry those slots contained distinct even values
in the 128 KiB RAM address range. The second was within 64 bytes of the
caller's stack pointer.

After the diagnostic RTS, the disk read the first 16-bit word, advanced
the stack pointer by two bytes and reached HideCursor. Substituting either
of two different values for that word changed D0 at the next trap. The
saved processor status stayed the same, and neither substituted word
appeared verbatim in D0's low half. During the five intervening CPU steps
the disk made no data-space access to the eight bytes at either of the two
candidate addresses. Fifteen cold starts (five variants, three each)
gave this pattern. Authored controls distinguished a register load, a
status restore, stack discard, accesses through each pointer, and
accesses just outside their target windows.

This identifies a real stack input to the code that follows the call.
The quantities the original routine writes and its stack-cleanup convention
are still unknown. Both developer targets keep the diagnostic callback
out of the normal product. The [reference floppy](screen-vector-reference-20261124.md)
can test register, stack and buffer changes against an identified original
ROM. [Published vector identification](../../provenance/records/SRC-0631-screen-size-vector.md).

## Reproduction

Run [Test-MfsVolume.py](../../scripts/Test-MfsVolume.py) for the storage
tests and [Test-DiskStartupBuild.py](../../scripts/Test-DiskStartupBuild.py)
for normal product qualification. [Test-DiskOpenBoundary.py](../../scripts/Test-DiskOpenBoundary.py)
replays present/missing controls and then the selected disk. The last
checkpoint for the native 286 measures resumption of its interpreter.

| Artifact or receipt | SHA-256 |
| --- | --- |
| Normal Mac ROM | `31967925c615a7a40c315259143fd0eb67d2b05e82770ec473bd64d7d1dabe15` |
| Normal 286 installer | `63da3bc4dffca273817c133555786aeff22226924fb9f3e9d50382998628c9a5` |
| Installed normal disk | `7560f1a0ad6188ddeb928ed401c4ab6b0b05eef2aee1dc77c539448e31475f0e` |
| Normal manifest | `10f067b1d5969aa029169a139d09e64d032a1da7cc5daa622627c4867711774d` |
| Normal build qualification | `7eeeadc811b40f37dd3f04e4ce91c6740ceade6b9510df81c7deae18324939a7` |
| Directory reader qualification | `616078a60cdfbf7667ab28e1937231037214994c4e565e1bd8c04db18f9e49a9` |
| Paired original-disk trials | `a5d62027e4b2e929e7a53dd56562b63bf70215cecea728a9077c5b47bba3019c` |
| Mac next-service trials | `0b044e65d71e191a1c48f8a111cb9d47ec711010381e630a5b92d3eb23e71ad2` |
| Stack and data-access experiment | `dcb3776151ebb7d8b5ebf34b6f37481d7907a7f4bc439147f2ea30f1a35e4ec4` |
| BootHush write-observer executable | `ae8d7e3e86938e7d932ff1a00e704f2b7276594571d958d18d6808e7c6b5fd75` |

[Native File Manager contract](../specifications/SPEC-0151-startup-open.md),
[implementation](../../provenance/records/IMPL-0182-directory-sector-reuse.md)
and [verification](../../provenance/records/TEST-0244-directory-and-screen-caller.md).
