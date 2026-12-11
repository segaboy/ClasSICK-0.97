<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
# IMPL-0187 - Fixed-startup SetApplBase ignore branch

2026-12-11; SPEC-0156 / SRC-0638 / TEST-0249. Original native 68000 leaf,
exact-word directory admission and native 286 heap callback implement only the
documented ignored-start branch. Patches win; saved originals remain callable.
The 286 callback preflights effects and preserves both allocation cursors.
Existing standalone banked profiles retain their scope. No third-party code
or protected payload was imported. Codex wrote and verified the change;
human provenance review and physical behavior remain separate.
[Builds, tests and limits](../../docs/development/system-disk-set-appl-base-20261211.md).
