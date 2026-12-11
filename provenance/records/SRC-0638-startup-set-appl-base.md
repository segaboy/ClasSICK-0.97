<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
# SRC-0638 - Published SetApplBase ignore rule

2026-12-11. Reuse eligible published editions SRC-0001 and SRC-0068:
Inside Macintosh (1985), Volume II p. II-28 and Volume III p. III-219;
Promotional Edition (March 1985), Memory Manager pp. MM-27/28 and Operating
System Utilities trap tables pp. OU-38/41. SetApplBase receives startPtr in
A0; a start below the system-zone end is ignored and noErr is returned.
Both editions state that the system zone cannot shrink. The 1985 edition's
applicability is later than the original 64K ROM; the Promotional Edition
corroborates this particular rule without establishing physical behavior.

The lead selected this narrow prose contract from the retained independent
heap-lifecycle research summaries and edition comparison. Those draft files
remain untracked and are not imported as implementation. No manual sample,
Apple/Microsoft code, ROM/media bytes, disassembly, emulator dependency code
or game code informed the implementation. The algorithm is an original bound
comparison against ClasSICK's existing fixed geometry. MemErr's original-ROM
inference reuses SRC-0629. Zone growth/reset remains excluded from this slice.

Codex authored and tested the change using original project code and authored
callers. Separately authorized disk execution supplied only the native service
boundary, its documented argument/result and public low-memory observations.
[Canonical receipt](../../docs/development/system-disk-set-appl-base-20261211.md).
