<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0154 - First System resource map and guest return

For the canonical no-argument Toolbox InitResources call ($A995), resolve
the live SysResName on the mounted startup disk. The initial directory
slot must be available and the System and current-map globals must
describe an unopened Resource Manager. The caller reserves a word for
the result before issuing the trap.

Validate the raw map before publishing it. Check the type directory,
reference-list bounds and ordering, counted-name bounds, and room for
each ordinary resource's length field in the fork. A reference requiring
an immediate preload or an indirect system reference needs further
Resource Manager support. Defer that map before publishing a handle.

For an admitted map, reserve a master pointer and map storage in the
system heap. Fill the in-memory map's copy of the fork header, null
next-map link and file reference. Set mapReadOnly for the open access
path, retain names and ordinary reference records, and initialize their
unloaded resource handles to nil. Publish the same handle in TopMapHndl
and SysMapHndl and the same file reference in SysMap and CurMap. Enable
resource loading and clear ResErr. Return the file reference in the
caller's word and let guest code resume. The supported startup allocator
keeps this map stationary. A single dereference of its master pointer
must always locate its current data.

Missing or damaged media, insufficient storage, already initialized state
and unsupported maps stop this startup profile. Preserve previously live
state and the caller's result on those stops. Test all reads and bounds
before publishing the native file slot, heap state and guest outputs.
[Published interfaces](../../provenance/records/SRC-0636-startup-init-resources.md).
