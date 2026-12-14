<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0210 - Mac startup menu list

December 14, 2026. SPEC-0195 / SRC-0660 / TEST-0272.
The Mac policy and trap table admit the exact InitMenus word. The Pascal
wrapper now also handles zero argument bytes without moving the return PC.
The Mac implementation tracks application InitFonts success separately
from the earlier System call. It checks the drawing environment, validates
the frame and caller against all writes and plans a single application heap
handle before publishing MenuList. No 286 code changed.

The same row painter now implements the full desktop and an empty menu
bar. The latter touches the first 20 rows and just the two upper corners.
The build records the service entry and return for the [trial](../../docs/development/system-disk-init-menus-20261214.md).
