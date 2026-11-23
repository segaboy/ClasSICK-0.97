<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# Baseline Macintosh mount outcome on the supplied System Disk

The first completed PBMountVol request returned **`paramErr` (−50)** in
three cold boots of the admitted read-only System Disk. This observation
applies to the Macintosh product sources at
`09b4807373e103f5ece5bdcafd6d248159f3f325`, before the startup-drive
initialization change. The matching input hashes also appeared in the
[November 22 generated mount qualification](mount-vol-20261122.md).

`scripts/Test-MacMountOutcome.py` links a diagnostic wrapper around the
project's `cs_mac_mount_request`. Its return through D0 selects one of
ten named ROM terminals. To accept a name, the observer first requires
the normal mount entry, its unique JSR site, the wrapper, the real C
helper and the return gateway in order. A second cold replay identifies
the terminal. Each selected repetition records only the resulting label.
The source disk hash matched before and after all three repetitions.

Two independent diagnostic builds produced identical ROMs. Thirteen
authored controls covered every allowlisted outcome, including actual
successful, unreadable, malformed, repeated, exhausted, wrong-drive and
bad-PB calls. The remaining controls distinguished an unknown full-width
result, a direct jump to the mapper or terminal, and a disk with no call.
The controls passed before the selected trial. The GNU linker emitted the
existing assembly stack-note warning.

| Evidence | SHA-256 |
| --- | --- |
| Diagnostic ROM | `b31f141b4362c81d924754c91b66cbc1e7865e0dcdad56e8449ba1b703566e00` |
| BootHush executable | `20c4e0e49372554e43c1409704ff51b54aca7f285cb93685dc5bb6c808905569` |
| `mount-outcome-generated-20261123-a/report.json` | `49f146bccf02b2b36e2f54efe5734b0a2639c01a2165b6ca1e45632338816a79` |
| `mount-outcome-selected-20261123-a/report.json` | `7a771561b919aa8fa1061fcc68c1455f2cfe4046de9cf887e34591cf2398db7a` |
