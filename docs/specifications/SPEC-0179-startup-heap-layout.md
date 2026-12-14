<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0179 - Placement of the startup system and application zones on the Mac (supersedes SPEC-0146's placement)

2026-12-14; SRC-0656 / IMPL-0206 / TEST-0268. SPEC-0146 put the system zone at `$A000` to `$10000` and the application zone at
`$10000` to `$1A700`. The selected disk's Finder then asks `_LoadSeg` for segment 2, whose code is larger than the 42 KB that
application zone holds (decision H1), so the startup profile refused it and stopped. The two zones now sit like this:

| Region | Bytes | Role |
| --- | --- | --- |
| `$0B00` to `$4000` | ROM variables, mount work, resource work, ROM stack (top `$4000`) | unchanged |
| `$4000` to `$7600` | system zone (`CS_STARTUP_SYS_ZONE`, `CS_STARTUP_SYS_LIMIT`) | first block `$4080`; `bkLim` of its record is `$7600` |
| `$7600` to `$A000` | outside both zones | boot stack (`$7800`), the boot blocks (`$8000`), authored tests' traces and fixtures (`$9100` to `$9CFF`) |
| `$A000` to `$1A700` | application zone (`CS_STARTUP_APP_ZONE`, `CS_STARTUP_HEAP_END`) | first block `$A080`; largest handle `$1067C` bytes |

Every address of the old layout moves by `$6000` down (system `$A0xx` to `$40xx`, application `$100xx` to `$A0xx`) and the
system zone's room shrinks from `$5F80` to `$3580`. The 286 installer shares the constants. `personality/system1/startup-heap.h`
holds them; the system zone's end is checked wherever the old code treated the application zone's start as that end
(`startup-heap.c`, `startup-launch.c`, `startup-zone.c`, `platform/mac128k/disk-startup.c`).

`_SetApplBase` (SPEC-0156): a start at or above `$A000` is refused through the stop; a lower one is ignored (noErr, `MemErr` 0).
The selected disk's boot code asks for the system zone's start plus `$4300`, which is `$8300`, so it is ignored as before.

The system zone is now small (about 13 KB), and a request that does not fit it still stops the profile. Decision H1 stays open for
the owner: the layout above was chosen under the standing instruction to keep going, the alternative being a larger system zone at
the cost of the application zone.
