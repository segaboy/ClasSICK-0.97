<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0163 - A04F in the startup profile (scope boundary)

2026-12-12; SRC-0645 / IMPL-0195 / TEST-0257. This extends the disk-startup developer
profile only, on top of InitApplZone (SPEC-0162). **It is a scope boundary, not a
service.** Trap word A04F is named `_RDrvrInstall` in several published trap-name
lists, but no source this project may use documents its arguments, its result or its
effects (SRC-0645). The profile therefore only accepts the word and does nothing else,
so that the selected System Disk's next request can be read. It does not install a
driver, and it must not be described as implementing driver installation.

| Word | Operation |
| --- | --- |
| A04F | accepted with no effect (OS trap slot $4F; bit 8 clear, so the trap dispatcher restores A0) |

The call changes no register: D0, A0, D1, A1 and the stack are as the caller left them.
The condition codes follow SPEC-0023's word test of D0 as for any OS trap (Z set when
the low word of D0 is zero, N when its top bit is set, V and C clear, X preserved). No
guest memory changes except the trap-return frame the dispatcher leaves below the
stack: the memory-error word at $0220, TheZone ($0118), ApplZone, SysZone, HeapEnd,
ApplLimit and both allocation cursors are untouched, and no resource, file or volume
state is read or written.

A RAM patch on trap slot $4F takes priority and runs in place of the acceptance, with
the dispatcher restoring A0 as for any OS trap whose bit 8 is clear; a patch on another
slot, InitApplZone's included, does not affect A04F, and a patch on A04F's slot does not
affect them. A call from a profile other than this one, or any other word of the family,
stops through the existing target terminal with guest state unchanged.

The Mac directory publishes a native ROM entry at trap slot $4F whose routine returns at
once. The installed 286 publishes native token $400038, routed to the callback that
already serves NewPtr, SetApplBase, NewHandle and InitApplZone, and its banked dispatcher
admits the word only in the profile that publishes that token (a superset of the
InitApplZone profile).

Decisions encoded here and open for the owner: A1, accept the word rather than refuse
it, which lets the selected disk run on but means everything the real trap does is
absent; A2, D0 is left alone, so the caller sees no result code (a real result register
is unknown), and a caller that tests D0 sees whatever it loaded; A3, no driver or
device state is created, which any later request that needs the driver will expose; A4,
the flags are the dispatcher's, not the service's; A5, A0 is preserved by the
dispatcher's own rule. If the owner rejects A1, the profile is reverted by removing slot
$4F's publication; nothing else depends on it. Any result that depends on this word is
labelled "with A04F as a no-op scope boundary". The
[receipt](../development/system-disk-rdrvr-install-20261212.md) separates authored
callers from the selected-disk observation. No physical or complete System/Finder
compatibility claim follows.
