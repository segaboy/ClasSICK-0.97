<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0159 - The startup SysError greeting in the startup profile

2026-12-12; SRC-0641 / IMPL-0190 / TEST-0252. This extends the disk-startup
developer profile only. It accepts one request, the startup greeting, and
nothing else. The System Error Handler's alert drawing, its sad-Mac and tone
output, resume procedures, disk-switch alerts, the alert-table resource and
every other system error code remain unsupported.

For the exact word A9C9 (`PROCEDURE SysError(errorCode)`), the error code is
the low word of D0 at the call. The profile accepts exactly one code, 40, the
startup greeting that the published error list names `dsGreeting`. It does
nothing in response: it does not read the 'DSAT' alert table, draws nothing,
makes no sound, allocates nothing and reads nothing from the medium. It returns
to the caller with D0-D1, A0-A1, SR and the stack exactly as they were at the
call. The high word of D0 is ignored. SysError has no result and no error
channel.

Every other code (including 0 in the low word), a call whose frame the profile
cannot read, and a call from outside startup code stop through the existing
target terminal with guest state unchanged. A refusal is a profile boundary, not
a historical behavior. RAM patches keep precedence over the native entry, and a
patched call can still reach the saved native entry.

Decisions encoded here and open for the owner: S1, the greeting is accepted and
recorded but not drawn, so the selected disk's startup continues without any
visible "Welcome to Macintosh" output (a labelled scope boundary, to be revisited
when QuickDraw drawing exists); S2, the code is taken from the low word of D0,
because the published register convention for this trap was not confirmed beyond
the later startup observation; S3, every other code is terminal because the alert
cannot be drawn; S4, all registers are preserved.

The Mac directory publishes a native ROM entry at slot $1c9. The installed 286
publishes native token $400032 with an authored A9C9/RTS thunk, using the
banked-service dispatcher's existing no-argument callback shape extended with the
code in D0 (the callback reads only D0 and the return slot). The
[receipt](../development/system-disk-sys-error-20261212.md) separates authored
callers and the selected-disk observation. No physical or complete System/Finder
compatibility claim follows.
