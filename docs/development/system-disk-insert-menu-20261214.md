<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# Five menus inserted during System Disk startup

December 14, 2026. SPEC-0198 / SRC-0663 / IMPL-0213 / TEST-0275.
Base `0ea477c1eb1256eff5baffd1395ec1a0091c29b1` plus this commit.
This follows the [application detach trial](system-disk-application-detach-20261214.md)
on the pinned native Windows toolchains. Only the Mac runtime changed.

## Selected disk under BootHush

On three trials the Mac completed five sequences of GetMenu, DetachResource
and InsertMenu. Each trial joined three independent bounded runs at common
checkpoints. Our menu count reached five, ResErr was zero and the fifth
InsertMenu returned at cycle 1,626,073,172. The next decoded request
was $A94D at 1,626,073,484. The [trap table](https://vintageapple.org/macprogramming/pdf/Inside_Macintosh_X-Ref_1988.pdf#page=84)
names AddResMenu. A separate replay of the [documented type argument](https://developer.apple.com/library/archive/documentation/mac/pdf/MacintoshToolboxEssentials.pdf#page=304)
confirmed DRVR. No names, driver bodies, menu contents or font measurements
were captured. The next service must enumerate resource names. It has not
run successfully.

A separate stop run reached the ROM terminal at 1,626,074,114. Its
512 by 342 guest framebuffer matched the entire original project desktop
and empty bar. The private PNG matched the guest raster pixel for pixel.
The five entries are in memory. No menu titles, user interaction, sustained
Finder operation or complete boot were observed.

The installed 286 again refused Launch at cycle 264,550,436 on three runs.
It still has 3,861 bytes left under the near-segment limit. The original
disk identity was unchanged. No hardware tests or native 286 changes.

| Windows artifact | SHA-256 |
| --- | --- |
| Selected disk | `1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647` |
| Mac ROM, 43,348 bytes used | `dfa36a24c24ddd2a0e09b1cbd95a56320b7a3a7e5241ddff666d50471c381968` |
| 286 payload | `a4598d301f64b45163a29edf6d65280f88aa9ae59c8f09f95a9f528541567e25` |
| Installer | `15280a74eb7d1515d0b453dcf66826f6679e57a7b7be97a55ed43941bd640155` |
| Installed disk | `ee5fd4a7c7da1a8552fd6bff90cd0cac3dd186bcf8e3ab96e59f1f0e0b479d4e` |
| BootHush build controls | `543767ae09f39d330803c05bd34311b3b3f485e53f00ec814c54c82d9c8a329f` |
| BootHush sequence observer | `20c4e0e49372554e43c1409704ff51b54aca7f285cb93685dc5bb6c808905569` |
| Build manifest | `2d58b51efdee6695d9d71adf32345ecad52d9d820bd4d9117e615543fe4577ff` |
| Twin-build report | `5b0b9cba5ba31b3fef4ab449705d8f09c84c97a9f2822f9805fd8f2293bac263` |
| Launch report | `c24f2ccd363850fb3b5ac1f618d13f1f598a4c0bde9da59c8f72fa2e9cfadcb9` |
| 286 continuation report | `cf41efeb35e946a640ca911a5602bcdf1c91c8f5b311c46f2ab91dcdc0628413` |
| Selected stop PNG | `4c4e5623051ff541de355baa8cca48a32cb38d8ade4b9676832a75df2cf94dcf` |

## Qualification and limits

Both builds matched. Blank installation and all 90 generated controls
passed. InsertMenu uses 676 of 1,002 bytes by static depth accounting,
GetMenu 664, the size callback 648 and Launch 920. Ordinary Mac RAM
data and BSS end at $1FE0, leaving 32 bytes before mount storage.

Launch passed 68 authored cases per target, including five new insertion
cases. Only the Mac executed the application. The 286 checked refusal.
The other 19 Windows runners completed, including the 16 Mac service
cases and 44 classifier controls. ServiceBoundary was a bounded observation.
The 24 hosted programs from the GetMenu qualification cover unchanged
core inputs. Exact commands and generated outputs remain outside Git.

Insertion is limited to 16 pull-down entries. The old empty list storage
is retained. Submenus, full title drawing, interaction, resizing other
handles and resource disposal remain open. This is a developer build.
