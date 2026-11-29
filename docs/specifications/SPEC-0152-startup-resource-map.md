<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0152 - Read the startup resource map from a mounted MFS volume

At the disk's InitResources request, take the counted name from SysResName.
Look up the version-zero entry on the mounted startup volume under the
existing ASCII filename rules. Follow its resource fork and decode the
four big-endian 32-bit values in the header. Use the fork's logical length
to bound the data and map regions. Reject overlap between nonempty regions
or with the header, and require space for the minimum 30-byte map.

Read the complete map into caller-provided storage. Commit its bytes and
descriptor only after all requested reads succeed. Invalid metadata,
unavailable names, insufficient capacity, and media errors leave both
outputs intact. The caller supplies separate private staging space.
Offsets and fork lengths must retain their full 32-bit values on the 286.

For this boot experiment, intercept only the native dispatcher's refusal
of the exact InitResources call. Stop once the map or an error is available.
A normal guest return requires an open resource-file access path, a map
handle in guest memory and the documented globals and return value.
[Published interface](../../provenance/records/SRC-0634-startup-resource-map.md).
