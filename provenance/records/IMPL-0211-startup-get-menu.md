<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0211 - Standard resource-backed menu

2026-12-14. SPEC-0196 / SRC-0661 / TEST-0273.
The new Mac-only startup-menu module validates counted fields, requires
a terminator and calculates bounded dimensions from the existing font
parser. The ROM obtains the MENU through the application-first Resource
Manager, saves its extent before the System font lookup reuses the shared
plan and patches only dimensions and procedure in the validated record.

The assembly wrapper returns the resident handle to the caller. The ROM
also contains an original procedure for size message 2. The build verifies
its read-only master pointer and, separately, a RAM observation cell.
No external definition resource or code is used. This is a startup subset,
with no drawing or support for additional definition messages.
[Windows receipt](../../docs/development/system-disk-get-menu-20261214.md).
