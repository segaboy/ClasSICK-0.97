<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0189 - InitFonts on the shared GetResource core and both target adapters

2026-12-12; SPEC-0158 / SRC-0640 / TEST-0251. InitFonts reuses the target-independent
core of IMPL-0188 unchanged and adds only the constants for the system font
(`personality/system1/startup-init-fonts.h`). The native 68000 adapter
(`platform/mac128k/disk-startup.c`, `arch/m68k/disk-startup-get-resource.S`) and the
native 286 callback (`platform/pc286/disk-startup.c`,
`personality/system1/banked-services.c/.h`) were refactored so GetResource and
InitFonts share one load-and-publish path; InitFonts has no result, no ResErr write
and a terminal stop on absence. Patches win; saved originals remain callable. No
third-party code or protected payload was imported. Claude wrote and verified the
change; human provenance review and physical behavior remain separate.
[Builds, tests and limits](../../docs/development/system-disk-init-fonts-20261212.md).
