<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# The original disk reaches PBOpen after HideCursor in both startup diagnostics

The November 25 Mac ROM and native 286 installer implement the cursor nesting
counter and replaceable HideCursor and ShowCursor handlers. In a separate
experiment, a returning screen-size callback let the supplied System Disk
execute HideCursor and request PBOpen on both targets. The open request
stopped at the service dispatcher. Neither product has started Finder.

## Behavior of the normal developer builds

The same three authored 68k programs ran on the Mac ROM and the fixed disk
produced by the 286 installer. Two independent builds produced identical
ROMs, installers and manifests. The full suite passed 34 cold boots on
each machine. The 128K Mac ROM uses 10,484 of 65,536 bytes. The installed
native 286 payload is 28,980 bytes.

| Authored disk program | Observed on both targets |
| --- | --- |
| Level transitions | Cold level −1. Consecutive hides produced −2 and −3. Balanced shows restored the counter, extra shows stopped at zero and a hide at −32768 preserved the lower bound. |
| Calling convention | Compared all sixteen general registers (including the stack pointer) and two distinct status patterns across the native calls. |
| Patching | A directory patch took precedence over the low-memory hook. A saved directory handler followed the current hook. A direct call to the saved level handler still changed the counter. A nested guest hook returned to the disk caller. |

The normal distribution exposes cursor nesting before graphics initialization.
The −1 cold level is an engineering choice for this cursor-free startup
profile. The display code still needs to draw a visible cursor and restore
the background beneath it. The original screen-size return convention also
remains open. [Contract](../specifications/SPEC-0150-startup-cursor.md),
[historical sources](../../provenance/records/SRC-0632-startup-cursor-level.md)
and [authored callers](../../tests/startup-cursor.S).

## Original System Disk

| Configuration | Mac ROM | Installed native 286 |
| --- | --- | --- |
| Normal product | Six steps after returning from BlockMove, the disk called zero through the screen-size vector in 3/3 starts. The cursor level stayed at −1. | Reached BlockMove on 3/3 starts. The cursor level stayed at −1. |
| Screen-size callback returns immediately | Reached the native HideCursor handler and its return on 3/3 starts. The level was −2. | Reached the native HideCursor level update and resumed guest dispatch on 3/3 starts. The level was −2. |
| First unhandled service on the returning path | PBOpen on 3/3 starts with a register-preserving callback and 3/3 with a packed screen size in D0. | PBOpen on 3/3 starts. The installed diagnostic reported its service refusal at modeled cycle 149,985,352 each time. |

The temporary Mac diagnostic installs a callback before normal disk handoff.
The 286 diagnostic changes the screen-size pointer to an existing RTS in
its own read-only 68k entry table. Calling that RTS executes no cursor
operation. Positive and negative authored disk controls ran on both the
normal and modified configurations before the selected disk.
The Mac service classifier admits only an actual lookup from one of the
two dispatcher call sites. Three additional authored 286 controls distinguish
a refused PBOpen from a different refused OS service and an earlier
unsupported instruction. [Paired runner](../../scripts/Test-DiskCursorBoundary.py)
and [Mac service classifier](../../scripts/Test-StartupServiceLabels.py).

### The Mac asked to open the startup screen

In both returning Mac diagnostics, the complete counted filename passed
to PBOpen matched the boot header's `bbScreenName` in all three cold
starts. Comparing the final path component gave the same unique match.
The test compared all seven live header names with ASCII case folding.
Each diagnostic passed 49 authored controls, including duplicate fields,
path components, invalid pointers and an unrelated service.
[Name observer](../../scripts/Test-PBOpenName.py) and
[68k comparison routine](../../probes/mac128k/pbopen-name.S).

A separate read-only metadata check enumerated the ten catalog entries
on the supplied disk and compared their counted names with the seven
header fields using the same folding. The System and Finder filenames
were present. The startup-screen filename was absent. The next File
Manager test can therefore exercise an actual lookup and its file-not-found
return on this disk. The 286 trial established the PBOpen request. The name
and directory comparisons were measured separately from the 286 execution.

## Artifact identities

| Artifact | SHA-256 |
| --- | --- |
| Normal Mac ROM | `8d6fa54fdf410655e8b50189093d216e837e20be81ea42fa8bd217e654d3ec46` |
| Normal 286 installer | `9fbe535830081293d29ed04f52208c54d1d5b9bbba54977606bbb92c80c0fc3c` |
| Installed normal fixed disk | `e143595783fc5f9ca40213b33ec0eaae33a31921900defc447303688f57430f8` |
| Normal build manifest | `ee9fd74cc8fad069ebdd7414bc199cbc54f8ba7d2842e8076f526e745fa10028` |
| 68 generated cold boots | `670f1f2e37b3d642496874510d32bfc31b2ade84f81457b21b463cda5280eb7c` |
| Paired cursor entry and installed 286 PBOpen comparison | `8b50f8c42016fea2d0ad7f5ff22f62a67abcdd161dc74f803b3c3b180a72d221` |
| Normal Mac post-BlockMove call | `339ae376b119eb7a73255420f9165b2f08f8be6cf0a48c72a1173f48f4f526fb` |
| Selected read-only System Disk | `1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647` |
| Mac PBOpen identification, preserving callback | `becb0ad4dbca19dd52d1923b297a5e39984567906959c68b5b23d5c758f6fdaa` |
| Mac PBOpen identification, packed D0 callback | `fe6844b071b767a94d2d71e410bbba6ced69c2f0c054687fb6ee5952652dce3a` |
| Independent 286 PBOpen identification | `8e312fd3e36b95dbca22db946bbcdccc945d359fcd8fef8c7b348bf61fd11adf` |
| Mac PBOpen filename comparisons | `02a62b68172e79c4cf511de1786a594b142a317ba710bbddc2ba0d6cbe1040c5` |
| Boot-header names compared with the disk directory | `dffdeafc6cb2133539a6fcbd130a7e7d69eb0a124aaee3f8e36109a52c7b3a36` |

Use the [developer build instructions](disk-startup-build-20261119.md)
to build or qualify the normal pair. The optional original-disk test
accepts a generated qualification directory and its SHA-256, the read-only
external disk, the two pinned BootHush executables, and the same toolchain.
Its diagnostics are built into a separate output directory. The original
disk and diagnostic installers are outside the normal distribution.
