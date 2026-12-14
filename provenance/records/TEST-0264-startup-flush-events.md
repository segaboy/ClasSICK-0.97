<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0264 - FlushEvents checks

2026-12-13; SPEC-0170 / IMPL-0202 / SRC-0652. The authored application in
`tests/startup-launch.S` loads D0 with `1234FF7F`, executes `A032` and stores D0; the suite requires
`12340000` on the Mac. The selected disk's own first request after `_Launch` is `A032` with D0
`0000FF7F`, and the observation shows the call returning to the Finder, whose next request is the next
gateway entry (`A86E`, not yet served). No event is ever queued in this profile, so the call's removal and
stop-mask behavior is untested; it must be tested when an event source is added. Developer-build result;
the pinned Windows qualification has not been run.
[Exact identities, commands and limits](../../docs/development/system-disk-launch-20261213.md).
