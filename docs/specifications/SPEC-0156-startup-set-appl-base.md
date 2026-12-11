<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
# SPEC-0156 - Ignored SetApplBase in the fixed startup heap

2026-12-11; SRC-0638 / IMPL-0187 / TEST-0249. This extends the disk-startup
developer profile only. General InitApplZone and dynamic zone growth remain
unsupported; SPEC-0030's hosted entry points retain their admission rules.

The published SetApplBase interface takes startPtr in A0 and returns a word
result in D0. A start below the current system-zone end is ignored: the system
zone never shrinks. The fixed SPEC-0146 startup system zone ends at $010000.
For the exact word A057 and unsigned A0 below $010000, return noErr while
preserving both zone identities, allocation cursors and all live payloads.
A0 is an argument, not a dereferenced pointer, so odd or zero starts in this
ignored range are accepted. Preserve all registers except D0's low word and
apply the existing TST.W result CCR rule, preserving X. Publish zero to MemErr
at $0220 using the same original-ROM-generation inference as SRC-0629.

For starts at or above $010000, refuse through the existing target terminal
before service effects. Do not pretend to implement the documented reset or
growth path by returning success. This refusal is a profile boundary rather
than a historical SetApplBase error code.

The Mac directory publishes an actual ROM entry. The installed 286 resource
profile publishes an authored A057/RTS thunk at its native token. Both respect
RAM patch precedence and allow calling the saved original entry after a patch.
The 286 uses its existing heap callback only after token resolution, instruction
and scratch admission; preflight the MemErr write and final commit before any
effects. Other banked-service profiles keep their previous admission scope.

The [receipt](../development/system-disk-set-appl-base-20261211.md) distinguishes
authored callers from private selected-disk observations. No physical or
complete System/Finder compatibility claim follows.
