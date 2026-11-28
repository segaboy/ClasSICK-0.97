<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0244 - Directory-sector reuse and the caller of the screen-size routine

The [MFS test](../../tests/mfs-volume.c) counts provider calls on an
authored two-sector catalog with several names in the first sector. It
checks matches, misses, failed reads, destination preservation and a
retrial after media changes. The paired disk-startup suite exercises
PBOpen through each target's public 68k trap interface.

A separate [screen caller experiment](../../scripts/Test-ScreenSizeCaller.py)
uses authored controls to qualify its observations before running the original
System Disk. It records categories at bounded checkpoints. The diagnostic
screen callback is outside the normal ROM and 286 runtime.
[Artifacts and results](../../docs/development/system-disk-directory-20261128.md).
