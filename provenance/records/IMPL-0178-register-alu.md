<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0178 - 68000 arithmetic, bit, status and shift operations

Codex implemented [SPEC-0148](../../docs/specifications/SPEC-0148-register-alu.md)
in the existing transactional scalar decoder. SRC-0097's published instruction
encodings and flag contracts, original project code and authored test cases
were implementation inputs. Existing guarded execution bounds the supervisor
state; unsupported neighbors retain their refusal path. [Qualification and limits](../../docs/development/m68k-register-alu-20261122.md).

The scalar decoder now implements both original signed and unsigned word
multiply operations, using the existing transactional operand reader and
longword flag helper. The freestanding 286 and 68000 builds issue their
native widening word multiplications. [Word multiply](../../docs/development/word-multiply-20261123.md).
