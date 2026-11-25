<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0242 - Cursor nesting, patching and original-disk entry

Three [authored 68k programs](../../tests/startup-cursor.S) exercise the
level boundaries, register preservation and nested calls through guest
patches and saved handlers. Each runs from a separate floppy on the
normal ROM and installed 286. The paired observer separately compares
normal products against returning screen-size diagnostics on authored
controls before repeating the original-disk trials. The Mac service
observer admits requests only at a dispatcher lookup made by an identified
OS or Toolbox call site. A direct guest call is a negative control.
[Paired qualification and scoped findings](../../docs/development/system-disk-cursor-20261125.md).
