<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0263 - Launch checks

2026-12-13; SPEC-0169 / IMPL-0201 / SRC-0651. Hosted: `tests/startup-launch-core.c` (553 checks,
`-Wall -Wextra -Werror -Wconversion -Wsign-conversion`, AddressSanitizer and UndefinedBehaviorSanitizer)
runs the core on a small authored volume with hand-worked addresses: the A5 world and stack, segment 1's
block and its converted rows, the resident map and handles, every damage and capacity refusal, read
failures at each stage, caller spans the call must not write, and the preload pass (zone selection,
handles, payloads, limits, read failures). `tests/startup-segment.c` has 69 checks. Eight deliberate
defects in the preload code were each caught; a ninth survived and led to a stronger check of the whole
free zones (a mutant of the old check is now caught).

Authored on both targets (BootHush, Linux developer build): `scripts/Test-StartupLaunch.py` with
`tests/startup-launch.S` runs three authored boot callers on an authored MFS volume. On the Mac the
authored application runs and records its registers (all zero), `SR` `$2700`, A5, SP, `ApplLimit`, the
low-memory words, the resident map and handles, the preload `ICON` bytes and handle, the loaded jump
table rows, a call through row 1, and `FlushEvents`; every value is compared with the hand-derived
expectation. A missing file and a nonzero parameter word each stop at the refusal with no write. On the
286 all three stop at the refusal (POST `$D2`) with the caller's guard byte intact. Five deliberately
wrong expectations (row addresses off by two and by the old header rule, `ApplLimit`, the preload
handle, SP) were each caught.

Selected disk (Mac, black box): the ordered request sequence through `GetFileInfo`, `_Launch`,
`_FlushEvents`, the next gateway entry and the first refusal reproduced twice. This is a developer-build
result with no System or Finder boot; the pinned Windows qualification has not been run.
[Exact identities, commands and limits](../../docs/development/system-disk-launch-20261213.md).
