<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0265 - LoadSeg checks

2026-12-13; SPEC-0171 / IMPL-0203 / SRC-0653. `tests/startup-launch-core.c` (now 656 checks) loads a
second segment into a fixture launched by the shared core, checking the block address, the master
pointer, the payload, the converted row, the reference record, that neighbouring rows, the A5 world and
low memory are untouched, that a second call for a converted entry is refused, that a preloaded
segment is reused with no allocation, and the refusals (misaligned, outside or too-low entry, zero or
wrong number, converted entry, a sibling row still waiting, a bad heap cursor, ApplLimit above A5,
missing work state, other map, odd or oversized table, no room, a kept span in the way, an absent
segment, a failed read, damaged headers and a header that omits the caller's entry); each refusal leaves
every output, low memory, both zones, the table and the kept frame unchanged. Ten deliberate defects in
the core (scratch copies) are each caught. Two more changed no outcome: the address base used by the
validation pass (only the commit pass stores an address, and it is checked), and a membership test that
the check for rows still waiting already implies, which was removed.

`tests/startup-launch.S` and `scripts/Test-StartupLaunch.py` add two authored applications (cases
`load-segment` and `load-segment-absent`). The first sets fourteen registers to distinct values, calls an
unloaded entry of segment 2 and records, in the callee and after the return, the registers, the stack
pointer, the return address and the status register, then calls a second entry of the same segment,
which must not trap; the suite requires the hand-derived jump table, master pointer and payload and
that the stack, registers and return address are unchanged. The second calls an entry for a segment the
file does not hold and requires the stop with the table unchanged. Both pass on the Mac; on the 286 both stop
at POST `$D2` with the caller's guard intact. Four deliberately wrong expectations are each caught. The
selected disk's request order is unchanged by the new entry. Developer-build result; the pinned
Windows qualification has not been run.
[Exact identities, commands and limits](../../docs/development/system-disk-launch-20261213.md).
