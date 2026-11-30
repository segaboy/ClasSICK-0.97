<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0246 - Resource-fork reference lifetime and logical EOF

The [68k fixture](../../tests/startup-fork-reference.S) overwrites its
open parameter block and passes the returned reference to PBGetEOF in
another parameter block. The [paired runner](../../scripts/Test-StartupForkReference.py)
checks the guest registers, status, output bytes and preserved inputs
on both targets. The original-disk diagnostic independently tests the
reference formed while acquiring the actual System map. The host test
covers a read failure before the reference can become usable.
[Receipt and reproduction](../../docs/development/system-disk-fork-reference-20261130.md).
