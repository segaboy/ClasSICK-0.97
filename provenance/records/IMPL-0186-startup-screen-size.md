<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0186 - Shared fixed-screen entry for the two disk-startup products

Original Codex-assisted implementation of SPEC-0155, GPL-3.0-or-later.
The [Mac assembler source](../../arch/m68k/disk-startup-reset.S) defines
a position-independent leaf. The [paired builder](../../scripts/Build-DiskStartup.py)
extracts only its linked bytes for the installed interpreter. Both
platforms publish its address at $0810 before handing control to disk code.
