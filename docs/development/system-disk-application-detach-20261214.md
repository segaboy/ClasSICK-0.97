<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# System Disk after application resource detachment

December 14, 2026. SPEC-0197 / SRC-0662 / IMPL-0212 / TEST-0274.
Base `c195144fc7115fc808f7d68ba84a203481202eea` plus this commit.
This extends the [GetMenu trial](system-disk-get-menu-20261214.md) with
the same native Windows tools and pinned headless BootHush executables.

## Selected-disk observation

Three Mac starts, each observed through three overlapping cold runs,
confirmed a nonempty GetMenu result, a DetachResource return at cycle
1,595,098,426 and ResErr zero at the next decoded trap, $A935 at
1,595,098,658. Apple's [published trap list](https://vintageapple.org/macprogramming/pdf/Inside_Macintosh_X-Ref_1988.pdf#page=84)
names InsertMenu. A separate stop observation reached our terminal at
1,595,099,280. The private 512 by 342 framebuffer matched the project
desktop and empty bar exactly, including both upper corners and the
unchanged area below. It contains no inserted titles. Its lossless PNG
matched the earlier selected stop pixel for pixel.

The installed 286 again stopped at Launch at cycle 264,550,436 in three
runs. The installer and installed image remained unchanged. The native
payload and BSS leave 3,861 bytes before the near-segment limit. The
selected disk retained its original identity. Neither system completed
boot. No input, hardware or persistence claim.

| Windows artifact | SHA-256 |
| --- | --- |
| Selected disk | `1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647` |
| Mac ROM, 41,860 bytes used | `4939454e8fbffe03a77807de92a7e9a64f7703992ce4b827ba0be6c046bbb232` |
| 286 payload | `a4598d301f64b45163a29edf6d65280f88aa9ae59c8f09f95a9f528541567e25` |
| Installer | `15280a74eb7d1515d0b453dcf66826f6679e57a7b7be97a55ed43941bd640155` |
| Installed disk | `ee5fd4a7c7da1a8552fd6bff90cd0cac3dd186bcf8e3ab96e59f1f0e0b479d4e` |
| BootHush build controls | `543767ae09f39d330803c05bd34311b3b3f485e53f00ec814c54c82d9c8a329f` |
| BootHush sequence observer | `20c4e0e49372554e43c1409704ff51b54aca7f285cb93685dc5bb6c808905569` |
| Build manifest | `1fe99a7cf9f2d0d13af388c98baf5067793bbb6f50c84c3f7029263cb1e0d3be` |
| Twin-build report | `54902759b2b4f1975781d900aa2b411ba9f354535d4ea06e3bbaa0699adde9df` |
| Launch report | `ecf9e956a4afce4e2e5260ba9795826070f446216a9f02c3497dd78c95449d11` |
| 286 continuation report | `e4d0b495dfac523def2c527c8429331a896af0efdb296eb99c75553fcd8b0be8` |
| Selected stop PNG | `4c4e5623051ff541de355baa8cca48a32cb38d8ade4b9676832a75df2cf94dcf` |

## Executed controls

The builds matched, the blank-disk installation and all 90 generated
controls passed. The DetachResource and ReleaseResource paths each use
168 of 1,002 bytes by static stack accounting. Launch passed 63 authored
cases per target. Only the Mac executed the application. The 286 controls
required refusal. The other 19 regressions completed, including the 16
Mac service cases, 44 native classifier controls, both standalone resource
ownership suites and the bounded ServiceBoundary observation. The previous
24 hosted programs cover unchanged core inputs. Command records, per-run
hashes and images remain outside Git.

Detach and Release still leak. Release with the application map open remains
out of scope. The next Mac dependency is InsertMenu. The native 286 remains
at the separate architecture decision.
