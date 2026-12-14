<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# System Disk after TENew on Windows

December 14, 2026. SPEC-0194 / SRC-0659 / IMPL-0209 / TEST-0271.
Base `21f5128405a454848d0bd407339462ede37e77c6` plus this commit.
This follows the [CharWidth qualification](system-disk-charwidth-20261214.md).
The same pinned Windows toolchains and BootHush observers were used.
The checkout at `57c5e40` was unchanged. The guest runs used the retained
executables identified by digest below.

## Selected disk

Three paired Mac observations reached the TENew return at cycle
1,590,658,360. The next decoded trap in our ROM selector was `$A930`
at cycle 1,590,658,642 each time. An additional run reached the ROM
stop at cycle 1,590,659,252. Apple's [published trap list](https://vintageapple.org/macprogramming/pdf/Inside_Macintosh_X-Ref_1988.pdf#page=84)
identifies the next request as InitMenus. No GetFontInfo call is inferred.
The installed 286 still stopped at Launch, cycle 264,550,436 on each
of three starts. The disk identity was unchanged. Neither target completed
startup. No physical machine, input, display, editing or persistence result.

| Artifact | SHA-256 |
| --- | --- |
| Selected disk | `1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647` |
| Mac ROM, 39,660 bytes used | `0373a71a1cc768b04e80cf15a8a513428366589e9669014765d3294032c46cf9` |
| 286 payload | `a4598d301f64b45163a29edf6d65280f88aa9ae59c8f09f95a9f528541567e25` |
| Installer | `15280a74eb7d1515d0b453dcf66826f6679e57a7b7be97a55ed43941bd640155` |
| Installed disk | `ee5fd4a7c7da1a8552fd6bff90cd0cac3dd186bcf8e3ab96e59f1f0e0b479d4e` |
| BootHush build controls | `543767ae09f39d330803c05bd34311b3b3f485e53f00ec814c54c82d9c8a329f` |
| BootHush sequence observer | `20c4e0e49372554e43c1409704ff51b54aca7f285cb93685dc5bb6c808905569` |
| Build manifest | `d7b8adcbd8e1941252cdc3f66162694948a3b3327bac5404592a70f7e4ae35b8` |
| Twin-build report | `8fcbc82b06c7ab4d7bb6cd13dc2f0cfec5f708a4db9e0d45904eb568f6bcc368` |
| Launch report | `52fd76386fcb3126f449c28b8db5b0292857ff723dcaf25d900ea08edbfe1d12` |
| 286 continuation report | `16f4b1e35087a223bc115da6c24ed2ab04798edd82272e008acc51dc29586881` |

## Executed checks and limits

Twin builds, the blank-disk installation and all 90 generated controls
passed. The checked private-stack bounds are 672 bytes for TENew,
620 for CharWidth, 900 for InitResources and 920 for Launch, each within
1,002. The 286 near segment still has 3,861 bytes free.

Launch passed 48 authored cases per target including six new fixtures.
Only the Mac executed TENew. The 286 rejected the authored launches.
PC286InitContinuation verified 44 classifier controls. The other Windows
regressions from the CharWidth receipt ran again, including MacServices
(16), InitResources, ForkReference, SetApplBase, ScreenSize, ResourceMap
and every service runner from GetResource through GetFileInfo.
ServiceBoundary remained a bounded observation. The hosted tests and
historical pins in the preceding receipt cover unchanged inputs. Generated
images, reports and command logs remain outside Git.

The implementation covers creation only. It provides no text editor,
private hooks or menu services. The next Mac dependency is InitMenus.
The 286 architecture choice remains open.
