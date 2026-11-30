<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0184 - Bind and query a startup resource fork on both machines

Original Codex-assisted implementation of SPEC-0153, GPL-3.0-or-later.
[Shared file access](../../personality/system1/startup-open.c) filters
by name and version, validates the chain, and retains its directory entry.
The Mac adapter uses private scratch to bound stack use during IWM reads.
The 286 authorizes guest writes before publishing the binding. The map
diagnostic binds a reference only after the complete map is available.
[Both products and trial results](../../docs/development/system-disk-fork-reference-20261130.md).
