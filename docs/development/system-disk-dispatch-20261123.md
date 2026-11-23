<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# The installed 286 mounts the original System Disk

On November 23 the installed 286 mounted the owner's System Disk
690-5003-C and resumed running its 68k code after BlockMove in three of
three BootHush cold starts. The [previous build](system-disk-block-move-20261123.md)
stopped on dispatch 36. The new build stopped on dispatch 999. The Mac ROM
remained byte-identical and a new BootHush observer identified the exception
following its BlockMove. Neither target reached Finder.

## Installed 286

A diagnostic classified the earlier unsupported operation at guest PC
$80E6 as word multiplication. The interpreter now implements both original
68000 word multiplication forms. A paired, authored guest checked the
full 32-bit signed and unsigned products. The production installer built a
fresh fixed disk and all 62 generated cold boots passed. The [CPU results](word-multiply-20261123.md)
cover the independent qualification and the diagnostic's earlier stopping
point when it declines all Line-A calls.

| Normal 286 checkpoint on the original disk | Modeled cycle |
| --- | ---: |
| Entered NewPtr | 14,014,896 |
| Entered PBMountVol | 143,532,941 |
| Published the mounted volume | 144,603,230 |
| Entered BlockMove | 145,436,652 |
| Dispatched the next 68k instruction | 145,496,075 |
| Entered dispatch 999 | 157,378,768 |
| Reported failure at POST $D2 | 157,491,099 |

The first five checkpoints occurred in order in one boot. The service entry
cycles matched independent cold replays. The mount error path was never
entered. The dispatcher halted before the 4,096-visit observation limit,
so 999 is its observed count. The [paired trial](../../scripts/Test-StartupServiceBoundary.py)
verified the selected media and both builds and repeated the result three
times. A [separate check of the installed image](../../scripts/Test-PC286DiskStop.py)
qualified the guest PC and status fields with three authored failures. On
the original disk all three boots reported an unsupported instruction at
guest PC $000144. The source disk retained its original SHA-256.

## Macintosh 128K

On each of three cold boots of the normal ROM, the CPU reached the trap's
exception return at 10,707,668 modeled cycles, then PC $000000 at
10,707,756. At 10,708,438 the CPU delivered vector 11 directly to the ROM's
common stop. The synchronous exception count increased from four to five
in that interval. The CPU manual identifies vector 11 as Line-F. The
transfer to address zero is the earliest unexplained event in this sequence.
[Motorola exception vector assignments, table 6-2](https://www.nxp.com/docs/en/reference-manual/MC68000UM.pdf).

The [exception trial](../../scripts/Test-MacStartupException.py) ran six
authored disk controls first. They distinguished a direct jump to the same
stop, delivery of illegal-instruction, Line-F and TRAP exceptions, a second
Line-A call that reached the stop inside the dispatcher, and a Line-F
delivery after executing at zero. The new observer reproduced the cycles
from the prior normal-ROM trial while leaving its binary untouched.

## Installer capacity

The new 27,564-byte native program leaves 84 bytes in the previous
installer layout. The floppy loader can now stage a full 59-sector native
program together with its installer. A generated 30,208-byte payload
installed to a disposable disk, matched the expected whole-disk hash and
booted to its own completion marker. Corrupting the last staged byte
produced POST $ED. Injecting a read failure on the fifth track produced
POST $EE. Older layouts keep the same boot-sector bytes for the same
payload. [Loader boundary cases](../../scripts/Test-BootHushPC286LoaderBounds.py).

## Reproduction identities

| Artifact or report | SHA-256 |
| --- | --- |
| Original System Disk DC42 | `1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647` |
| Normal Mac ROM | `de892365523c63d5f162b3f168db5104717d9dfccc59552eff9f28130d4a30f7` |
| Normal 286 installer | `86640d9834d569de21236e44e0e5f720f3c0402eaca9755c4946728a9268ba6b` |
| Freshly installed 286 fixed disk | `86b7f95f1b95090a1f773bdd9a055ea45be58e2cc21bd087cbb1e12f1a38caa8` |
| Twin-build manifest | `597b0ccc0a21b806bce683015f9a07f95f65e708086cab174555e3c1c3c8049e` |
| Paired qualification | `af0adaaa1393adc002baa573d7777d083d86137dea7bca0a109e1c1e3e6ced38` |
| Normal paired original-disk trials | `ea5ca6b46bd632bed6476483e9e26969ce61370deada6c4f810a72db6a9081f4` |
| Original-disk guest PC and status on the installed 286 | `bf23381013f9d6b5208d646dcfab9673ed19fb0f145e11df0c9143aede7d106a` |
| BootHush with Mac exception observation | `03e611545c3ece7c98a66a6dd3a1014a93fde675f94a8f03523c6a2130bed6cb` |
| Mac exception trials on the original disk | `f67d5d1a1266cf79d3d0eda539fefb2b5be0bbb25a12d9f821825e1987ca05d9` |
| Maximum native payload install and cold boot | `444b953346021faf30f3c9d3b9234290f1071fc96f5e34024c5903dbee1a94bf` |
| Floppy loader boundary and failure cases | `b9307587e5db18edc1561c71f2a127abd1abff34bf1d48ee2f51970503193f3c` |
