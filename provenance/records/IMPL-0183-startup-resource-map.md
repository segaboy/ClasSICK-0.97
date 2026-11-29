<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0183 - Load the System resource map during the startup diagnostic

Original Codex-assisted implementation of SPEC-0152, GPL-3.0-or-later.
The [shared reader](../../personality/system1/startup-resource-map.c)
selects a version-zero directory entry, validates the resource fork's
outer regions, and stages the full map before updating the destination.
The Mac diagnostic uses the mounted IWM volume. The installed 286 uses
its mounted floppy through the native 16-bit reader when its 68k
interpreter encounters the same request. Both adapters stop before
writing Resource Manager globals or returning control to the disk.
[Qualification](../../docs/development/system-disk-resource-map-20261129.md).
