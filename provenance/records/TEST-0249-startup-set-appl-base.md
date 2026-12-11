<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
# TEST-0249 - Paired SetApplBase controls and disk continuation

2026-12-11; SPEC-0156 / IMPL-0187 / SRC-0638. Twenty authored cold boots
pass on BootHush: ignored zero/odd/interior/last-byte starts, boundary and
out-of-range refusals, patch precedence and saved original calls on both
targets. Register/CCR/stack, live allocations, cursors, globals and MemErr
are checked. Ninety startup and 42 resource-map/fork regressions pass, as do
the two hosted banked trap/service CTests. Three original-disk starts per
target pass this service; the next unimplemented request is GetResource.
[Exact identities, commands, corrected test assumptions and limits](../../docs/development/system-disk-set-appl-base-20261211.md).
