<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0245 - System resource map acquisition on Mac128K and installed 286

The [host tests](../../tests/startup-resource-map.c) check name selection,
fork boundaries, fragmentation, wide offsets and atomic publication with
nonzero output canaries. The [paired runner](../../scripts/Test-StartupResourceMap.py)
compares every byte of the independently generated map after target execution.
It injects a read error in its second allocation block and checks every
destination byte. The optional read-only original-disk trial observes the
disk's actual trap and records the two lengths without exporting its map.
[Inputs, measurements and results](../../docs/development/system-disk-resource-map-20261129.md).
