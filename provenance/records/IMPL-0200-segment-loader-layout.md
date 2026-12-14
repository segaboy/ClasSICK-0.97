<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0200 - Segment Loader layout core

2026-12-12; SPEC-0168 / SRC-0650 / TEST-0262. `personality/system1/startup-segment.c/.h` hold
five functions over plain bytes: parse segment 0 (`cs_seg0_parse`), place the A5 world
(`cs_seg0_world`), parse a segment header against the jump table length
(`cs_seg_header_parse`), and convert one jump table entry to and from its loaded state
(`cs_seg_entry_load`, `cs_seg_entry_unload`). They read and write only the buffers they are
given, refuse every malformed input before writing any output, and use no heap, no global state
and no guest memory. The Mac ROM links them for `_Launch` (IMPL-0201); the 286 runtime does not, and no target serves
`A9F0`. As of 2026-12-13 a routine offset counts from after the four-byte header (SPEC-0169 L9). No third-party code or protected payload was
imported. Claude wrote and verified the change; human provenance review and physical behavior
remain separate.
[Builds, tests and limits](../../docs/development/segment-loader-core-20261212.md).
