<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0243 - A disk-backed PBOpen miss and the next System Disk request

The [authored callers](../../tests/startup-open.S) run in both normal
products. A one-byte rename on the second directory sector changes the
same call from a deferred hit to a returned miss. The suite observes
the guest result, preserved fields, patch/restore behavior, read errors,
malformed media and uncertain names. The [paired
observer](../../scripts/Test-DiskOpenBoundary.py) uses both present and
absent controls before cold-starting the owner-selected disk. The Mac
service classifier and native 286 report independently identify the
subsequent Toolbox request. The [receipt](../../docs/development/system-disk-open-20261127.md)
records the build identities, boot conditions and remaining boundaries.
