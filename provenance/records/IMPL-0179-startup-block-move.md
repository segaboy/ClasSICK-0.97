<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0179 - Native disk-startup BlockMove

2026-11-23. SPEC-0149 / TEST-0240. Original Codex-assisted implementation.
Both native products install the selected Memory Manager service in their
existing patchable register-trap directories. SPEC-0023 supplies the
error and register conventions. SRC-0102, the published 1985 *Inside
Macintosh* II-44, supplies the byte-copy and overlap contract.

The Macintosh registers the ROM entry in `platform/mac128k/disk-startup.c`.
Its `arch/m68k/disk-startup-reset.S` implementation validates both entire
spans, recognizes physical aliases before selecting direction, uses aligned
longword transfers or byte transfers, and preserves the caller's return
frame. It accepts real bytes from the linked ROM as a source. The installed
286 routes the exact trap to its own native RAM-copy service, with bank
preflight, patch precedence and protected return slots. No historical
implementation code or private media was used. GPL-3.0-or-later.
