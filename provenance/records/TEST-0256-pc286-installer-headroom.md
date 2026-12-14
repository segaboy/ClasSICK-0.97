<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0256 - Loader bounds at the six-track ceiling

2026-12-12; IMPL-0194. `Test-BootHushPC286LoaderBounds.py` now also installs and cold
loads a 101-sector payload on a blank model disk, rejects 102 sectors, and exercises
read failures on each of the four installer-stage tracks, including cylinder 3. It
passes on a Linux BootHush developer build. Floppy bootstrap images for stages up to 89
sectors match the previous builder byte for byte, and the System Disk startup build
yields an identical Mac ROM and an identical installed disk; only the installer floppy
differs. These are developer-build results; the pinned Windows qualification has not
been run.
[Exact identities and limits](../../docs/development/pc286-installer-headroom-20261212.md).
