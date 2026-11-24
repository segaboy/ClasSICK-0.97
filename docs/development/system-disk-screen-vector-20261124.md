<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# Where the original System Disk goes after BlockMove

On November 24, three cold starts on each target showed the disk copying its
System filename out of the boot header. The normal Mac ROM subsequently
called zero through the screen-size vector at `$0810`. On the installed
286, two consecutive instructions read the longword at that same address
and called zero through an address register. The later Mac Line-F exception
and 286 stop at `$0144` occur downstream of this transfer.
[Previous product build and cold starts](system-disk-dispatch-20261123.md).

| Checkpoint | Macintosh 128K ROM | Installed native 286 |
| --- | --- | --- |
| Before BlockMove | `SysResName` differs from the boot-header field | Guest `SysResName` differs from the same field |
| After BlockMove | All 16 bytes at `$0AD8` match the field. The arguments were source `$800A`, destination `$0AD8`, length 16. | All 16 bytes match when the native service returns to the guest dispatcher. |
| Next indirect call on the normal product | Reads at `$0810` and `$0812` immediately precede the call to zero, six steps from the service return. | A four-byte guest read at `$0810` immediately precedes the register-indirect call to zero. |
| Next unsupported service with a returning test callback | `HideCursor` in six of six diagnostic boots | Callback substitution was tested on the Mac only. |

The filename check has a positive caller and a negative caller whose source
field differs in its last byte. On the Mac, two independent changes of the
pointer at `$0810` redirected the original disk's call to the chosen
addresses, `$40FE00` and `$40FE10`. Changing the adjacent `$0814` alone still
produced a call to zero. Each configuration ran three times. Six authored
286 disks separately qualified the native call and memory metadata. The
selected image and installed runtime retained their verified identities.
[Paired filename check](../../scripts/Test-StartupSystemName.py),
[Mac pointer experiment](../../scripts/Test-MacScreenVectorCall.py) and
[286 interpreter observations](pc286-screen-vector-call-20261124.md).

## What the disk requested after the screen callback

Eight hypothetical callbacks all returned to the disk and reached the next
Line-A entry seven instructions later. The caller did not read either of
the supplied rectangle or bitmap structures before the observed stop.
To identify the service, two diagnostic builds kept the normal Line-A
dispatcher and classified only a lookup it declined. One callback preserved
all registers. The other returned a packed screen size in D0. Both
reached `HideCursor` in three cold boots each. A separately qualified run
with the vector left alone reached no unhandled service in three cold boots.
[Callback experiments](screen-size-candidates-20261124.md) and
[service observer](../../scripts/Test-StartupServiceLabels.py).

This narrows the next two pieces of startup work. The disk needs a callable
screen-size routine on both targets and, on the measured Mac path, a working
cursor service after it returns. Eight candidate results passed the same
short stretch of guest code, so the historical return convention is still
open. A project-authored 400 KiB disk now tests register, stack and output
buffer conventions against an installed callback. It passed eight cold boots
with authored firmware, across raw and Disk Copy 4.2 media. Its acceptance
on original hardware remains unverified. Neither product has opened the
System file or started Finder in these trials.
[Reference disk and screen-reading guide](screen-vector-reference-20261124.md)
and [published interface names](../../provenance/records/SRC-0631-screen-size-vector.md).

## Reproduction identities

The November 23 product manifest SHA-256 is
`597b0ccc0a21b806bce683015f9a07f95f65e708086cab174555e3c1c3c8049e`.
The selected read-only disk SHA-256 is
`1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647`.
The transfer observer comes from BootHush commit
`4912e92b0c2d8f78a5b73da28334f36eb1435f47`. The 286 observations use
the existing native interpreter from the installed November 23 build.

| Report | SHA-256 |
| --- | --- |
| Paired filename copy | `4df1af9ae6e4b870b680946865751172809d0ffac8882567b8a91fcb8c259b74` |
| Four Mac vector configurations | `7de646d140548ee910149ec989112ff97e35373f77703dcbe185987730f92ff0` |
| Normal 286 and six controls | `aa6e0b461e3fc8354177b999b197e877a3596ed38fb5e1866f652fcd3fa68f45` |
| Eight callback conventions | `dda8370cf9b3fe878738e7a63508e64620cf1417733ee2d6e07db9cb20a6c69c` |
| No callback, qualification / selected disk | `2e8cc801e6d77d6da4c447ad25486aaf0ca6f80f5bf64d7a04c89fee2da4590b` / `b525fff37c32109beb8ee9faecd15ff546283a4303ad04c500fff80a3ce3d71c` |
| Register-preserving callback, qualification / selected disk | `70df35bc9f65449eb1769c518bb009cecabc4563c5ce5e31a42b70bbbef790bb` / `be0f2c47f7cacd74b1d3a73c0be12d292d4d6d5616570fe40aeea96da167555c` |
| Packed D0 callback, qualification / selected disk | `0e6cc8f24d6647aa63ae2530ce8db09276eb0432e804f9782ea7c1a4982ac200` / `24b40aff4d79c36e00e0418f044b678adee6bfa68529d3f7246d907423b3e695` |
| Reference floppy and authored firmware controls | `305df44b6ca8aa432192c8ab407419761758f75927be73485880ef5865002004` |
