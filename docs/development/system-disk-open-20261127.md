<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# The System Disk reaches InitResources on the Mac and installed 286

On November 27, both startup diagnostics returned file-not-found from
PBOpen to the original 68k disk code. The disk continued and called
InitResources on both machines. The normal developer builds include the
file lookup. They still stop earlier at the unresolved screen-size
callback. System and Finder have yet to start.

## Original System Disk

These were headless BootHush cold starts using the owner-selected
690-5003-C disk. Its SHA-256 before and after was
`1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647`.
The 286 booted its installed native runtime and consumed the disk's 68k
code from a separate floppy transport.

| Configuration | Mac 128K | Installed 286 |
| --- | --- | --- |
| Normal build, three starts | No PBOpen entry through 96 million modeled cycles. | Halted before PBOpen in all three starts. |
| Returning test screen callback, three starts | Reached PBOpen at 10,713,832 cycles, the missing-file return at 66,059,242 and the dispatcher's exception return at 66,059,474. | Reached PBOpen at 150,314,650 cycles, the missing-file return at 151,771,271 and resumed the 68k dispatcher at 151,776,262. |
| Next unhandled service | InitResources in all three starts with each of two screen callbacks. One preserved registers and one returned the packed dimensions in D0. | InitResources in all three starts with the returning screen callback, at cycle 153,501,474. |

The [November 25 measurements](system-disk-cursor-20261125.md) matched the
Mac's PBOpen argument to the disk's startup-screen name and established
its absence from the on-disk catalog. The new paired experiment observes
the actual -43 return. Each Mac service classifier passed 19 authored
controls. The independent 286 classifier passed 49, including an unrelated
unsupported instruction and a PBOpen with an invalid parameter block.
The [paired observer](../../scripts/Test-DiskOpenBoundary.py) checks the
sequence on known present and absent files before testing the selected disk.

Apple's published contract for InitResources requires it to open the
system resource file, read its resource map into
memory and return the file's reference number. That operation and the
normal screen-size routine remain open. [Inside Macintosh, volume I,
Resource Manager, “Initialization”](https://puyoman.net/documentation/Inside_Macintosh.pdf).

## What the normal products can do

Two builds produced identical artifacts. All 44 authored cold boots passed
on each machine, including ten new PBOpen cases per target. With the
same caller and parameter block, changing a single byte of a second-sector
directory entry changed a mixed-case match into a confirmed miss. The
missing case returned -43 in D0.w and ioResult, preserved ioRefNum and
resumed the caller. The matching case stopped before allocating a reference.

A real device read failure returned -36 and a malformed directory returned
-60. Device names, paths and names requiring extended collation stopped
with the parameter block intact. The [authored patch](../../tests/startup-open.S)
preserved the extend flag while counting calls. A patch that itself
changes that flag exposed a separate difference in the pre-existing return
paths between machines. Its historical contract remains unresolved.

The ROM occupies 11,292 of 65,536 bytes. The native 286 payload occupies
30,900 bytes (61 sectors). The installer now admits up to 67 payload
sectors, the space after the boot sector on cylinder zero. BootHush
verified the last sector of 60- and 67-sector payloads and rejection
of 68 sectors. The real installer on a blank hard disk produced the
expected whole-disk hash. Its last payload sector contained 180 data
bytes and 332 padding bytes.

## Reproducing the observations

Use the existing [Windows-native developer build instructions](disk-startup-build-20261119.md)
and `Test-DiskStartupBuild.py` for the normal build and its qualifications.
For the selected disk, `Test-DiskOpenBoundary.py` takes that qualification
directory and receipt hash plus the twin screen-probe build and its installed
fixed disk. Produce the latter using `Build-DiskStartup.build(..., screen_probe=True)`
and the installer sequence in `Test-DiskCursorBoundary.install_probe`.
`Test-StartupServiceLabels.py` takes `--unhandled-only --screen-callback preserve`
or `d0-point` in both its qualify and selected modes. Both stages pin the
observer builds. The original image and diagnostic products stay outside
the normal developer package.

| Item | SHA-256 |
| --- | --- |
| Normal ROM | `29945ea0c66ca0895718f19f0689fe8f49438db99495dae7e5e416dbd94a9b67` |
| Normal installer | `cff885749073cb88990ba6316be5ae65b1967f8329d3ce4a8a8501c434523cbc` |
| Installed normal hard disk | `41d83f7cbfbdaa62258794f9608085f8176d4310a6fdea581f4d94d55d43c383` |
| Normal build manifest | `b6fbead9e8c5250933b9d8429d82b098a03e3143be617123e2435e9027df689c` |
| Normal build qualification | `b446a6bc90ccac9fea9919fc4ef65e5d307370e1c9672a18255f09563f5f7e88` |
| Paired control and original-disk trials | `506f9612dcddd1f9fbe634a934b34c233f51f8e039a8eed7d2a2effac6beec25` |
| Mac next service, preserving callback | `5f45b4fda6d64a44185ea656dacc8a084d5312d82128567fbaf3cb2fdf154991` |
| Mac next service, packed dimensions | `4fb9676f55e4f845c6eb27d82ca45593963cbe498158fc683cbe1283b7bf4b8b` |
| 286 next service, 49 controls | `3e60d10424dfdfac164fe7a07c3524c79a63bec4bcf258178cca59f8ef06b2e1` |
| Installer capacity checks | `45e342be2679ea4b3e5ef94d6458a47a2e37ceafcc05f3b3993cad7651232601` |

[SPEC-0151](../specifications/SPEC-0151-startup-open.md),
[SRC-0633](../../provenance/records/SRC-0633-startup-open.md),
[IMPL-0181](../../provenance/records/IMPL-0181-startup-open.md) and
[TEST-0243](../../provenance/records/TEST-0243-startup-open.md) record the
scope of this developer milestone. No physical hardware was exercised.
