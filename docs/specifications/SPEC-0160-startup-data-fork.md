<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0160 - Read-only data-fork Open and Close in the startup profile

2026-12-12; SRC-0642 / IMPL-0191 / TEST-0253. This extends the disk-startup
developer profile only. It adds one data-fork access path, opened read-only, and
the Close that releases it. Reads, writes, positioning, the end-of-file change,
resource-fork Close, a second live access path and every other permission remain
unsupported.

`_Open` ($A000) on the mounted volume names a file through `ioNamePtr` (a counted
name), `ioVRefNum` and `ioVersNum`, exactly as the existing startup Open service
validates them; every result the lookup already returns for a missing file, a bad
volume or a bad argument is returned unchanged. For a file that is found, the
profile opens its data fork only when all of these hold: `ioPermssn` is exactly 1
(read permission); `ioMisc` is zero or a pointer to a 524-byte span inside guest
RAM (the access-path buffer, which the profile accepts and ignores); the single
data-fork slot is free; and the fork's allocation chain validates against the
volume. It then writes `ioRefNum` = 32 and returns 0. A data fork of zero length
is valid. Any other found-file request is refused through the existing profile
terminal with guest state unchanged, which is what the earlier profile did for
every data-fork Open.

`_Close` ($A001) reads `ioRefNum`. The live data-fork reference closes and
returns 0 (the slot becomes free and the reference can be issued again). A zero
reference or any other number that is not live returns -51 (rfNumErr). The resource
fork's live reference is still refused, because resource-fork Close is not
implemented. Both traps set D0's low word to the result, write `ioResult`, set the
condition codes from D0 and change no other parameter-block field, register or RAM
beyond the fields named here. RAM patches keep precedence over the native entries,
and a patched call can still reach the saved entry.

Decisions encoded here and open for the owner: F1, the reference value 32 is
opaque; the published description of a file-control-block reference would make it
a table offset, but its exact value was not confirmed and nothing here depends on
it; F2, an access-path buffer is accepted only if it lies in guest RAM and is
otherwise ignored, because no read service exists to use it, and an out-of-range
pointer keeps the earlier refusal (the pinned build suite's "open-found" control
relies on this); F3, only permission 1 is admitted, since writing is out of scope;
F4, one live data fork at a time; F5, Close of an unknown reference is -51 and of
the resource fork's reference is refused.

The Mac directory publishes a native ROM entry at trap slot $01 (`_Close`) next to
the existing `_Open` entry. The installed 286 publishes native token $400020 with
an authored A001/RTS thunk and uses the banked-service dispatcher's existing
file-service callback shape, so both targets share one function for the decision.
The [receipt](../development/system-disk-data-fork-20261212.md) separates authored
callers from the selected-disk observation. No physical or complete System/Finder
compatibility claim follows.
