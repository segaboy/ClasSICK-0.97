<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0197 - DetachResource with the application map open

2026-12-14. SRC-0662 / IMPL-0212 / TEST-0274. Extend the Mac side of
SPEC-0165 after Launch. Keep the four-byte Handle argument and no-result
Pascal convention. The System-only path remains available. With the
validated SPEC-0177 chain open, find the owner by the exact live handle
in the application map first and then in the System map. A missing handle,
including a second detach, sets resNotFound. Never treat a malformed
application map as absence. ReleaseResource and the 286 retain their
current boundaries.

On a match clear only the four-byte live map reference and clear ResErr.
Preserve the master pointer, block, other map references, stack return
and both allocation cursors. Validate a matched handle before reading
its master pointer. Reject corrupt maps or overlaps with the active
frame or return address without publishing a result. The allocator
continues to leak detached blocks as in SPEC-0165. The next GetResource
reloads under a new handle. Verify both map owners using an authored
menu, check the old block and new raw record, then independently require
the selected return, successful ResErr and following decoded trap.
