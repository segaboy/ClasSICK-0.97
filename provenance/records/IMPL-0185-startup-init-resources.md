<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0185 - Prepare and publish the first guest resource map

Original Codex-assisted implementation of SPEC-0154, GPL-3.0-or-later.
The [shared map preparation](../../personality/system1/startup-resource-init.c)
checks the private candidate before reserving a master pointer and map
and installing the in-memory fields. Mac and 286 adapters commit the
file slot, map data, Resource Manager globals and Pascal result to the
appropriate native or banked guest memory. [Trial scope and results](../../docs/development/system-disk-init-resources-20261201.md).
