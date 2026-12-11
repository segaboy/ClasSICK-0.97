<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
# System Disk passes SetApplBase on Macintosh 128K and installed 286

On December 11, three unassisted BootHush cold starts per target passed the
selected System Disk's SetApplBase request. Both normal developer products
subsequently requested GetResource, which remains unimplemented. Finder and
the System desktop have not booted. No caller or runtime was patched to make
these selected-disk trials proceed.

## Implemented scope

SPEC-0156 / SRC-0638 / IMPL-0187 / TEST-0249 implement the published ignore
rule: a start below the system-zone end cannot shrink that zone. The selected
disk requests $E300, below this startup profile's fixed $10000 boundary. Both
targets return noErr without resetting the application heap, moving its start,
or invalidating existing allocations. The Mac observation confirms a single
word write of zero to MemErr and preserved A0. The 286 observation crosses the
native heap callback after map publication, resumes guest dispatch, and retains
TheZone and ApplZone at $10000. Its independently qualified terminal classifier
then identifies GetResource.

Starts at or above $10000 still refuse before service effects. This deliberately
bounded behavior does not implement zone growth or InitApplZone. The native
Mac leaf and installed 286 callback preserve patch precedence and saved-entry
calls. The generic hosted heap and earlier banked execution profiles retain
their admission rules. The 286 executes disk-resident 68k code through its
existing interpreter and supplies this service in native C; it is not native
execution of 68k instructions on the 286.

The lead used independently written published-interface summaries and original
project code. No Apple/Microsoft implementation, disk code inspection,
disassembly, manual samples, game code or third-party emulator implementation
was used. Disk execution is separately authorized read-only black-box evidence.
Codex performed the work directly; no extra agents or external workers were
used. Active effort was not metered separately from tool waits.

## Verification

All runs used native Windows tools and BootHush only; no WSL or other emulator.
The build is based on `ddc4c00a1c3c14ab31848e4daa6d1a259b42daa2` plus this
slice's source changes. The manifest pins every linked source/header and tool.
Fresh native 68000/C16 twins match, and the 286 installer produces the exact
expected whole-disk image from a blank disposable disk.

| Check actually executed | Result |
| --- | --- |
| Standard startup twin build, install and original authored callers | 90 cold boots passed |
| New SetApplBase caller matrix | 20 cold boots passed, ten on each target |
| InitResources regression | 24 authored cold boots passed; six selected-disk return trials repeated |
| Resource-fork reference regression | 18 authored cold boots passed |
| Installed 286 terminal classifier | 47 authored controls and three selected cold starts passed; GetResource at cycle 158,183,037 |
| New selected-disk observer | Three cold starts per target passed with repeatable checkpoints |
| Hosted banked trap-set and service CTests | Both passed with strict Windows Clang warnings |

The 20-case matrix checks zero, odd, interior, last-even and last-byte ignored
starts; exact-boundary, upper and unsigned-max refusals; RAM patch precedence;
and saved original calls after a patch. It checks D0's preserved high word,
D1/D2/A0/A1, stack, X/N/Z/V/C, MemErr, both zone globals, both allocation
cursors and previously written payloads. A patch receives an otherwise refused
start and returns its own result. The saved original still implements the
ignored branch while that patch remains installed.

The selected Mac reaches SetApplBase at cycle 56,948,112, the service RTE at
56,948,300 and the decoded GetResource request at 56,948,592. The filtered
observer retains one MemErr word write at step four without values in its
access log. Only documented API fields and our own service boundaries are
observed; no disk instruction bytes or private payloads are recorded here.
The source disk, generated read-only transport and installed runtime preserve
their hashes. These are verified executions within an emulator. Authored disks
are synthetic fixtures; neither type of result establishes physical behavior,
complete ROM parity, boot acceptance or persistent file operations.

Two preliminary issues were corrected before the final results: the initial Mac
directory lookup lacked admission for the new native entry, and a caller checked
MemErr after a later NewPtr had overwritten it. The final caller snapshots
MemErr immediately after SetApplBase and checks later allocation continuity
separately. A fork regression invocation using the sequence observer was
rejected by its pinned input guard; the correct qualification executable passed.
The first host configure could not find Python; an explicit existing native
interpreter resolved it. The final CTests passed. None of these failed attempts
is counted as qualification.

## Reproduce and inspect evidence

External output root: `C:/Repos/.task-temp/ports-20261211-a`. Generated ROMs,
images, raw reports, captures and logs remain outside Git. Use fresh output
directories for every command. Existing tool identities are pinned by the build
scripts; `$m68k`, `$c16` and `$wasm` identify the qualified Windows toolchains.
`$qualified` is BootHush SHA-256 `543767ae09f39d330803c05bd34311b3b3f485e53f00ec814c54c82d9c8a329f`;
`$sequence` is `20c4e0e49372554e43c1409704ff51b54aca7f285cb93685dc5bb6c808905569`.
`$observer` is the new executable below. `$disk` is the separately held admitted
original image. Do not copy it into this repository.

```powershell
python -B scripts/Test-DiskStartupBuild.py --m68k-bin $m68k --tool-root $c16 --assembler $wasm --emulator $qualified --output $build
$digest = (Get-FileHash "$build/report.json").Hash.ToLower()
python -B scripts/Test-StartupSetApplBase.py --build $build --emulator $observer --qualification-emulator $qualified --qualification-sha256 $digest --m68k-bin $m68k --output $controls
$controlDigest = (Get-FileHash "$controls/report.json").Hash.ToLower()
python -B scripts/Test-SystemDiskSetApplBase.py --build $build --emulator $observer --qualification-emulator $qualified --qualification-sha256 $digest --controls "$controls/report.json" --controls-sha256 $controlDigest --disk $disk --output $selected
python -B scripts/Test-StartupInitResources.py --build $build --emulator $qualified --sequence-emulator $sequence --qualification-sha256 $digest --m68k-bin $m68k --disk $disk --output $init
python -B scripts/Test-StartupForkReference.py --build $build --emulator $qualified --qualification-sha256 $digest --m68k-bin $m68k --output $forks
python -B scripts/Test-PC286InitContinuation.py --kit $build --emulator $sequence --disk $disk --output $continuation
```

The standard 90/24/18 suites retain their qualified earlier BootHush identities;
the new 20-case suite and six selected-disk observations use the new filtered
observer. Both are actual BootHush runs, not inferred test equivalence.

| Artifact or report | SHA-256 |
| --- | --- |
| Selected original disk | `1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647` |
| New BootHush active-profile executable | `b1bc722406ee0fb0d4eb62721f7d823a25fa37bee61b60e9c5a0c1287481a489` |
| Mac ROM | `7fe5e38a4f5f48ac7d8eba16b50f06aa48f77cc27ee50aa90993c99642add826` |
| Native 286 installer | `bcc8c227fff5a184c07e20d5f30d69ee23578b43b4c6cd39868e85934eae93bb` |
| Installed runtime disk | `2de19cd76f5a8d35faf43257912d4c38e09e95fbf609fc327470b522a68e1446` |
| Manifest | `b44119b3a3a0ded30f67406bbb8a7a23d20f36e90ec017a4535d8f377182ce04` |
| Standard startup qualification | `9f323bebb57742b38bc6d56deea3626c32f3a31a848b2dc87b64ea02909340eb` |
| SetApplBase controls | `48f63eacaa08bfbfc798f76e4ddd529d14a0620f7e3098c82f92e862759a0e1c` |
| Selected-disk observer | `3828ceaaa4edda01f17941ed0508cb7402a0b617edaee19c3fb390130298a71d` |
| InitResources regression | `964707ce413fc939f49e61b1f620d08f2f8bdec374e65907fe3b28ef932ae124` |
| Fork-reference regression | `3828d0807d22322366a11130c2638a18f16150235553b7c665bb4d66b78ba33c` |
| Installed 286 continuation | `6fef28f6ff84bb71d8d3cd31d7e65f3ca43fe53528635d6d95f2a5ebefa4b80a` |

BootHush [6df1f2365cf9c14fb324e8a23025ed71d2a4191a](https://github.com/segaboy/boothush/commit/6df1f2365cf9c14fb324e8a23025ed71d2a4191a)
adds the address filter; its 59-test run passed 57 and skipped two optional
fixtures. Its active-profile twins retain the paused x64 archive unchanged.
Tilt [412df494c59324653d156bfdf47f6da6f0dea8cf](https://github.com/segaboy/Not-Super-Tilt-Bro/commit/412df494c59324653d156bfdf47f6da6f0dea8cf)
checks one state-byte write across 114,838 CPU steps and passes all 15 gameplay
scenarios (628 checked frames) on the same new executable. The game ROM remains
byte-identical. No new game compatibility, human or physical claim follows.

The next implementation blocker is disk-backed GetResource with the established
map handle, resource-fork reference and Pascal result contract. System/Finder
startup, writes/persistence, full original-ROM/native-286 parity, human provenance
review and physical qualification remain open. x64 stays paused; published
previews are unchanged. Existing unrelated checkout edits are preserved.

The indexed repository guard passed 2,324 text/source files, 134 registered
PNG screenshots and two reviewed GIFs. Staged paths exclude the pre-existing
Windows/viewer edits and untracked research/media. The guard checks structure,
links and payload exclusions; independent human provenance review remains open.
