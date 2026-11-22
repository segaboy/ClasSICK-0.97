<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0630 - Original Macintosh volume mounting

The lead reviewed the published 1985 Addison-Wesley edition of Apple's
*Inside Macintosh*, using the owner's copy identified in SRC-0071. This
review used the public interface definitions for SPEC-0147.

| Printed page | Interface fact |
| --- | --- |
| II-103 | PBMountVol is synchronous. The caller passes a drive number in the word at parameter-block offset 22 and receives the mounted volume's reference there on success. The result word is at offset 16. The first mounted volume becomes the default. |
| II-125–126 | The system heap holds a volume control block for each mounted volume. The block identifies the drive and volume, retains the disk metadata, and links into a queue. |
| II-390 | The published type of a volume-control-block queue entry is 5. |
| III-228, III-231 | DefVCBPtr is at $0352. The ten-byte queue header VCBQHdr starts at $0356. |

The generated test disk, sector contents, allocator placement, I/O
implementations and test programs are project work. The numerical value
chosen for this profile's first volume reference and the memory layout
used for internal staging are implementation decisions.
