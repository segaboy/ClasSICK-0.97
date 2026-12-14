<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0261 - Paired GetFileInfo controls and disk continuation

2026-12-12; SPEC-0167 / IMPL-0199 / SRC-0649. Nine authored cold boots per target pass on a
Linux BootHush with a Linux developer build. They cover lookups by name with volume references
-1, 0 and 1 and in mixed case, the complete fifty-byte output compared with values computed
from the authored directory (including a copy of the volume whose first file is locked and
carries Finder bytes and dates), the unchanged rest of the parameter block, fnfErr, bdNamErr
and nsvErr (with the next call still answering), another file's open data fork while the call
answers, and a RAM routine on slot `$0C` owning the call and then handing it back. Refused
calls (a path name, a nonzero version number, a positive directory index and a file with an
open fork) stop the boot with the block exactly as the caller prepared it. Guest state is
byte-identical across the Mac ROM and the 286 runtime. Run against the previous build, which
refuses `A00C`, the first case fails on the Mac. A hosted dispatcher test
(`tests/banked-get-file-info.c`, 641 checks, under sanitizers) covers profile gating (a
negative control that admits the word one profile late fails), every neighbouring flag
combination, every earlier service reaching its own callback, patches, wrong directory targets
and every refusal. A hosted core test (`tests/startup-get-file-info-core.c`, 55 checks, under
sanitizers) drives `cs_startup_get_file_info` over a synthetic MFS volume with hand-written
expected output; four deliberate defects (wrong flag bit, a one-off index limit, a dropped
data fork comparison, a swapped length field) are each caught. The other hosted tests, the
earlier authored suites (GetResource, InitFonts, SysError, data fork, NewHandle, InitApplZone,
A04F, ReleaseResource, DetachResource and CompactMem), the six-shard disk-startup build suite,
the InitResources, fork-reference, SetApplBase, resource-map, service-boundary and
286-continuation regressions pass on the new build, and the installer on a blank disk
reproduces the manifest. Three original-disk starts per target return from GetFileInfo; the
disk's own request (the name "Finder") is answered with noErr, and the disk then asks for
`A9F2` (`_Launch`), which the profile refuses. These are developer-build results; the pinned
Windows qualification has not been run.
[Exact identities, commands and limits](../../docs/development/system-disk-get-file-info-20261212.md).
