<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0271 - TENew startup boundary

2026-12-14. SPEC-0194 / SRC-0659 / IMPL-0209.
The authored `.app12` in `tests/startup-launch.S` records the two
levels of indirection, the empty edit payload, the port and the stack.
`scripts/Test-StartupLaunch.py` compares all 98 bytes against an
independent expectation including synthetic nonzero leading. The two
positive cases distinguish a shared rectangle from two distinct ones.
Negative cases exercise an odd view pointer, truncated and absent fonts,
and space sufficient only for the edit handle. A marker at the first
potential master pointer detects premature publication in the last case.
Refusals preserve both rectangles, the port, result sentinel and ResErr.

The selected Mac runner separately requires the linked entry and return
and samples the next decoded word at the ROM selector. The 286 cases
remain Launch refusals. [Execution record](../../docs/development/system-disk-te-new-20261214.md).
