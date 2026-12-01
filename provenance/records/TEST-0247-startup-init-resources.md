<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0247 - A guest follows the initial System resource-map handle

The [paired startup test](../../scripts/Test-StartupInitResources.py)
boots authored 68k callers, checks the resulting map through its
master pointer and verifies the returned file reference by calling
PBGetEOF. Failure controls check the caller's result and publication
state. The [host test](../../tests/startup-resource-map.c) also checks
late malformed references and name bounds, reserved on-disk handles,
and rollback after system-heap exhaustion. Optional original-disk
trials compare the normal and returning-screen startup paths.
[Qualification and input identities](../../docs/development/system-disk-init-resources-20261201.md).
