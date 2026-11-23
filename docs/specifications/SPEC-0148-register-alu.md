<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0148 - Register arithmetic, logic and bit operations

Implement original MC68000 ADD, SUB, CMP, AND, OR and EOR in their
register/effective-address forms. Reuse the scalar flag, address and atomic
store contracts of SPEC-0142. ADD/SUB/CMP accept word and long address-register
sources. ADDA, SUBA and CMPA sign-extend word sources before 32-bit operation.
Only CMPA affects flags; like CMP it preserves X. Memory destinations use one
effective-address calculation for the read and write. Exclude encodings for
the separate extend, decimal, exchange and divide families.

For BTST, BCHG, BCLR and BSET, the bit index comes from an extension word
or data register. Use modulo 32 for a data-register target and modulo eight
for a byte in memory. Set Z if the old bit was clear, preserving XNVC.
Read-only and PC-relative operands can be used for BTST; an immediate
destination is legal only for BTST with a register-supplied index. Require
alterable destinations for the other three operations. Preserve prior
frame and destination when an address, store or guard refuses the operation.

Also implement the original SWAP and EXT.W/.L data-register transformations.
NZ describe their result; X is preserved and VC cleared. Support MOVE from
SR, MOVE to CCR, and same-mode supervisor MOVE to SR in the existing
untraced supervisor execution profile. Read a word destination in memory
before writing SR there. Transfer the five implemented CCR bits and original
processor SR mask. Reject transitions to user mode or tracing; the existing
guard also forbids a lowered interrupt mask. Apply the same restrictions to
ANDI, ORI and EORI to SR. These status writes do not implement stack-bank
switching or exception delivery.

Implement NEG, NOT and Scc on alterable data destinations. Scc writes FF
for true or zero for false without changing flags and reads a memory
destination before its write on the MC68000. Shift/rotate register forms
use their specified width and register counts modulo 64 or immediate counts
1–8. Memory forms use one shift of a word. ASL accumulates sign changes into
V. For count zero preserve X and clear C, except ROX copies X into C. Ordinary
rotate preserves X for all counts. Reject later bit-field encodings.

The original MULU.W and MULS.W accept a 16-bit data operand and the low
word of the destination data register. Interpret both inputs as unsigned
for MULU or both as signed for MULS. Replace the entire destination register
with the 32-bit product. N and Z reflect that product, C and V clear and
X survives. Data-register direct, memory, PC-relative and immediate word
sources use the existing operand reader. Address-register direct is excluded.
Refused operand reads preserve the frame and any pending address increment.
The later processors' long multiply forms are outside this contract.

The source is Motorola's published *M68000 Family Programmer’s Reference
Manual* (SRC-0097, 1992), chapter 4, entries for the named instructions
including the operand encoding and addressing mode tables. Read only the ISA
contracts. [Publisher's manual](https://www.nxp.com/docs/en/reference-manual/M68000PRM.pdf)
