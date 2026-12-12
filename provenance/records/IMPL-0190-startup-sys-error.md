<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0190 - SysError greeting on both target adapters

2026-12-12; SPEC-0159 / SRC-0641 / TEST-0252. The service is a pure acceptance
check with no state of its own (`personality/system1/startup-sys-error.h` holds the
two constants). The native 68000 adapter (`platform/mac128k/disk-startup.c`,
`arch/m68k/disk-startup-get-resource.S`) adds a stub that passes D0 and the saved
stack pointer to a C request which validates the code, the frame and the caller,
then returns with every register restored. The native 286 callback
(`platform/pc286/disk-startup.c`, `personality/system1/banked-services.c/.h`,
token `0x400032`) mirrors it. Patches win; saved originals remain callable.
Unaccepted requests stop through the existing terminal. No third-party code or
protected payload was imported. Claude wrote and verified the change; human
provenance review and physical behavior remain separate.
[Builds, tests and limits](../../docs/development/system-disk-sys-error-20261212.md).
