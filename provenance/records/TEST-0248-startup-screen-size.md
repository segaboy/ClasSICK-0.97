<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0248 - Screen dimensions, stack cleanup and disk continuation

The [authored caller](../../tests/startup-cursor.S) patches the vector,
chains through the saved entry, checks both outputs and adjacent canaries,
and records SP and A0 after return. The paired startup tests exercise
the normal products on the supplied disk. [Trials, scope and reproduction](../../docs/development/system-disk-screen-size-20261202.md).
