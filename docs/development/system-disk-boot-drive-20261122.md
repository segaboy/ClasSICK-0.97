<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# The replacement ROM mounts the original System Disk

On November 22 the Mac ROM mounted the owner's System Disk 690-5003-C,
returned to the disk's startup code, and reached another ROM call in all
three cold boots. The next unimplemented service was **BlockMove** in three
separate diagnostic boots. Finder and the System desktop remain ahead.

## What changed

The [preceding build](mount-vol-20261122.md) could mount an authored disk
when its caller supplied drive 1 explicitly. On the original disk the same
build entered PBMountVol, returned an error and reached PBControl. A
[diagnostic on the same product sources](mac-mount-outcome-20261123.md)
identified the returned error as paramErr (−50) in all three cold boots.
The generated caller supplied its own drive number. Startup code also
needs a way to discover the drive that supplied its boot blocks.

Both targets now publish the internal floppy's Macintosh drive number, 1,
as a big-endian word at $0210 after reading its boot blocks. The installed
286 reads the original floppy through BIOS drive 0. Its guest sees the
Macintosh numbering. The mount routine still checks its caller's drive.
The same successful generated callers now read $0210 themselves before
mounting and verify the returned volume metadata. The exact timing of
the original ROM's initialization remains an inference. See the
[startup globals contract and period sources](../specifications/SPEC-0137-startup-globals.md).

## Cold trials on the supplied disk

| Measurement | Before the drive word | After the drive word |
| --- | --- | --- |
| Normal Mac ROM | Entered PBMountVol, took its error path and returned. | Entered PBMountVol, took its success path, returned to disk code and entered the next Line-A trap. |
| First service declined by the Mac, separate diagnostic | PBControl, three of three runs following the mount error. | BlockMove, three of three runs following the successful mount. |
| Instructions completed in the two loaded sectors | 914 on the error path. | 912 on the successful path. |
| Normal installed 286 | 36 interpreter calls, then POST $D2. | 36 interpreter calls, then POST $D2. Neither NewPtr nor PBMountVol was reached. |

The corrected normal ROM reached the four ordered boundaries at 4,468,042,
10,703,646, 10,703,878 and 10,703,976 modeled cycles in one boot. Each
cycle matched an independent cold replay. The mount-failure branch was
unreached within 16 million cycles. The [normal trial runner](../../scripts/Test-StartupServiceBoundary.py)
first installed the candidate on a fresh 286 fixed disk and ran an
independent authored caller on both targets. It checked the matching twins
and disk hashes before and after the selected trials.

On the 286, a [separate transfer-aware CPU diagnostic](m68k-register-alu-20261122.md)
completed 35 guest instructions and returned its unsupported-instruction
status at $80E6 in both cold boots. The normal installer's POST identifies
the failed dispatch; the diagnostic supplies the guest PC. The failing
instruction was not inspected.

## Reproduction identities

The two builds were byte-identical. All 50 generated cold boots and both
focused hosted startup tests passed. The generated mount callers covered
ordinary and locked volumes. A poisoned-memory test checked both bytes
of BootDrive, surrounding memory, and short-window refusal.

| Input, build or report | SHA-256 |
| --- | --- |
| Original disk DC42 | `1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647` |
| Corrected 64 KiB Mac ROM | `ee08b916f1027c6886a4fe842566f7852d580a638a04f9599b29730c641016c7` |
| Corrected 286 installer | `14407eed540cfe499848c25a89f3d13187129f740fa72610fa11108f62235f5b` |
| Corrected installed disk | `98e6e60bc87ae693f3380e94d9082fa7c277c7cb0be725f895b86b075542afa4` |
| Corrected build manifest | `f8d9d206943995cfad41d0640fbf956f37051861dbcdbdc2fdaf4ce1d2e08d52` |
| Corrected generated controls | `947fc8a48f874fcd0510913cdaf1359d015f064eb1cae75edb13cf81573cdebb` |
| Normal original-disk trials before / after | `5211ed118af46666c79dc85b6751cbb2f1af33a04a33d2372a4b748aa9b45ed0` / `b0f4a3d09c42425df2037b63a4fa4af1a6f4a417512722aeba6607cbe893ecd3` |
| Service-name diagnostic qualification before / after | `58bbfcaccc282ee325b5d29783eae92e8fab06b2f8cd15c2e2ba2007714de860` / `9b131011229f83187a9938a14890c01b2360dad57166ca2c87c60ed785c4180c` |
| Service-name original-disk trials before / after | `421f6386a7658b5271c97867ec0b888d39c2411eb4414bae8b43b7c7d7924242` / `84a58956b8eb8c3cfbbd316eca691548615191c7effdb261ef4bc19852786a2a` |
| Separate 286 diagnostic original-disk trials | `508b7b495f5139a7d28d4d39b18cdcdc018f806315dea2ca04b064a2719873d6` |
