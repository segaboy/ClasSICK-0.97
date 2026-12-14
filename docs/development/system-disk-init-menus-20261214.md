<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# System Disk after InitMenus on Windows

December 14, 2026. SPEC-0195 / SRC-0660 / IMPL-0210 / TEST-0272.
Base `f33be08e6d28ab404ebf9f80cabdc1fdc2c3b7b4` plus this commit.
This advances the [TENew result](system-disk-te-new-20261214.md).
Build tools and retained BootHush observers match the preceding Windows
qualification. No 286 runtime change.

## Selected disk under BootHush

Three Mac trials reached the InitMenus return at cycle 1,590,734,778
and the next decoded selector, `$A9BF`, at 1,590,735,032. The [published
trap table](https://vintageapple.org/macprogramming/pdf/Inside_Macintosh_X-Ref_1988.pdf#page=85)
lists GetRMenu. A separate replay checked the single signed word argument
against the [GetMenu interface](https://developer.apple.com/library/archive/documentation/mac/pdf/MacintoshToolboxEssentials.pdf#page=282).
It requested resource ID 1. A stop run reached our terminal at 1,590,735,596.
No menu resource or instruction bytes were inspected. The installed 286
stopped at Launch on all three starts at cycle 264,550,436. The System Disk
hash was unchanged. Neither target completed startup.

| Artifact | SHA-256 |
| --- | --- |
| Selected disk | `1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647` |
| Mac ROM, 40,356 bytes used | `20860fb0e1a559065bd4f2af754d25b9abfe75bf3af5cc9e2336d56f91fc5678` |
| 286 payload | `a4598d301f64b45163a29edf6d65280f88aa9ae59c8f09f95a9f528541567e25` |
| Installer | `15280a74eb7d1515d0b453dcf66826f6679e57a7b7be97a55ed43941bd640155` |
| Installed disk | `ee5fd4a7c7da1a8552fd6bff90cd0cac3dd186bcf8e3ab96e59f1f0e0b479d4e` |
| BootHush build controls | `543767ae09f39d330803c05bd34311b3b3f485e53f00ec814c54c82d9c8a329f` |
| BootHush sequence observer | `20c4e0e49372554e43c1409704ff51b54aca7f285cb93685dc5bb6c808905569` |
| Build manifest | `0342dff694728486a027d4dc54f872c9d91b46651db4dcfd7afa34a59e9edf94` |
| Twin-build report | `2dd6365cb6cfd6661081b4acbf7b0dcbf4bd157a0fb6444f7922a7530f8d03bc` |
| Launch report | `2418e1cdf52ef71f6f77f2836b7f2c6b2e8728732d9b801698e36fe6fbb60c7e` |
| 286 continuation report | `930b8acd5e14ba70c768010d679562ff72f02c74b7d27d47945386bba3ddc86f` |

## Authored fixtures and host checks

The two builds matched. Blank-disk installation and all 90 generated
controls passed. Static stack bounds on the 1,002-byte private stack
include InitMenus 144, TENew 672, CharWidth 620 and Launch 920 bytes.
All 23 native hosted tests passed, including 144 startup window checks.

Test-StartupLaunch passed 54 cases per target, six new. Only the Mac
ran the menu code. The 286 rejected Launch as expected. The same 19
other runner invocations as for TENew completed successfully, including
16 Mac service cases and 44 native classifier controls. ServiceBoundary
recorded a bounded observation. The earlier historical-image results
remain separate. Existing linker warnings about executable stack notes
and the 286 stack segment remain. No hardware, input or editing claim.

## Headless guest frames

The fixture put stripes across the bar before the call. Two independent
BootHush captures at entry and return show the repair and the untouched
marker below it. These are original test inputs. A separate selected-disk
stop capture matched the entire expected empty project desktop and bar
without test marks. All three lossless PNGs matched their respective
512 by 342 guest frames pixel for pixel. The private captures, build
outputs and detailed command records are outside Git.

| PNG | SHA-256 |
| --- | --- |
| Authored entry | `e0fe93c12362f90d536503217a23f7da0dff50ec3184a227ec949e993ed55a4a` |
| Authored return | `ac606c3bb7f45f98de8e7be9893510e7ce364406718c39095d438dd9cfe07bbb` |
| Selected stop | `4c4e5623051ff541de355baa8cca48a32cb38d8ade4b9676832a75df2cf94dcf` |

The screen has no titles or interactive menus. Next dependency on the
Mac is loading a menu by resource ID. Native Launch remains pending on
the 286 with 3,861 bytes of near-segment space remaining.
