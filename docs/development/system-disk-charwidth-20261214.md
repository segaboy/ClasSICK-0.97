<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# System Disk to the next request after CharWidth

## Windows qualification, December 14

SPEC-0193 / SRC-0658 / IMPL-0208 / TEST-0270, with SPEC-0187 for stack
accounting. Base `f9dd465427cff1578c15c9dfa674ba44cc720637` plus the
changes in this receipt's commit. Native Windows tools, m68k GCC 16.2.0,
the pinned 286 tools and retained BootHush executables. The manifest identifies
the build inputs. The BootHush checkout at `57c5e40` was not rebuilt.

Three independent pairs of overlapping Mac checkpoint runs reached the
CharWidth return path and the next Line-A selector, with the same decoded
word `$A9D2`. Each window must finish and the shared InitWindows cycle
must agree. The installed 286 reported an unhandled Launch on three starts
at cycle 264,550,436. This classification uses native service state and
authored controls. No 286 runtime changed. The selected disk retained the
identity below. Neither target completed boot. No hardware or input claim.

| Windows artifact | SHA-256 |
| --- | --- |
| Mac ROM (38,648 bytes used) | `68cc7333739836444d5059f343ff6a07cca78d2710e39307074d761ee523dcdb` |
| 286 payload | `a4598d301f64b45163a29edf6d65280f88aa9ae59c8f09f95a9f528541567e25` |
| Installer | `15280a74eb7d1515d0b453dcf66826f6679e57a7b7be97a55ed43941bd640155` |
| Installed disk | `ee5fd4a7c7da1a8552fd6bff90cd0cac3dd186bcf8e3ab96e59f1f0e0b479d4e` |
| Manifest | `3350100aecae8d0e061230886b6dd614bcff6b391691bf118d0b2892dc2730fc` |
| Twin-build report | `42def62bacb27aade43a34cd47c00ca1d651f9e90a99c80c72dfe8d22e7d5f75` |
| BootHush build controls | `543767ae09f39d330803c05bd34311b3b3f485e53f00ec814c54c82d9c8a329f` |
| BootHush sequence observer | `20c4e0e49372554e43c1409704ff51b54aca7f285cb93685dc5bb6c808905569` |
| Launch report | `1c6d19a08e2c5487f367fde89134b9b45614d39be0a157dfb7b25e695574afdc` |
| 286 continuation report | `078a96f258e2e6c16ace219929b7456c403c20f48fabe47b82794ed90bd0fb15` |

Test-DiskStartupBuild completed the blank-disk install and all 90 controls
in one run. The measured static bounds are 920 bytes for Launch and 584 for
CharWidth on a 1,002-byte stack. Payload and BSS use 57,579 of 61,440 bytes
on the 286. The installer payload ceiling leaves 5,286 bytes.

The authored Launch suite passed 42 cases per target. Only the Mac executes
the application. The 286 cases check refusal. MacServices passed all 16.
GetResource, InitFonts, SysError, DataFork, NewHandle, InitApplZone,
RDrvrInstall, ReleaseResource, DetachResource, CompactMem, GetFileInfo,
InitResources, ForkReference, SetApplBase, ScreenSize, PC286InitContinuation
and the separate ResourceMap probes completed successfully. ServiceBoundary
reported a bounded observation. Files, ServiceLabels and ChecksumRetry passed
on their respective probes. ScreenSizeCaller and SystemName passed on their
original pinned November packages only. Their identity guards remain intact.
All 23 separately compiled startup and banked host tests passed with native
Clang, C11, -O2 and warnings as errors. No CMake registration or sanitizer
claim. Detailed commands, per-run hashes and logs remain outside Git.

## Earlier Linux developer build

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
