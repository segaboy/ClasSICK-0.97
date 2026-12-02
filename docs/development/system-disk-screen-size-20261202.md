<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# System Disk startup with the normal screen-size routine

The supplied 690-5003-C System Disk passed the screen-size call and returned
from InitResources on three unassisted BootHush cold starts per target.
The Macintosh 128K ROM and installed PC/AT 286 interpreter both stopped
at SetApplBase, before Finder. These trials used the normal developer
products. The disk and installed runtime retained their original hashes.

## What the disk actually consumes

The disk reserves two stack bytes and pushes pointers to that local and
to Scratch8. The December 1 diagnostic simply returned, leaving eight
argument bytes on the stack. The disk then read the high word of a
pointer. The new routine writes through both pointers, removes the eight
argument bytes and returns. The disk pops the local and writes 64 to
ScreenRow at $0106. The stack returns to its pre-call level.

Separate disposable Mac builds varied the two outputs independently.
The selected disk and an authored caller both produced the following
results. Widths below a multiple of eight distinguish truncation from
rounding up.

| Word at Scratch8 | Local word | ScreenRow in bytes |
| ---: | ---: | ---: |
| 342 | 512 | 64 |
| 271 | 512 | 64 |
| 342 | 64 | 8 |
| 512 | 342 | 42 |
| 342 | 511 | 63 |

The width and cleanup have direct support from the caller. **Height is
inferred.** The four observed intervals of disk execution from the screen
call through the request for SetApplBase showed no read of Scratch8.
The routine writes just one height word there. Original-ROM and physical
hardware comparisons remain open.
[Interface and preconditions](../specifications/SPEC-0155-startup-screen-size.md).

## Reproduction

1. Run [Test-DiskStartupBuild.py](../../scripts/Test-DiskStartupBuild.py)
   with the Windows toolchains and qualified BootHush. Both builds must
   match, the 286 must install on a blank disk and all 90 authored cold
   boots must pass. Two of these exercise a patched screen hook, its
   saved entry, the caller's stack and guarded outputs in separate banks.
2. Give the same build, qualification digest and external disk to
   [Test-StartupScreenSize.py](../../scripts/Test-StartupScreenSize.py).
   The normal trials check both platforms. The altered dimensions belong
   only to temporary controls.
3. Run [Test-StartupInitResources.py](../../scripts/Test-StartupInitResources.py)
   with the disk and service observer, omitting `--screen-build`.
   Run [Test-PC286InitContinuation.py](../../scripts/Test-PC286InitContinuation.py)
   against the normal kit. The Mac observer identifies the next request
   at our Line-A gateway. The 286 observer identifies the first unhandled
   request after map publication and resumed guest dispatch.

All 24 resource-map and 18 fork-reference regression boots passed.
Six Mac service controls and 48 installed 286 status controls qualified
the classification of the next call. [Previous assisted trials](system-disk-init-resources-20261201.md).

| Artifact or report | SHA-256 |
| --- | --- |
| Original disk | `1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647` |
| Normal manifest | `be4e00b281845560798247f8ffa001dbfa6c763cb276d7c2066a94bf3246438c` |
| Startup qualification | `d40d821b2aac3a1b5d3eb46bf00d44db6deeafa86cf6ab35704eebbb1799740a` |
| Screen arguments and row-length controls | `348d054c054608968fe001a059847f9b1215c9b40dbea9b679572e95f3272fd1` |
| Paired InitResources and Mac next request | `40f91b60ea30720012e2f33405401f0177ac31b3eb81f6adace66b25d8c687e1` |
| Installed 286 next request | `721c53d1a4812f651aaa73282b32944d47bc072cddcf04aab08aba77d31b0542` |
| Fork references | `3269820dc483b7362d2c0eb84b7eed163b22595b69f81adb3385158684e73c7f` |
