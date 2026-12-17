<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# Clean-room corrections on `claude/init-fonts` (2026-12-17)

Authority: the owner asked on 2026-12-17 for the two clean-room problems found in a review of the
December work on `claude/init-fonts` to be fixed on a separate branch for his review. Nothing here is
merged or published beyond that review branch. Base: `claude/init-fonts` at `d4fc7b8`.

## 1. SRC-0651 printed Finder instruction words

* What happened: SRC-0651 (added in `f9dd465`, 2026-12-14, with the 2026-12-13 launch slice)
  disclosed that two instruction words of the selected disk's Finder code were read in guest memory
  while a launch failure was diagnosed, and it printed their values and guest addresses. Reading
  instruction bytes is outside the policy, and `docs/clean-room/POLICY.md` ("Contamination response")
  asks that a record name the exposure without reproducing the material.
* Exposure scope (sanitized): four bytes of one application's code on the owner-selected System Disk,
  read once by the developer session that wrote the launch slice. The record says no implementation
  decision used them. Affected paths: `provenance/records/SRC-0651-startup-launch.md` (values and
  addresses) and `docs/development/system-disk-launch-20261213.md` (addresses only).
* Change: the values and addresses are removed from both files; the disclosure itself stays, with a
  dated correction note in SRC-0651. No code, test or fixture changes.
* Not changed: the values remain in this branch's public history from `f9dd465` onward. POLICY says
  deleting in a later commit is not enough once material is published; removing it from history needs a
  history rewrite and force-push, which is the owner's decision.

## 2. Decision L9 (SPEC-0169)

L9 counts routine offsets from after the four-byte segment header and supersedes SPEC-0032 LK-3 and
SPEC-0168 L3. Its basis is a black-box result (the Finder starts normally only under L9) plus wording
that does not settle the question. No eligible published statement was found among the project's
admitted sources: the 1985 book's page II-61, reviewed under SRC-0130, led LK-3 to the opposite,
header-counting reading while leaving the question open (AL-2, LQ-2), and the later manuals that
SRC-0650 and SRC-0651 cite cannot prove 1984 behavior. No new web search was made, because the earlier
searches for this question returned excluded ROM-source and emulator results. L9 therefore stays open
for the owner, who can accept the black-box result as its basis, name a published source, or keep L9
pending. SPEC-0169 carries a dated note to that effect. No code changes.

## 3. Research originals committed in `d4fc7b8`

* What happened: `d4fc7b8` (2026-12-16, with a Copilot co-author trailer) added the 24 research
  originals under `docs/research/` that AGENTS.md ("Preservation") says to keep untracked, in the same
  commit as unrelated Windows presentation and input tooling.
* Identity check: all 24 files as committed match their recorded originals byte for byte (17 against
  the `research_originals` hashes in `docs/development/*-evidence.json`, 7 against
  `docs/research/seven-draft-lead-review-2026-10-14.md`).
* Change: the 24 paths are removed from the index (`git rm --cached`) and listed by exact path in
  `.gitignore`. The files stay on disk in any checkout that has them. No tracked file links to them.
  The rest of `d4fc7b8` is unchanged.
* Not changed: the 24 files remain in public history at `d4fc7b8`. Removing them needs the same
  owner-decided history rewrite as item 1. The records `d4fc7b8` touched do not mention AI assistance
  although the commit names a Copilot co-author; that is left for the owner.

## Checks actually run

* Byte comparison of the 24 committed drafts with the recorded original hashes: all match.
* SHA-256 of the 24 files on disk before and after untracking: unchanged.
* `git check-ignore`: exactly the 24 paths in `docs/research` are ignored; nothing else there is.
* Search of every tracked file for the withdrawn values and addresses: none left outside history.
* Search of tracked files for Markdown links to the 24 drafts: none.
* Not run: `scripts/Test-Repository.ps1` and `scripts/Test-Documentation.ps1` (no PowerShell in this
  environment), builds and tests (no code changed).

## AI use

Claude (Anthropic), working in Claude Code in a Linux cloud environment, made these changes at the
owner's request. Inputs: this repository's public files only. No Apple or Microsoft code, ROM or media
bytes, disassembly, manual, or emulator source was read; no web search was made. Human provenance
review of this correction, and the owner's decisions above, remain open.
