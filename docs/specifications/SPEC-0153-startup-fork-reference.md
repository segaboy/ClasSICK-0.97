<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0153 - A read-only startup resource-fork reference

On both startup products, accept canonical synchronous PBOpenRF ($A00A)
for a simple version-zero name on the mounted MFS volume. This first
slot supports explicit read permission (1) and the volume buffer
(ioMisc zero). Match ASCII without case, validate the resource fork's
entire allocation chain and bind the directory entry to the slot. Only
then return a positive ioRefNum at offset 24. A missing version-zero
entry returns -43. Bad metadata returns -60. A second access path or
a caller-owned buffer requires further implementation and stops before
any output or live binding changes.

PBGetEOF ($A011) resolves the reference at offset 24 and writes the
32-bit logical length of that open resource fork at offset 28. An
invalid reference returns -51 and preserves the caller's output long.
Both services set ioResult at offset 16 and D0.w and follow the
startup file service's condition codes and trap patch rules. Guest
addresses, active returns and the parameter block must pass the normal
port's memory checks before it commits an operation.

A startup map read can bind the same slot on successful completion.
Failure while reading the map preserves the slot and the prior map.
The next Resource Manager work includes the public system-heap map
handle and low-memory globals. The startup slot currently has no
guest FCB table representation, read-by-reference or close operation.
[Published File Manager interface](../../provenance/records/SRC-0635-startup-fork-reference.md).
