<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0212 - Mac application resource detachment

December 14, 2026. SPEC-0197 / SRC-0662 / TEST-0274.
In platform/mac128k/disk-startup.c the existing DetachResource bridge
can search the two active resource maps by handle. The new find_owner
helper checks the live master pointer, map extent and frame protection.
A missing application reference allows a System search. A broken map
stops the request. The code checks a matched handle before dereference.
The clear targets the owning reference and never frees the data.
The 286 and shared allocator are unchanged. [Receipt](../../docs/development/system-disk-application-detach-20261214.md).
