<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# System Disk to the next request after CharWidth (Linux developer build)

On December 14 the call-graph depth bound (decision S4-A, SPEC-0187) replaced the stack-sum check, which found that `_Launch` ran 290 bytes past
its private stack; `cs_launch_prepare` was split (Mac-only code) and `_Launch` is 984 of 1,002 bytes. Then `_CharWidth` (`$A88D`) was served from
the selected disk's own FONT resource (decision T1-A, SPEC-0193). Under a Linux BootHush the Finder gets through `_CharWidth` and stops at
the unserved `$A9D2` at the call site `$14F6E` (about cycle 1,585,476,000). **Nothing has booted.**

| Artifact | SHA-256 |
| --- | --- |
| Mac ROM (rom_used 37,304) | `94a9b8ee9815b744518dbf74ad08d02952e6ea9f6eb7cd023e097aac63abefc2` |
| 286 installer (unchanged) | `15280a74eb7d1515d0b453dcf66826f6679e57a7b7be97a55ed43941bd640155` |
| Selected disk (unchanged before and after) | `1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647` |

Checks: on the ROM before the font slice (`c6b2f3f8...`), the full set passed: eleven authored runners, the launch suite, the sixteen Mac service cases,
the frozen ServiceBoundary, InitResources, ForkReference, SetApplBase, PC286InitContinuation, ResourceMap (which now runs) and the six build shards, the
blank-disk install and the hosted tests. On the final ROM only the launch suite (35 cases x 2), hosted `startup-font` (51 checks) and the selected-disk
run were executed. The pinned Windows qualification, `Test-Repository.ps1` and CMake registration were not. Source: ClasSICK-0.97 `claude/init-fonts`
at `ee95197` plus uncommitted work; BootHush `claude/linux-build` `57c5e40`. m68k GCC 11.4.0 (Ubuntu cross toolchain), hosted GCC 11.4.0: not the pinned toolchains.
