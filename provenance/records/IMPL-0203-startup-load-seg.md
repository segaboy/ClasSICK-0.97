<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0203 - LoadSeg service

2026-12-13; SPEC-0171 / SRC-0653 / TEST-0265. `cs_launch_load_segment` (with its input and output
types) is added to `personality/system1/startup-launch.c/.h` and `cs_launch_out` gains the jump table
length. On the Mac, `cs_mac_load_seg` in `arch/m68k/disk-startup-get-resource.S` and
`cs_mac_load_seg_request` in `platform/mac128k/disk-startup.c` validate the three-part stack frame,
call the core and, on success, overwrite the trap's return address and the segment number with the
address of the loaded entry's `JMP` so that one `RTS` resumes the caller with its own return address on
top; they register slot `$1F0` and admit only the word `A9F0` for it. The launch request also publishes the
resident map and the jump table length for later calls. No third-party code or protected payload was
imported. Claude wrote and verified the change; human provenance review and physical behavior remain
separate. [Builds, tests and limits](../../docs/development/system-disk-launch-20261213.md).
