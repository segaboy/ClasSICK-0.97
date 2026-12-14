<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0270 - CharWidth and the font record parser

Windows follow-up, 2026-12-14. The authored `.app11` now exercises ordinary,
missing and out-of-range characters, application-first lookup and default
size. Four refusal cases cover family 1, style, extra spacing and absent
size. They check the seeded result slot, ResErr and port. The
[qualification receipt](../../docs/development/system-disk-charwidth-20261214.md)
records the final Windows regression and the separate selected-disk trials.
This closes the coverage gaps recorded below.

2026-12-14; SPEC-0193. Executed (Linux developer build, not the pinned Windows qualification): hosted `tests/startup-font.c`, 51 checks
(authored records only: widths, the missing glyph, an out-of-range character, the absent end marker, a missing glyph that is itself
missing, nine refusals, the resource ID scheme), with address and undefined-behavior sanitizers; the launch suite (35 cases on both targets)
on the new ROM; the selected disk on the Mac: the Finder's `_CharWidth` is served and its next request is `$A9D2`. **Not written yet:** an
authored launch-suite application (`.app11` in `tests/startup-launch.S`, an authored FONT in the fixture's System fork) that checks the
served widths, the application-map-first order and each refusal on the Mac, so the service has no authored guest test; the full frozen and
authored regression was last run on the ROM before this slice (it passed, see the text-frontier receipt).
