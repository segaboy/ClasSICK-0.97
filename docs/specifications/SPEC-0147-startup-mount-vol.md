<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0147 - Mount the startup disk using PBMountVol

2026-11-22. IMPL-0177 / TEST-0238. The published 1985 File Manager
specifies synchronous PBMountVol in *Inside Macintosh* II-103, and the
public volume control block (VCB) and its queue in II-125–126. SRC-0630
records the reviewed interface facts. Existing SPEC-0111/0112/0115 define
the independent sector transport and MFS validation used by this service.

The ordinary A00F trap resolves slot 15 through the current trap address
directory. Its parameter block starts at A0. The signed word at +22 selects
the internal drive (1). On success it becomes the mounted volume's negative
reference, -1 for this single-volume profile. The word at +16 and the low
word of D0 receive the OS result. Preserve the remainder of D0 and A0,
and return the register-trap condition codes from testing the result word.
Execution continues after an ordinary File Manager error. Patched calls
use the installed RAM handler. A Macintosh caller can also use JSR to the
plain ROM address returned by GetTrapAddress.

## Media and errors

Keep the physical drive reader used to load the boot blocks alive. The
Mac reads the attached internal IWM floppy. The 286 reads the separately
attached startup floppy through the installed runtime. A first call on
drive 1 acquires logical sectors 2 and 3 and validates the MFS signature,
geometry, directory overlap, allocation map and free count. Keep the
decoded volume and its stable device binding online until reset. This
contract covers a single continuously attached disk.

| Condition | Result in D0.w and ioResult |
| --- | --- |
| Successful first mount | noErr, 0 |
| Zero or negative drive | paramErr, -50 |
| Positive unconfigured drive | nsDrvErr, -56 |
| Already online in drive 1 | volOnLinErr, -55 |
| Acquired sectors lack the MFS signature | noMacDskErr, -57 |
| Invalid MFS metadata or map | badMDBErr, -60 |
| Read failure | ioErr, -36 |
| Insufficient system heap | memFullErr, -108 |

An error leaves the input drive word, existing queue, default volume and
heap cursors unchanged. Failed mount attempts may update private disk-read
scratch. Repeated or invalid drive requests consume no additional disk
reads. The error mapping for other formats assumes the native one-drive
MFS profile. External file systems, eject/offline/unmount, an alternate
default volume and concurrent requests remain outside its scope.

## Guest-visible mounted volume

Allocate 1,566 bytes from the existing SysZone only after validation
and reserve the allocation for the mount's lifetime. Write the public
94-byte VCB followed by its 960-byte packed MFS map and a 512-byte buffer
containing the acquired master directory sector. The VCB holds a zero
link, queue type 5, MFS signature, validated dates, attributes, geometry,
file/free counts, next file number, counted volume name, drive 1, disk
driver reference -5, native MFS identifier zero, volume reference -1,
and the correct guest pointers/length. The clean flags and reserved fields
start at zero. The three guest pointers DefVCBPtr ($352), VCBQHdr.qHead
($358) and VCBQHdr.qTail ($35C) all point to the committed record.
The initial queue header at $356 has zero flags and NIL links. A first
mount requires an empty queue and default slot before publishing.

The ports accept an even 24-byte parameter block in the released-overlay
low 4 MiB RAM aperture, including whole spans in its 128 KiB physical
mirrors. Protect low memory below $828, the Macintosh native workspace
at $B00–$2BFF, active return slots and the prospective or existing VCB.
Reject spans crossing a physical wrap or containing unavailable memory.
The active stack cannot overlap the new allocation. These admission rules
preserve kernel and caller state on the bounded startup targets. Unsafe
parameters and inconsistent ownership use the native terminal/guard path.

Macintosh reads mask interrupts and use a separate 2,048-byte NOLOAD
workspace ($2000–$27FF) and 1,024-byte downward service stack
($2800–$2BFF). The assembly entry preserves the original guest call frame
and restores it before returning. The 286 holds its scratch outside guest
RAM and preflights its fixed banked RAM before publishing. Both targets
use the same public VCB encoding. This disk read and visible mount do
not establish subsequent file access or a completed System/Finder boot.
