<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0651 - Launch published interface

2026-12-13. Apple's published *Inside Macintosh: Processes*, chapter "Segment Manager", and
*Runtime Architectures* ("'CODE' 0") describe segment 0, the jump table and the segment header
(SRC-0650). *Inside Macintosh: Memory*, "Introduction to Memory Management", describes the A5
world, the default 8 KB stack allowance on machines without Color QuickDraw (decision L5) and that
the heap grows up from the partition's low end. Apple's published Resource Manager reference
describes a resource's attributes, among them the preload attribute, which loads the resource
immediately after its file is opened (decision L10), and the file reference and current-resource-file
model. Technical Note PS01, seen only as a search excerpt (the page was not
fetched), shows `_Launch` taking a pointer to a launch parameter block in A0 with a name pointer and a
parameter word, which matches what the selected disk's caller presents.

Segment Manager wording that bears on decision L9: a routine's offset is "from the beginning of its
segment". This is ambiguous about the four-byte header, and no passage resolves it.

**Disclosure.** While diagnosing the first launch failure on the selected disk under BootHush I read
two instruction words (four bytes) of the Finder's code in guest memory, at the address where it
stopped, and two trap words (`A032`, `A86E`). Reading trap words and documented argument fields is
within the project's policy; reading instruction bytes is not, and I stopped after those four bytes.
No implementation decision is based on them. Decision
L9 rests on the black-box behavior (the application runs a normal startup sequence when routine
offsets skip the header and executes an illegal instruction at its entry when they do not) and on the
ambiguous published wording above. A human reviewer should judge whether that observation is an
acceptable basis, or whether L9 should wait for a published statement.

Search results also listed a mirror of Apple's ROM source code, a third-party emulator's loader and
a third-party Rust crate that implements it. None was opened, and nothing from their excerpts was
used. The instruction words come from the Motorola 68000 programmer's reference and Apple's published
trap list. No manual sample, Apple or Microsoft code, ROM or media instruction bytes beyond the four
above, disassembly, emulator dependency code or game code informed the implementation, and the
repository carries no file data from the medium. Decisions L5 to L10 are in SPEC-0169 and need human
provenance review.

Claude (Sonnet 5.5) wrote and tested the change from original project code and authored byte
fixtures, working in a Linux developer environment.
[Canonical receipt](../../docs/development/system-disk-launch-20261213.md).

**Correction, 2026-12-17.** The disclosure above first printed the two instruction words' values and
their guest addresses. Under the contamination response in `docs/clean-room/POLICY.md` a record names
the exposure without reproducing the material, so the values are withdrawn here. They remain in the
public history of this record from `f9dd465` onward; whether to remove them from history is the owner's
decision. Decision L9 is still open for the owner. Claude (Anthropic, in Claude Code) made this
correction at the owner's request.
[Correction receipt](../../docs/development/clean-room-corrections-20261217.md).
