<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# A usable resource-fork reference on the Mac ROM and installed 286

The normal products now implement synchronous PBOpenRF and PBGetEOF for
one read-only resource fork on the mounted MFS startup disk. On both
machines an authored 68k caller opened a fork, saved the returned
reference, and overwrote its opening parameter block. It used the saved
reference in a different parameter block to retrieve the correct
73,783-byte length twice. The data fork in that entry was empty. The
earlier same-name entry had a different version and fork length.

| BootHush cold starts | Result |
| --- | --- |
| Normal builds, nine authored fork tests on each target | 18/18 passed, including the empty fork, invalid reference, missing file, wrong version, late chain cycle, duplicate open, caller buffer, odd PB and guest patch/restore within the suite |
| Normal builds, existing startup suite | 88/88 passed across the Mac and 286 |
| Returning diagnostic, owner-selected 690-5003-C | Three starts per machine bound reference 2, resolved its logical EOF to 127,488 bytes and loaded the full 1,612-byte System resource map |
| Returning diagnostic, authored controls | 16/16 passed, including interrupted map acquisition with no published reference |
| Normal builds, owner-selected 690-5003-C | Three Mac starts reached PC zero through the empty screen-size vector after BlockMove. Three installed 286 starts halted before PBOpen |

At InitResources the diagnostic reached its terminal at 56,766,530 modeled
cycles on the Mac and 154,495,886 on the 286. The original boot code
still awaits a return. To publish the in-memory resource map the
Resource Manager needs a guest system-heap handle, the initialized
map and its globals. The normal startup also needs the screen-size
routine at $0810. These tests cover one native file slot and EOF lookup.
They do not establish guest FCB-table compatibility, Finder startup,
read/close through that reference or physical-machine behavior.

The host map and binding tests passed 2,124 checks in both optimized and
sanitizer builds. The normal 286 payload uses 32,402 bytes. Its diagnostic
uses 34,024 bytes and fits in the existing installer. The native Mac
resource-open stack bound is 776 bytes of the 1,024-byte private stack.

The legacy banked-service test build now discards unused functions at
link time, using the existing four-track loader. Six hosted cases, five
generic suites and eleven 286 boots passed, including nine deliberate
corruption cases. Its unoptimized image occupies 28,744 bytes.

## Reproduction

Run the [normal twin-build qualification](../../scripts/Test-DiskStartupBuild.py)
with the pinned Windows 68000 toolchain, 286 compiler/assembler and
BootHush executable. Supply that output directory and report identity to
the new runner. The optional original-disk trials use the November 29
[resource-map runner](../../scripts/Test-StartupResourceMap.py) with the
same toolchains, sequence-capable BootHush and the selected external disk.

```text
python -B scripts/Test-StartupForkReference.py --build NORMAL_QUALIFICATION --qualification-sha256 REPORT_SHA256 --emulator BOOTHUSH --m68k-bin M68K_BIN --output FRESH_DIRECTORY
```

| Receipt | SHA-256 |
| --- | --- |
| Normal build manifest | `ce0914dc58dea4f7674fb7a73dc08519ecb366f21141f941a29192115479d40a` |
| Normal qualification | `7c17598b4cf95a39dc6968ce8c350db5f0b5fc1d463895c53b2b68380818440b` |
| Authored normal fork tests | `6c0f2464485ef5759dda017084743b18c6df45fe0fca123b0db5945fa16141c2` |
| Original disk and authored map diagnostics | `d0429841fb5c9bf69c16453f2d93e20be7e915aa56ce9212abadbe32422b17a6` |
| Normal original-disk boundary | `5431eafa4dd4cd587356cf12fa35bbb0d402bbd556e213c17a4d4241802b7584` |
| Legacy banked-service regression | `781ae52dccdd5fd9faf08498c11d78300a6ee91b7b72435adf3c73eb55c7e5dc` |
| Selected original disk | `1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647` |
