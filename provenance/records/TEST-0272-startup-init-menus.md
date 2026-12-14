<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0272 - Mac startup menu list

2026-12-14. SPEC-0195 / SRC-0660 / IMPL-0210.
The hosted window test damages the bar and modifies the desktop including
a bottom corner. It checks all RAM after repainting. The authored `.app13`
marks the top band with stripes, puts a marker immediately below, poisons
the next allocation and seeds MenuList. Test-StartupLaunch verifies the
master pointer, cleared payload, allocation extent, zone, port, registers,
stack, guard, bar pixels and marker. Successful variants use the application
and system current zones. Refusals cover missing InitWindows, missing
application InitFonts, two bytes too little space and a second call.
The 286 fixtures stop before the application runs.

The selected trial requires both service checkpoints before decoding the
following trap. The [Windows receipt](../../docs/development/system-disk-init-menus-20261214.md)
separates the fixture frames, selected frame, startup observations and
remaining limitations.
