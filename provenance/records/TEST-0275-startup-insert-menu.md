<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0275 - Ordered menu insertion

2026-12-14. SPEC-0198 / SRC-0663 / IMPL-0213.
The authored `.app15` loads, detaches and inserts three original menus
and retries one handle. Two positive cases distinguish insertion before
an existing ID from appending on a missing ID. The runner checks the list
handle, ordered entries, spacing, zero trailer, stack, error word, screen
and count. Three negative cases cover allocation failure, a submenu and
an unrecognized handle. Selected observations independently check the
three linked checkpoint windows, the terminal count and the next trap.
[Windows results](../../docs/development/system-disk-insert-menu-20261214.md).
