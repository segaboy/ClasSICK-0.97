<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0645 - What is and is not published about A04F

2026-12-12. **No eligible source documents A04F's behavior.** Several published trap-name
lists give the word A04F the name `_RDrvrInstall`: a Macintosh Programmer's Workshop
trap list, copies of Apple's Universal Interfaces trap-name header, and a MacTech article
on MultiFinder 6.0 whose table of patched traps includes it (neighbours in the same lists
are `_AddDrive` at A04E and `_CompactMem` at A04C). They were read through the host's
web search and fetch tools as summaries and snippets, not against held copies. Search
results also surfaced emulator source listings that name the same word; they were not
opened or relied on, and the clean-room policy treats third-party implementations of
uncertain origin as ineligible. None of the lists gives an argument, a result register or
an effect.

Apple's Device Manager documentation and Technical Note DV 02 describe only `_DrvrInstall`
(A03D: A0 holds the driver pointer, D0 returns the reference number or badUnitErr),
`_DrvrRemove` (A03E) and `_AddDrive` (A04E). They say nothing about A04F, and this
project does not infer a relationship between the traps from their names.

The trap word comes from the selected System Disk's own startup sequence, observed in
private scratch builds outside the repository: the request that follows InitApplZone is
A04F, and the one after it is a different word. No manual sample, Apple/Microsoft code,
ROM or media instruction bytes, disassembly, emulator dependency code or game code
informed the implementation, and the repository carries no file data from the medium.
The routine name `rdrvr_install` in the source labels the word and is not evidence of
behavior; if a human reviewer rejects the name's provenance it is to be replaced by a
neutral label (the word itself is a plain observed fact). SPEC-0163 therefore encodes a
scope boundary and four owner decisions rather than a contract. A human provenance
reviewer must confirm the sources above.

Claude (Sonnet 5.5) wrote and tested the change from original project code and
authored callers, working in a Linux developer environment.
[Canonical receipt](../../docs/development/system-disk-rdrvr-install-20261212.md).
