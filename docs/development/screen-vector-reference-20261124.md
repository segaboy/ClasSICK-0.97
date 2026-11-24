<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# Boot disk for observing the original 128K screen-size vector

The disk calls the routine already installed at `$0810` and displays which
registers or caller-owned memory windows changed. Three independently
authored firmware callbacks and a missing vector produced their expected
results in BootHush. No original firmware or physical Mac was exercised.
The original routine's calling convention is still open.
[Complementary experiment using the selected System Disk](screen-size-candidates-20261124.md).

## Boot and call

The 409,600-byte raw disk uses the project's generated MFS carrier. The
first two sectors contain new position-independent 68000 code. The first
word is `LK`, the branch at disk offset 2 transfers to offset 138, and
the header version is zero. The probe performs its own call before any
System or Finder file is needed. The authored test firmware reads these
sectors over its normal IWM path and enters at offset 2. Inside Macintosh
III-42 documents the two-sector startup read. The available description of
the offset-2 branch postdates the original ROM. Acceptance of this version
and header on original firmware remains a hardware/reference test.
[Startup handoff sources and assumptions](../specifications/SPEC-0133-boot-handoff.md).

The caller reserves 1 KiB below the incoming supervisor stack, avoiding
overlap with its own two sectors. It masks interrupts, gives the data
registers distinct sentinels, points the seven address registers to separate
16-byte buffers, and supplies two valid pointers and two sentinel longwords
in a 16-byte stack argument area. A present routine receives a normal
subroutine return address. The disk leaves the vector intact, observes
results only in its own registers and storage, clears temporary stack data
and halts on a stable display. It assumes working 128K main-screen hardware
and enough free startup stack. It cannot capture a routine that never returns,
an arbitrary returned structure pointer's contents or writes outside the
chosen buffers. A changed unrecognized result is labeled `other-change`.
[Caller](../../probes/mac128k/screen-vector-reference.S).

## Read the screen

A single bar near the top means the caller started. A completed result adds
25 rows, each with a left reference tick and a second tick. Read from top
to bottom. The second tick starts at x=32 for column 0. Each column adds
16 pixels. A machine-readable copy of these categories occupies the first
30 bytes of the main display. The runner waits for the caller's final
`SVR1` signature before reading it.

| Row | Column meaning |
| --- | --- |
| 1 | 1 = vector absent, 2 = callback returned |
| 2–9 | D0 through D7, in order |
| 10–16 | A0 through A6, in order |
| 17–23 | 16-byte buffers originally addressed by A0 through A6 |
| 24 | 16-byte argument/result area at the call |
| 25 | Stack delta on return. 0 = balanced, 1 = +4 bytes, 2 = +8 bytes, 3 = another delta |

| Column on rows 2–24 | Result |
| ---: | --- |
| 0 | Unchanged |
| 1, 2, 3, 4 | Longword equals 512, 342, 64, or 21,888 respectively |
| 5, 6 | Longword equals the packed 342/512 or 512/342 pair respectively |
| 7, 8, 9 | Main framebuffer address, zero, or another change respectively |
| 10 | Caller memory begins with a zero-origin 512 × 342 rectangle |
| 11 | Caller memory begins with a main-screen bitmap, 64-byte rows and those bounds |

For memory windows an unchanged first longword with a change elsewhere
is column 9. Recognized head values take priority when several bytes changed.
Word-sized or otherwise unrecognized writes may therefore land in column 9.
The absent-vector display has zeroes in rows 2–25 because no call ran.

## Qualification and reuse

| Firmware control | Observed result |
| --- | --- |
| Absent | Explicit missing-vector status |
| Register result | D0 packed 342/512, D1 row length 64 |
| Caller-owned outputs | D2 width 512, rectangle via A0, tail-byte change via A1, reversed packed dimensions in stack slot |
| Bitmap and stack cleanup | Bitmap via A2, changed stack slot, stack advanced four bytes |

All four controls passed once with raw media and once with a Disk Copy 4.2
container. A second build reproduced the two disk files, four firmware
images and JSON report byte-for-byte. The external-file route also reproduced
the bitmap result using the authored bitmap firmware. An independent check
compared all 25 rows of each authored
control's rendered 512 × 342 monochrome display to its expected tick
positions. No reference framebuffer is collected by the runner.
[Test driver](../../scripts/Test-ScreenVectorReference.py) and
[authored firmware controls](../../probes/mac128k/screen-vector-reference-fixtures.S).

| Artifact | SHA-256 |
| --- | --- |
| `screen-vector-reference-400k.img` | `74338a9aaa11f50e6ce12f80a7c1c2dfdc3c3ae00a23e5baa865b107f72b32c3` |
| `screen-vector-reference.dc42` | `89501b92e6feb6eaa51c0438439ada770aff4e5d100337c21868aebd6cdd8d83` |
| `report.json` | `305df44b6ca8aa432192c8ab407419761758f75927be73485880ef5865002004` |

```powershell
python scripts/Test-ScreenVectorReference.py --m68k-bin $m68kBin --emulator $bootHush --output $newOutput
```

The runner checks tool identities, boot code relocations, the generated
disk, the DC42 round trip and callback observations. A separately
designated reference can use the same caller via `--qualified`,
`--reference-rom` and `--reference-sha256` with a new output directory.
For physical use, transfer the DC42 image to a classic Mac with a
400K-capable drive. Set Finder type `dImg` and creator `dCpy` if lost
during transfer. Restore to a blank double-density disk and verify the
read-back logical bytes against the raw image hash above. A subsequent
cold boot on a 128K Mac that displays the completed rows would establish
acceptance for that machine and ROM. [DiskCopy format](https://ciderpress2.com/formatdoc/DiskCopy-notes.html).
