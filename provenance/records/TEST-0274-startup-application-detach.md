<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0274 - Detach from both resource maps after Launch

December 14, 2026. SPEC-0197 / SRC-0662 / IMPL-0212.
The authored application now detaches the menu obtained either from the
application overriding the System resource, or from the System map only.
It checks success, resNotFound on the second call, stack balance, a new
handle for a fresh GetResource, the original master pointer and data,
and the complete newly read raw record. The selected runner joins three
checkpoint windows at ZeroScrap and the GetMenu return. It requires a
resident menu handle, a DetachResource return and zero ResErr before
reporting the next selector. [Windows results](../../docs/development/system-disk-application-detach-20261214.md).
