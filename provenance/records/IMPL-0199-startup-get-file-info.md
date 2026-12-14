<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0199 - GetFileInfo by name on both target adapters

2026-12-12; SPEC-0167 / SRC-0649 / TEST-0261. The shared startup open code
(`personality/system1/startup-open.c/.h`) gained `cs_startup_get_file_info`, which reuses the
name check and the lookup of the Open path, refuses a positive directory index, an unknown
volume reference and every name Open defers, defers a file whose resource or data fork slot is
live (the data fork slot now remembers its file number for that comparison), and fills fifty
output bytes only on success. The native 68000 adapter (`platform/mac128k/disk-startup.c`,
`arch/m68k/disk-startup-reset.S`) adds a stub at trap slot `$0C` that follows the Open stub's
stack and register handling, validates the 80-byte parameter block and the name string span,
writes `ioResult`, and copies the fifty bytes only on success. The native 286 callback
(`platform/pc286/disk-startup.c`, `personality/system1/banked-services.c/.h`, token
`0x400044`, a new `cs_s1_banked_get_file_info_step` profile that is a superset of the
CompactMem profile) performs the same steps in the callback that serves Open, with the same
guarded writes and the same result codes. Patches win, the word reads its directory slot like
every other, and earlier profiles keep refusing it. The disk-startup build script and the
disposable resource probe name the new step function and the stub symbol. No third-party code
or protected payload was imported. Claude wrote and verified the change; human provenance
review and physical behavior remain separate.
[Builds, tests and limits](../../docs/development/system-disk-get-file-info-20261212.md).
