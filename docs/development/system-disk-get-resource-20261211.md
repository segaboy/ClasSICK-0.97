<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# System Disk GetResource on Macintosh 128K and installed 286 (Linux developer build)

On December 11, a Linux developer build of both targets answered GetResource
($A9A0) from the resource-fork reference that InitResources published. Under a
Linux BootHush, the selected System Disk's request returned on both targets and
the next unimplemented service on each is InitFonts ($A8FE). These are
developer-build results: the pinned Windows qualification suites for this slice
have not been run, and Finder and the System desktop have not booted. No caller
or runtime was patched to make the selected-disk trials proceed.

## Implemented scope

SPEC-0157 / SRC-0639 / IMPL-0188 / TEST-0250. A shared core
(`personality/system1/startup-get-resource.c/.h`) caches the raw map once,
walks only the type and reference lists a lookup needs, validates the one
payload it returns and streams it in 128-byte chunks. It touches no guest
memory. Each target reads its Pascal frame and low-memory globals, calls the
core, and publishes only after every read has succeeded.

| Situation | Result slot | ResErr | Heap and map |
| --- | --- | --- | --- |
| Present, first call | new handle | 0 | one block (master pointer plus payload), record handle set, cursor advanced once |
| Present, repeat call | same handle | 0 | no read, no allocation |
| Absent type or ID | NIL | -192 | unchanged |
| Not enough heap | NIL | -108 | unchanged; MemErr ($0220) not written |
| Malformed map, payload read failure, preload/indirect attribute, corrupt handle, call before InitResources | not written | unchanged | terminal stop; nothing published |

The sysHeap attribute ($40) selects the system zone; otherwise the current zone
(TheZone, seeded at $010000 by SPEC-0146). The Mac ROM publishes a native entry
at trap slot $1a0. The installed 286 publishes native token $40002a with an
authored A9A0/RTS thunk; the banked-service patch-return path now also pops the
Pascal arguments for A9A0, and reads the patch return address from the stack
pointer rather than the slot. RAM patches keep precedence and the saved original
stays callable. Other banked profiles keep their previous admission scope. The
286 runs disk-resident 68k code through its existing interpreter and supplies
this service in native C.

D5 is revised: lookup validates only the lists it walks and its one payload,
relying on InitResources' whole-map validation, rather than re-validating the
whole fork. Neither target links a runtime library, so the core builds its fixed
strides from shifts (the 286 payload has no 32-bit multiply helper, the 68000
ROM no libgcc) and uses no division.

Open decisions, with the encoded defaults: D1 returns -192 for both a missing
type and a missing ID (early systems may have differed; unverified, see SRC-0639);
D3 stops on failures rather than returning an I/O error; D4 leaves MemErr alone
on memory-full; D6 does not apply master-pointer flag bits; D8 extends the
banked patch-return path rather than refusing a RAM-patched A9A0 on the 286.

## Verification

Everything below ran under a Linux BootHush (`d347b43a94d51e1b3f317b764d7ffca6b19470ebfd335f3810667e8acfe7d426`,
built from BootHush `6df1f2365cf9c14fb324e8a23025ed71d2a4191a` plus an uncommitted
Linux port) on ClasSICK `58940060d1884c6be0e43da938f54aa9f98979b8` plus this
slice's uncommitted changes. The toolchain is a private Linux developer wrapper:
Ubuntu GCC 11.4 with GNU binutils 2.46 for m68k-unknown-elf, and the Open Watcom
snapshot of 2026-10-01 whose six Windows tool files match
`scripts/pc286-toolchain-lock.json`. The repo's `Build-DiskStartup.build()` runs
unchanged apart from tool substitution; the Linux tools' own hashes are pinned in
the private wrapper. This is not the qualified toolchain. Two independent builds
produced byte-identical ROM, installer, installed disk and manifest.

| Check actually executed | Result |
| --- | --- |
| Hosted lean-core test, ASan/UBSan, `-Werror` | 781 checks passed |
| Hosted banked dispatcher test (`tests/banked-get-resource.c`) | 183 checks passed |
| Existing hosted banked-services and banked-trap-set tests on the changed dispatcher (gcc, ASan/UBSan, outside CMake) | 619,707 and 701,974 checks passed |
| 22 PC sources under Open Watcom `-we`; 286 link | clean; payload 40,802 of 43,008 bytes; BSS end $CAE3 |
| Mac ROM, repo layout and stack checks | 17,128 of 65,536 bytes; C frame sum 3,228 of 5,120 |
| New authored GetResource suite, both targets | 9 cases each pass; guest-visible state byte-identical across targets |
| InitResources regression | 24 authored cold boots passed |
| Resource-fork reference regression | 18 paired cold boots passed |
| SetApplBase regression | 20 paired boots passed |
| Resource-map regression | paired trials passed |
| Screen-size regression with the selected disk | passed |
| Service-boundary suite with the selected disk | passed (bounded observation) |
| 286 installer floppy on a blank 21,411,840-byte disk, same keys and stop as `Test-DiskStartupBuild.py` | installed disk SHA-256 equals the manifest's; the blank input unchanged |
| Installed 286 continuation classifier (updated here) | authored controls and three selected-disk cold starts passed; terminal GetResource now classified as native, next service InitFonts |
| Selected disk, both targets, three repeats each | GetResource returned and the next service reached; repeated identically |
| Tilt on the Linux BootHush (retained ROM) | all 15 side-dash scenarios pass; 42 input files byte-identical to the Windows run; title-state write check passed |

The nine authored cases are absent, present (system and application heap),
no-memory, RAM-patched, late read error, malformed length, corrupt handle and
call before InitResources. The late-read case places the map in the second
allocation block so that a fault on the payload-only sector can surface only
after InitResources succeeds. Frozen suites ran against the new build with
their Windows hash pins and receipt writing replaced by a private harness that
still checks both twins, the sources against the tree and the disk hash.

The selected Mac request is GetResource of the type 'DSAT', ID 0; the trial did
not record whether it was found. The Mac reaches the GetResource entry at cycle
56,888,998, its return at 95,819,938 and then requests InitFonts. The 286 reaches
its entry at 158,928,694 and publishes at 162,506,744, and its dispatcher
refuses the next service at 163,173,505. Only documented argument fields and our
own service boundaries were observed; the disk's SHA-256 was
`1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647` before and
after, and no disk bytes are recorded here. Authored disks are synthetic
fixtures; neither result type establishes physical behavior, complete ROM
parity or boot acceptance.

Corrected during the work, not counted as qualification: the Ubuntu m68k
assembler could not assemble the Mac ROM source (relocations against global
labels), so binutils 2.46 for the ELF target was built; the 286 link first failed
on the missing 32-bit multiply helper and the lean core was changed to shifts;
the shared fixture's map placement defeated the late-read case until the harness
moved the map for that case alone; the resource-probe profile needed the new Mac
stub and a fork-only dispatcher macro in `probes/pc286/init-resources.c`.

## Not run

The pinned Windows build and its qualification (`Test-DiskStartupBuild.py`, the
90-boot standard suite), `Test-ScreenSizeCaller.py` and `Test-StartupSystemName.py`
(both pin the earlier exact ROM and manifest), `ChecksumRetry`, `ServiceLabels` and
`Files` (no runnable entry point, or a harness tied to its own build), the
repository guard, CMake registration of the two new hosted tests, and Tilt's other
`test_*` scripts. Provided for the Windows run:

```powershell
python -B scripts/Test-StartupGetResource.py --build $build --emulator $qualified --sequence-emulator $sequence --service-observer $observer --qualification-sha256 $digest --m68k-bin $m68k --output $getresource --disk $disk
python -B scripts/Test-PC286InitContinuation.py --kit $build --emulator $sequence --disk $disk --output $continuation
```

`$build` is a fresh `Test-DiskStartupBuild.py` output whose `report.json` digest
is `$digest`; the other variables are defined in the
[SetApplBase receipt](system-disk-set-appl-base-20261211.md).

| Artifact | SHA-256 |
| --- | --- |
| Mac ROM (Linux developer build) | `44aa61461cd4c2c20f28b55a5299548332f0346b7ea46745a545f128901fd2b5` |
| 286 installer | `12cf16c2208955f1f0132e2a3108ff8ae83ee91c04a737b3c738616ca17e4fb9` |
| Installed 286 disk | `aae43d57a0e9fa721d7123083e205e2515e16c0a4c06a351985da2337e26d148` |
| Manifest | `f706154a40292f50f7e636cca0e1888b90a711b24299204013708d9bd53fd565` |
| Authored GetResource report | `397ecc8f778dc19cf54bf6b21d7efe794d09444df691e54d84d4e55d3de27c89` |
| Selected-disk trial report | `bf3d258e5c637baf2970d1e1195db44d98d4ae0070ab9ec57c566caa2a6f2267` |
| 286 continuation report | `e93f9e2892ced18b4844a7725679ae95eac7b770a82538518deba3d4bf68c2d0` |

## Private exploration beyond InitFonts

A scratch copy of the Mac build, kept outside the repository, accepted unknown
Toolbox calls without effect and logged their trap words, to see how far the
selected disk goes. It is not a repository build and no result above depends on
it. On the selected disk it logged InitFonts ($A8FE), then SysError ($A9C9) with
D0 = 40, which the published system-error table names as the "Welcome to
Macintosh" greeting; the published System Error Handler description loads the
'DSAT' resource with ID 0 for that alert, matching the GetResource request above.
The next request was `_Open` ($A000) of the file named "System" on volume 0 with
read permission and no resource-fork flag, which the startup Open service defers.
So the next real work after InitFonts is the greeting alert (QuickDraw drawing)
and a data-fork Open with reads. The exploration read only trap words, documented
parameter-block fields and our own service state, never instruction bytes of the
disk; the disk's SHA-256 was unchanged.

## Limits and next blocker

The next implementation blocker is InitFonts, which needs a Font Manager, an
original system font asset and QuickDraw text that the project lists as not yet
implemented ([parity record](original-rom-parity-20261119.md)). Window, Menu,
Event, Dialog, TextEdit and Desk Manager follow. Writes and persistence,
System/Finder startup, full original-ROM and native-286 parity, human provenance
review (including the Resource Manager page and error-code check in SRC-0639) and
physical qualification remain open. x64 stays paused. Claude (Sonnet 5.5) did the
work directly; effort was not metered apart from tool waits. Existing unrelated
checkout edits are preserved.
