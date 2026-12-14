<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0183 - InitDialogs (`A97B`) for the Mac startup profile

2026-12-14; SRC-0656 / IMPL-0206 / TEST-0268. `PROCEDURE InitDialogs(resumeProc: ProcPtr)`. Trap index `$17B`. Frame at the original
SP: the return address (4) and the resume procedure (4). Published (SRC-0656): the global `ResumeProc` (`$A8C`) holds that address,
or NIL; the call's other documented effects (the default alert sound, empty `ParamText` strings and the alert counters, whose
globals are `DABeeper` `$A9C`, `DAStrings` `$AA0`, `ANumber` `$A98`, `ACount` `$A9A`) serve only Dialog Manager routines.

The profile stores the argument in `$A8C`, pops it and returns. It serves no Dialog Manager routine, so those effects are not
modeled and any such routine is refused. A frame outside guest RAM, or a return address that is not a caller, stops the profile with
no guest byte changed.
