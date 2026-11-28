<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0151 - Synchronous PBOpen on the mounted startup disk

The Mac ROM and installed 286 implement the ordinary $A000 call for a
counted, simple ASCII file name and version zero. A0 addresses the
parameter block. Its volume word selects the current default (0), first
drive (1), or mounted startup volume (-1). Read the directory from the
mounted block device. Fold ASCII case when comparing names. Return
fnfErr (-43) only after reaching the validated directory end.

During a single lookup, read each visited directory sector once and decode
its entries from that buffer. Discard the sector identity when the lookup
ends or fails. A retry must see the current medium and retry any failed read.

Write the signed word at ioResult (+16) and in D0.w. Preserve ioRefNum
(+24), the upper half of D0, A0, the guest stack and other caller
registers. On a normal error return set the condition codes from the
result word. A guest replacement installed in the trap table takes
precedence over the native lookup.

The startup profile explicitly handles these additional errors.

| Condition | Result |
| --- | --- |
| Empty name or ASCII control character | bdNamErr (-37) |
| Volume unavailable or unknown | nsvErr (-35) |
| Permission byte outside 0–3 | paramErr (-50) |
| Catalog read failure | ioErr (-36) |
| Malformed MFS directory | badMDBErr (-60) |

A matching catalog entry requires a real open-file reference. Stop there
until access-path allocation exists. Also stop on device names, qualified
paths, nonzero versions, extended input names, or a potential equal-length
catalog match requiring extended-character collation. Leave the parameter
block untouched on those stops. Guest parameter and name spans must be
accessible and clear of native protected storage and active return frames.
[Published interface](../../provenance/records/SRC-0633-startup-open.md).
