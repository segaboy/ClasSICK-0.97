<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0239 - Scalar CPU and generated disk arithmetic controls

[SPEC-0148](../../docs/specifications/SPEC-0148-register-alu.md) /
[IMPL-0178](IMPL-0178-register-alu.md). Independently authored hosted
operand, flag, access-refusal and encoding-neighbor tests exercise the
native decoder. A separate generated boot program returns on both targets
only after its result check. The [trial receipt](../../docs/development/m68k-register-alu-20261122.md)
distinguishes the scalar diagnostic observations from the transfer-aware
generated result and identifies the tested binaries.

New cases cover both multiply forms, signed extrema, zero, upper-register
halves, status flags, postincrement, PC-relative and immediate data,
invalid addressing and rollback on an odd word read. An independent
paired disk caller checks the resulting longwords before returning.
[Qualification](../../docs/development/word-multiply-20261123.md).
