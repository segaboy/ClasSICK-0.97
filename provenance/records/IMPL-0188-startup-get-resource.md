<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0188 - Shared startup GetResource core and two target adapters

2026-12-11; SPEC-0157 / SRC-0639 / TEST-0250. A target-independent core
(`personality/system1/startup-get-resource.c/.h`) locates a resource in the
cached raw map, streams its payload in 128-byte chunks and plans the block on a
candidate heap. A native 68000 adapter (`platform/mac128k/disk-startup.c`,
`arch/m68k/disk-startup-get-resource.S`) and a native 286 callback
(`platform/pc286/disk-startup.c`, `personality/system1/banked-services.c/.h`)
read the Pascal frame and low-memory globals, then publish. Patches win; saved
originals remain callable. No third-party code or protected payload was
imported. Claude wrote and verified the change; human provenance review and
physical behavior remain separate.
[Builds, tests and limits](../../docs/development/system-disk-get-resource-20261211.md).
