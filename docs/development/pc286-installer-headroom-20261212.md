<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# 286 installer headroom - receipt

2026-12-12; IMPL-0194 / TEST-0256. This is a build-tooling change, not a service. It
exists because the System Disk startup payload was 92 bytes below the installer's old
43,008-byte ceiling (see the
[InitApplZone receipt](system-disk-init-appl-zone-20261212.md)), so no further service
could be added without it. Developer build on Linux; the pinned Windows qualification
has not been run.

## What changed

| Item | Before | After |
| --- | --- | --- |
| `INSTALLER_MAX_PAYLOAD` (`scripts/pc286_loader.py`) | 5 x 17 - 1 sectors = 43,008 bytes | 6 x 17 - 1 sectors = 51,712 bytes |
| Installer stage maximum | 45,568 bytes (89 sectors) | 54,272 bytes (106 sectors) |
| Installer-stage floppy track reads | cylinder 0/1, then cylinder 2 heads 0 and 1 | the same, plus cylinder 3 heads 0 and 1 (read only when sectors remain) |
| Floppy bootstrap failure branch | two-byte branch | unchanged up to 89 stage sectors; a stage beyond 89 sectors uses a near jump behind each read, because the failure code is out of two-byte range |

The hard-disk boot sector and the installer already advanced the cylinder every four
heads of 17 sectors (the `PAYLOAD_SECTORS gt 67` rule), so neither assembly source
changed. The installer's scratch offset now follows the stage maximum, which is why the
installer floppy of the current build differs from the one in the InitApplZone receipt.

The real limit for the 286 payload is the near-segment budget: payload plus BSS must end
below `0xF000` (61,440). The current payload is 42,916 bytes with 11,149 bytes of BSS
(end 54,065), so about 7,375 bytes of room remain before the stack. This receipt raises
the installer ceiling to match that budget; it does not change the budget.

## Results

| Check | Result |
| --- | --- |
| Floppy bootstrap images for stages of 1, 14, 15, 29, 30, 60, 70, 88 and 89 sectors, with and without payload verification | byte-identical to the previous builder |
| Floppy bootstrap images for 90 and 106 sectors | built; a stage of 106 sectors plus one byte is refused |
| `Test-BootHushPC286LoaderBounds.py` on BootHush `2378dc42a9400c7bdfe3548044008dfd7eaca1e0cce83a675af59205d8c938b8` | status `pass` |
| Installed-payload cases (product installer, 60, 67, 68, 84, 85 sectors) | pass as before |
| New installed-payload case at 101 sectors, full install on a blank model disk, then cold load | passes; last sector read back from guest memory |
| 102 sectors | rejected by the media builder |
| Installer-stage floppy: full load, checksum corruption, read failure at 2:0:1, 2:1:1, 3:0:1 and 3:1:1 | POST `0xA5`, `0xED`, `0xEE`, `0xEE`, `0xEE`, `0xEE` as expected |
| Rebuilt System Disk installer (the InitApplZone sources, before A04F) twin builds | byte-identical to each other |
| Mac128K ROM | unchanged, `e0479b155e9b9dbe89385f1b0a5df09054e7028285bf660da03b349a2acd49e1` |
| Installed hard disk after the installer runs on a blank 21,411,840-byte disk | unchanged, `58384fda901c5e8cde7c4fbbe1a39257bbbae470401e4ee6e0df72b415f075b2`; matches the manifest |
| Installer floppy | changed, `6121fa3ddef180a207b5e48429702e72567ead38e688728e6783583dd178ffeb` (was `0de3c6d111d29343b2b2399907dd41cb9bde3af97a27e6fb7fdc3c1a4f9e5853`) |
| System Disk image hash after the run | unchanged, `1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647` |

Because the installed disk and the ROM are byte-identical, the earlier service results
on both targets are not repeated for this change; the A04F slice
([receipt](system-disk-rdrvr-install-20261212.md)) is the first to use the room, and its
full regression runs are on the build that includes both. Source hashes:
`scripts/pc286_loader.py` `297ab54327a16e6b0e14a46470ec891526f956607e9d74642ace7bae9c987e4a`,
`scripts/Test-BootHushPC286LoaderBounds.py`
`b9b6b2efb0a8a7161975a14484342b5409c5fc8eaec7fdc4dae1952e905c2091`.

## Limits

Older receipts still quote the 43,008-byte limit; they describe the state when they were
written. `Test-BootHushPC286DiagnosticInstall.py` and
`Test-BootHushPC286HardDiskLoader.py` use their own, older stage layouts and were not
affected or rerun. No physical media was used. The installed disk's size, layout and cold
load for payloads up to 101 sectors are exercised only in BootHush.
