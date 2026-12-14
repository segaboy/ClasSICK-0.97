<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0208 - CharWidth and the font record parser

2026-12-14; SPEC-0193 / SRC-0658 / TEST-0270. New: `personality/system1/startup-font.h` and `startup-font.c` (parser, glyph width, resource ID;
no 32-bit multiply, because the 68000 has none), `tests/startup-font.c`. Changed (Mac only; the 286 installer is byte-identical):
`platform/mac128k/disk-startup.c` (`cs_mac_char_width_request`, the trap policy, the trap table entry `$08D`, `cs_mac_font_wanted`),
`arch/m68k/disk-startup-get-resource.S` (one `procedure_arguments` line), `scripts/Build-DiskStartup.py` (source list). The request loads the
FONT through the same `load_resource` GetResource uses.
