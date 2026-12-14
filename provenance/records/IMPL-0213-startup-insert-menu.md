<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0213 - Insertion in a monochrome pull-down list

December 14, 2026. SPEC-0198 / SRC-0663 / TEST-0275.
The Mac bridge checks the caller, current list, old entries and incoming
menu. It shares the system font reader with GetMenu. First growth moves
only the payload and retains the MenuList master. Moving entries from
right to left makes room for an insertion without destroying a later
entry. Subsequent insertions need no new storage within the 16-entry
capacity. No 286 change. The manifest exports the ROM entry and return
and checks that the observation counter is inside BSS.
[Receipt](../../docs/development/system-disk-insert-menu-20261214.md).
