<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0202 - FlushEvents entry

2026-12-13; SPEC-0170 / SRC-0652 / TEST-0264. `cs_mac_flush_events` in
`arch/m68k/disk-startup-reset.S` clears D0's low word and returns; `platform/mac128k/disk-startup.c`
registers it for slot `$32` and admits only the word `A032` for it. No other file changed, the 286 is
untouched, and no third-party code or protected payload was imported. Claude wrote and verified the
change; human provenance review and physical behavior remain separate.
[Builds, tests and limits](../../docs/development/system-disk-launch-20261213.md).
