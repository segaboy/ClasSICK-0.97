<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0228 - Startup pointer publication

`tests/startup-globals.c` checks the entire guest buffer, including the vectors
preceding the writable window and the bytes after it. It exercises exact
minimum capacity, a one-byte short window and a null pointer.

The hosted CTest `startup.low-memory-pointers` passed on 2026-11-19.
Both native handoff builds use the same freestanding implementation.
The [disk handoff receipt](../../docs/development/boot-handoff-20261119.md)
records the authored disk controls and supplied-disk observations.

On November 22 the whole-buffer host test exercised both initializers,
including refusal before either byte of the drive word was written. Generated
68k callers used the word to mount ordinary and locked MFS media on both
targets. The replacement ROM then mounted the original System Disk in three
cold trials. [Results and build identities](../../docs/development/system-disk-boot-drive-20261122.md).
