<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# IMPL-0182 - One directory-sector read per file lookup

Both disk-startup products now pass the startup name comparison function
to the MFS volume reader. It remembers the loaded sector only for the
duration of the search. The exact-name API uses the same traversal.
Independent calls to the public iterator still accept reusable scratch
and perform their own reads. A provider failure leaves the output entry
intact. This internal change introduces no guest service.

Original Codex-assisted work from SPEC-0115 and SPEC-0151, under
GPL-3.0-or-later. [Qualification and boot timings](../../docs/development/system-disk-directory-20261128.md).
