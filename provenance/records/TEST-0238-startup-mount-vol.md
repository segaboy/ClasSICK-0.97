<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0238 - Mount a generated MFS volume on both normal startup targets

`scripts/Test-DiskStartupBuild.py` installs the developer 286 runtime on a
fresh disk and runs `tests/startup-mount-vol.S` on both targets. The disk
callers independently read the published VCB queue, returned PB values,
disk-derived MFS metadata and map, and subsequent system allocation. The
test includes failure codes, unchanged source media and patch precedence.
The [paired qualification](../../docs/development/mount-vol-20261122.md)
records the images, observed outcomes and limits of the test.

The separate `scripts/Test-MacStartupTraps.py` suite passed six cold boots
on the final paired-build ROM. Its authored caller obtained the mount entry
through GetTrapAddress and used JSR with a stack-resident parameter block.
It recovered nsDrvErr with D0's high word and A0 preserved. A second call
through vector 10 used a mirrored parameter block and returned noMacDskErr
from media with a blank master directory. Another disk's mirrored pointer
into private runtime RAM reached the terminal path without returning.
The report at `C:/Repos/.task-temp/mac-startup-traps-20261122-b/report.json`
has SHA-256 `ec59fd0fae79fb2ff9f51f53ff9dea1d081d27b25566c5c68526d09cd4c3c4d6`.
