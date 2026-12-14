<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0189 - GetWMgrPort (`A910`) for the Mac startup profile

2026-12-14; SRC-0657 / IMPL-0207 / TEST-0269. `PROCEDURE GetWMgrPort(VAR wPort: GrafPtr)`. Slot `$110`. Frame at the original SP: the return
address (4) and the address of the variable (4). Published (SRC-0657): it returns the Window Manager port, which InitWindows created.
The profile stores the long at `WMgrPort` (`$9DE`, SPEC-0174) through the variable. A port that does not exist yet (the global is zero),
or a variable that is odd, outside RAM, below `$828` or overlapping the frame, stops the profile with no guest byte changed. Every
register and the caller's flags are kept.
