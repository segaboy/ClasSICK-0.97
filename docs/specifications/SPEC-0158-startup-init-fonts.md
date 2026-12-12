<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0158 - Disk-backed InitFonts in the startup profile

2026-12-12; SRC-0640 / IMPL-0189 / TEST-0251. This extends the disk-startup
developer profile only. InitResources (SPEC-0154) must already have published the
single startup map, and GetResource (SPEC-0157) supplies the lookup, placement and
publication that this service reuses. Font interpretation, text drawing, the
Font Manager's other calls and any resource other than the system font remain
unsupported.

For the exact word A8FE (`PROCEDURE InitFonts`, no arguments and no result), load
the system font, resource type 'FONT' with ID 12, from the map InitResources
published. The ID follows the published rule that a font resource's ID is the font
family number times 128 plus the size; the system font is family 0 at size 12.
Every type, ID, attribute and payload byte is read from the mounted medium. The
first call reads the payload, reserves one block (master pointer plus payload,
two-byte minimum, even), publishes the handle in the reference record's handle
field and returns. The sysHeap attribute selects the system zone, otherwise the
current zone, exactly as for GetResource. A repeat call, or a call after
GetResource already loaded 'FONT' 12, changes nothing and reads nothing.

InitFonts has no result and no error channel. Every register (D0-D1, A0-A1, SR)
and the stack are as they were at the call, and ResErr is neither read nor
written. When 'FONT' 12 is absent, or the heap cannot hold the block, nothing is
published and the profile stops through the existing target terminal. This is a
profile boundary, not a historical behavior. Every other stop condition of
SPEC-0157 (a map or reference InitResources could not have admitted, a payload
read failure, a preload or indirect attribute, a corrupt resident handle, a call
before InitResources, a frame overlapping the map or block) applies unchanged.

Decisions encoded here and open for the owner: D1, the font ID formula and the
system font as family 0 at size 12; D2, the low-memory system-font variables are
not read or written because no published address was confirmed; D3, ResErr is
untouched; D4, an absent font or a full heap is terminal; D5, all registers are
preserved.

The Mac directory publishes a native ROM entry at slot $0fe. The installed 286
publishes native token $40002e with an authored A8FE/RTS thunk, extending the
banked-service dispatcher with a no-argument callback. Both respect RAM patch
precedence and allow calling the saved entry. The
[receipt](../development/system-disk-init-fonts-20261212.md) separates authored
callers and the selected-disk observation. No physical or complete System/Finder
compatibility claim follows, and no font data is stored in the repository.
