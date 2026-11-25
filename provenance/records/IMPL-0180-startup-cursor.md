<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0180 - Patchable native startup cursor levels

2026-11-25. Original Codex-assisted implementation of SPEC-0150 under
GPL-3.0-or-later. The Mac startup code seeds the signed counter and two
hooks. Its Line-A entry builds an ordinary subroutine return for these no-
argument Toolbox calls. The 286 initializes the same guest globals, executes
the counter operation in native code and exposes four short read-only 68k
entry points for callers that saved a directory or hook address. Existing
guest RAM handlers remain callable on both targets.

Product inputs were the published interfaces in SRC-0631/0632, the existing
project dispatcher and the independent contract. The alternate screen
callback and observation programs are test-only. TEST-0242 qualifies the
startup counter and patch behavior. Visible cursor rendering remains open.
[Build and trials](../../docs/development/system-disk-cursor-20261125.md).
