<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0209 - Empty monostyled edit records

2026-12-14. SPEC-0194 / SRC-0659 / TEST-0271.
The Mac trap policy admits exactly $A9D2 at Toolbox slot $1D2.
The existing Pascal wrapper in `arch/m68k/disk-startup-get-resource.S`
removes the two pointers. `platform/mac128k/disk-startup.c` validates
the caller and inputs before reading the font. CharWidth and TENew now
share the same lookup and parser. This also restores the saved ResErr
on a CharWidth parse or glyph refusal after a successful lookup.

The pair of handles is planned on a copy of the current heap state
after resource loading. The edit data and two master pointers are
written only after capacity and overlap checks. No 286 runtime or shared
heap contract changed. Build-DiskStartup publishes the new Mac entry and
return addresses. [Results and limits](../../docs/development/system-disk-te-new-20261214.md).
