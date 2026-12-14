<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0194 - Installer payload ceiling raised to six tracks

2026-12-12; TEST-0256. `scripts/pc286_loader.py` now allows an installer payload of up
to 101 sectors (51,712 bytes) and a 106-sector installer stage. The floppy bootstrap
reads two more tracks (cylinder 3, heads 0 and 1) only when sectors remain, so every
stage up to 89 sectors yields the bytes it did before. A stage of more than 89 sectors
puts a near jump behind each read, because the shared failure code is out of reach of a
short branch. The hard-disk boot sector and the installer already wrapped the cylinder
every 68 sectors, so they are unchanged. The 286 near-segment budget (payload plus BSS
below `0xF000`) remains the enforced cap. No third-party code or protected payload was
imported. Claude wrote and verified the change; human provenance review and physical
behavior remain separate.
[Builds, results and limits](../../docs/development/pc286-installer-headroom-20261212.md).
