<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0633 - File Manager names and PBOpen

Apple, *Inside Macintosh*, published 1985 edition, volume II, p. II-81
("Files") describes counted file names of 1–255 printing characters.
The File Manager ignores case and distinguishes diacritics. A colon
separates names in a path. Pages II-108–109 ("PBOpen") describe the
input fields for name, volume, version and permission, the output fields
for the error and reference number, and the file-not-found result. A
successful data-fork open establishes an access path to the file.
[Published File Manager chapter](https://puyoman.net/documentation/Inside_Macintosh.pdf).

SPEC-0151 adopts the subset needed for a synchronous, version-zero
lookup on the single mounted startup disk. Conservative refusal of
uncertain character comparisons and the native stop on a catalog hit
are project choices. The prior disk observation identified the actual
startup-screen request and compared its name to the directory.
[November 25 measurements](../../docs/development/system-disk-cursor-20261125.md).
