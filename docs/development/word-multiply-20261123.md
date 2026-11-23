<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# Word multiplication on the installed 286

The 286 interpreter now executes the original 68000 signed and unsigned
word multiplications. The two low input words produce a 32-bit result.
The equivalent native instructions on the 286 and 68000 also keep the
freestanding builds independent of compiler runtime libraries at every
tested optimization setting. The source for the arithmetic, data-source
modes and flags is Motorola's 1992 reference, chapter 4, MULS and MULU.
[Motorola manual](https://www.nxp.com/docs/en/reference-manual/M68000PRM.pdf)
and [interpreter contract](../specifications/SPEC-0148-register-alu.md).

| Transfer-aware 286 diagnostic, two read-only cold starts per build | Completed guest instructions | Final guest PC | Reported result |
| --- | ---: | --- | --- |
| Previous interpreter, five broad refusal groups | 35 | `$80E6` | Arithmetic or logic |
| Previous interpreter, eleven groups | 35 | `$80E6` | Word multiplication |
| Both word multiply forms implemented | 37 | `$80EA` | Policy refusal |

The same 286 diagnostic executes the guest step and emits a group only if
its interpreter returns the unsupported-instruction status. The final
policy refusal had no family label. This diagnostic uses a guarded transfer
backend that declines every A-line service. The normal installed runtime
has its own dispatcher. The table contains the diagnostic results alone.

An independently authored 16-instruction disk program returned through its
stack slot on both targets after checking both 32-bit products. Ten paired
generated controls and eleven 286 refusal cases passed. The hosted bus tests
also cover signed extrema, zero, high register halves, NZVC/X, immediate and
PC-relative sources, postincrement and atomic refusal on an odd word read.
The wider regression passed 30 hosted suites, four modeled 286 cases and
five modeled Mac cases. [Handoff runner](../../scripts/Test-BootHandoff.py)
and [bus cases](../../tests/m68k-bus.c).

| Evidence | SHA-256 |
| --- | --- |
| Five-group generated / selected reports | `dc923e4cbc0d69ba163406ed58fb028ceb88e351c1fe149f3afa15bfbe847c1e` / `c3f21d107f3951bb34eed20a8723a9e7b9ca8df0b1653d2bc2b7978320aa7c4f` |
| Eleven-group generated / selected before the fix | `b53345c0048241cd94ae83c7d647f7969d03375d131cf1f3ff1ee433d6295834` / `55e4d2c5625ee5e76ad658c41a9a87bbdf50acd6ad23f3b1bbb7531c7c85d02e` |
| Final generated / selected diagnostic reports | `4168f8c5c7b2683320999eb3b9e0b3504e9f2d9895fca7415dc0e6be46085db6` / `1ebb3e0924f4a15c0ccf04079aad022bcf395ff49275033327f0867efb6ee778` |
| 286 diagnostic payload / installed disk | `ef55a677793610d09af86cc2f138018e6d901c06586bcdc95f5c787ba204c872` / `a33b16cbe91f9a7e7c44338e3a619ab5e33ca50b7d2e5385dfe13f90be31c59e` |
| Final diagnostic BootHush | `a00fb8b507d79b0f0b88026c2e9cd613a6a7bd78c3aae10858bb5735e4f6db98` |
| Hosted and modeled startup regression | `218047648b72f2849b6496e3f4a75134d1ce1367b5b863500900f716b11cdc4f` |

## Normal installed runtime at POST D2

The final developer installation stopped with guest PC **`$000144`** and
the interpreter's **unsupported-instruction** status on three cold boots
of the original System Disk. This PC is outside the two loaded startup
sectors. The observation does not determine how control reached it.
[Normal-runtime observer](../../scripts/Test-PC286DiskStop.py).

The observer uses the normal runtime's own storage. Relinking the developer
build's Watcom objects with the additional map option `statics` reproduced
the exact native payload SHA-256
`573afcb182e0f217cea6e450db4a62db4770a9fc25bab599f3efd6aa6872f6ae`.
The map places the static CPU frame at payload offset `$8050`.
Its PC is the four-byte little-endian field at offset `$40`, giving
physical `$18090` at the installed load address. The loader enters with
SS:SP `$1000:$FFFE`. The project's compiled entry saves four words
and BP, then passes BP minus `$32` as its report. The one-byte status
starts that structure at physical `$1FFC2`. Only those five bytes were
requested at the normal POST D2 terminal.

Three generated control disks first confirmed an unsupported instruction
and a policy refusal at `$8206`, then a processor-mode refusal at
`$8208`. The three selected cold starts used the preexisting installed
disk with SHA-256 `86b7f95f1b95090a1f773bdd9a055ea45be58e2cc21bd087cbb1e12f1a38caa8`.
The whole disk and supplied media retained their input hashes. The
supplemental report SHA-256 is
`bf23381013f9d6b5208d646dcfab9673ed19fb0f145e11df0c9143aede7d106a`.
