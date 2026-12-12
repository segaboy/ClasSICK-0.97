<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# TEST-0252 - Paired SysError controls and disk continuation

2026-12-12; SPEC-0159 / IMPL-0190 / SRC-0641. Six authored cold boots per target
pass on a Linux BootHush with a Linux developer build: the greeting called twice
(one with a nonzero high word), another code, a zero low word, a RAM routine
owning the trap, a RAM-patched first call followed by the saved entry, and a patch
followed by a refused code. D0-D1/A0-A1 and the stack pointer are checked, and
guest state is byte-identical across the Mac ROM and the 286 runtime. A hosted
dispatcher test passes 212 checks under sanitizers; the GetResource and InitFonts
dispatcher tests, banked-services and banked-trap-set pass unchanged. The InitFonts and
GetResource authored suites, and the InitResources, fork-reference, SetApplBase,
resource-map, screen-size, service-boundary and 286-continuation regressions,
pass on the new build, and the installer on a blank disk reproduces the manifest.
Three original-disk starts per target return from SysError; the next request is
`_Open` ($A000), which the startup Open service defers and the profile refuses.
These are developer-build results; the pinned Windows qualification has not been
run. [Exact identities, commands and limits](../../docs/development/system-disk-sys-error-20261212.md).
