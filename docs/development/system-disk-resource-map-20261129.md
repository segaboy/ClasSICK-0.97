<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# Reading the original System Disk resource map on November 29, 2026

On three BootHush cold starts per target, the original 690-5003-C disk
requested InitResources ($A995). Both diagnostic builds found the System
resource file by its live SysResName and copied the full 1,612-byte map
from its 127,488-byte resource fork to private RAM. The Mac executed the
disk's 68k code natively. The installed 286 ran it through the interpreter.
Both used the existing test-only returning screen-size callback.

| Build and input | Mac128K | Installed 286 |
| --- | --- | --- |
| Diagnostic, original disk | Map ready at 56,726,094 modeled cycles, 3/3 | Map ready at 154,401,867 modeled cycles, 3/3 |
| Diagnostic, eight authored controls | 8/8 | 8/8 |
| Normal, original disk | BlockMove returned and the zero screen vector led to PC zero, 3/3 | Halted before the startup file-open checkpoint, 3/3 |

These cycle counts include startup on each modeled machine. Neither
target has returned from InitResources. To do that, the guest needs a
working resource-file access path, a map handle, and the documented
reference number and globals. The normal boot also needs the screen-size
routine at $0810. Finder and physical hardware are still unverified.
[Screen call observations](system-disk-directory-20261128.md) ·
[Published Resource Manager contract](../../provenance/records/SRC-0634-startup-resource-map.md).

## What the controls establish

The authored resource fork was 1,600 bytes. Its 578-byte map started at
offset 982 and crossed noncontiguous allocation blocks. BootHush compared
all 578 bytes on both machines. Injecting a read error in the second
block left all destination bytes untouched. A separate live-name control
selected a 19-character mixed-case name independent of the boot header.
The other controls covered a missing file, malformed bounds, an invalid
name, an unmounted volume and an unrelated Toolbox request.

The host reader passed 2,112 checks in each of the optimized and sanitizer
builds. The existing MFS suite passed 113,215 checks per build. Coverage
includes selecting a version-zero entry among same-name versions and a map
at offset 66,996. Earlier structural resource preflight work is recorded
[separately](resource-media-20261118.md). This milestone validates the
outer fork bounds and retrieves the raw map. Guest heap allocation and
in-memory map bookkeeping remain open.

## Reproduction and identities

Run the paired diagnostic from the source root with a fresh output path.
Omit the optional disk argument to reproduce the authored cases alone.
The target executables and toolchains are the pinned versions used by
the [paired disk-startup suite](../../scripts/Build-DiskStartup.py).

```text
python -B scripts/Test-StartupResourceMap.py --m68k-bin M68K_BIN --tool-root PC_TOOL_ROOT --assembler WASM --emulator BOOTHUSH --sequence-emulator BOOTHUSH_SEQUENCE --output FRESH_DIRECTORY [--disk ORIGINAL_DISK]
```

Normal twin builds matched and passed all 88 authored cold boots. The
diagnostic twins also matched. The selected disk retained SHA-256
`1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647`.

| Receipt | SHA-256 |
| --- | --- |
| Paired resource-map trials | `e5066f105bfcf8fd84509a4d567ef0a0bda4331c701b06a922f6634ea4088c5b` |
| Diagnostic build manifest | `1c0cd65edf32247c66d75080b905f9d1c8661d2ebcadfd4b992db2a1bc2faf93` |
| Normal qualification | `bf48d5f538ea7af496121993e97811daee1ad16efa6ff714b811d2d9f9616737` |
| Normal build manifest | `11c0c32f70e6f54fb709ac288983780495db0ee3ba21207f4161cef69bea2780` |
| Normal original-disk checkpoints | `3d5296fbe4772db10da6c833e243250fecf2fd344872e6fea3d6c49802474130` |
