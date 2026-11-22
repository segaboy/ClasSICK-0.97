<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# 68000 register operations on the installed 286

The original [generated startup workload](../../scripts/Test-BootHandoff.py)
returned through its stack slot in **24 instructions on both targets**.
It checked arithmetic, a bit change, status-register save and restore,
shifts, logical operations, a MOVEM stack save and restore, and conditional
flow. The native 286 diagnostic now uses the same atomic multi-register
transfer backend as the installed product. All nine generated startup, memory
and failure controls passed on BootHush. The generated Mac control predates
the volume-mount build and uses its own diagnostic ROM.

[SPEC-0148](../specifications/SPEC-0148-register-alu.md) lists the adopted
Motorola instruction forms and limits. The hosted bus suite passed all six
cases covering register values, operands, branches, failure atomicity,
services and the original composed probe. The tests include flag boundaries,
counts of zero and eight, register bit-index wrap, stale register halves,
blocked writes and instruction neighbors outside the profile.

The broader startup regression passed 30 hosted suites, four modeled 286
cases and five modeled Mac cases, including its intentional fault controls.

Before changing the diagnostic adapter, the unchanged private read-only
probe recorded two completed steps at `$808E` with the ALU/bit group, six
at `$8098` with status-register moves and register conversions, and 35 at
`$80E6` with the full group. Each result repeated twice. The last refusal
was the interpreter's unsupported-instruction status. The trials reveal no
instruction identity. The final transfer-aware diagnostic above was exercised
on generated disks only.

| Identity | SHA-256 |
| --- | --- |
| Shared CPU implementation | `ac47a7607e0681b843b61d168d6d0c92bcf2e133ae2b63529aa2a81079e96933` |
| BootHush | `a00fb8b507d79b0f0b88026c2e9cd613a6a7bd78c3aae10858bb5735e4f6db98` |
| Transfer-aware diagnostic payload, 20,828 bytes | `f72047a042e55d7edba37cda9f9b33201da0b76e66ac72684da516dc92acaa6e` |
| Whole installed diagnostic disk | `9ecdffc8fdc55f007e72947c76c0c66a54f38ccd8b6a81a4e30aba4acbafe27c` |
| `register-alu-handoff-20261122-d/report.json`, nine generated controls | `395c70f6a24d9ea4ca5c8327b0756121a48c7c06183e8b3a26bb4e040d5e5280` |
| `register-alu-regression-20261122-b/report.json`, startup regression | `7e42dd0762324eb0e20a82dad3404a264db1c3712624f0db683d4aa29784fc2d` |
| `register-alu-handoff-20261122-c/report.json`, scalar diagnostic controls | `ee44feabc38a1c517258c8bedf342954ecbf6767cec4600465c7d466506546cf` |
| `register-alu-selected-20261122-c/report.json`, scalar diagnostic observation | `004897c3bde0bd6457401c0361238322665edd81e38473e846cfd36541d91635` |
