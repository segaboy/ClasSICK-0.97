<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0273 - Menu resource parsing, publication and size callback

2026-12-14. SPEC-0196 / SRC-0661 / IMPL-0211.
Hosted startup-menu covers truncation at every byte before a complete
synthetic record, padding, missing advances, height limits, empty menus,
icon and shortcut allowances. The authored `.app14` tests application
override, System fallback, missing ID, truncated record, custom definition,
early call and unsupported message. Positive callers clear the dimensions,
invoke the installed size procedure and check the recomputed record and
the resident handle retrieved through GetResource. Host comparisons check
the stack, current list and guards.

The selected Mac trial joins two bounded observations at ZeroScrap.
It requires both the GetMenu return and an even, nonzero handle in one
of the two heaps before reporting the next request. No actual menu
data or metrics are retained.
[Windows receipt](../../docs/development/system-disk-get-menu-20261214.md).
