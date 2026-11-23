<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0240 - Disk-supplied BlockMove calls on both startup targets

`tests/startup-block-move.S` runs through `scripts/Test-DiskStartupBuild.py`
on the normal Mac ROM and installed 286. External observations check actual
destination bytes, alias-aware overlap, preserved registers, full status,
invalid-span refusal, RAM patch precedence and restored native dispatch.
The [paired qualification](../../docs/development/block-move-20261123.md)
records the artifacts and observed scope.

The independent Macintosh register suite `scripts/Test-MacStartupTraps.py`
passed seven authored cold boots on the final paired-build ROM. The new
disk relocated its own code before moving 65,540 overlapping bytes through
two RAM aliases. It called the actual GetTrapAddress result by JSR, copied
five bytes from the linked ROM, and checked the copy against that ROM file.
Register observations included the preserved source and destination, stack,
high D0 word and X both set and clear. The guest finished at model cycle
5,457,138. Report `C:/Repos/.task-temp/mac-startup-traps-blockmove-20261123-a/report.json`,
SHA-256 `7449b106ab19e0f1ab9757aada2ca6bfb711b681e5f9b1ec01a7ec46ffdfa08a`.

The [subsequent original-disk trial](../../docs/development/system-disk-dispatch-20261123.md)
followed the Mac past the trap return to address zero and classified the
exception at the common ROM stop. The installed 286 also resumed guest
dispatch after BlockMove.
