# ClasSICK 0.97

## Current System Disk result

On December 14 the Mac inserted five menus in memory and reached
`AddResMenu` in three Windows BootHush trials. The bar was still blank.
The installed 286 stopped at `Launch` in three runs. Neither completed startup.
[Latest results](docs/development/system-disk-insert-menu-20261214.md),
[Application resource detachment](docs/development/system-disk-application-detach-20261214.md),
[GetMenu results](docs/development/system-disk-get-menu-20261214.md),
[InitMenus and empty bar](docs/development/system-disk-init-menus-20261214.md),
[TENew results](docs/development/system-disk-te-new-20261214.md) and
[CharWidth qualification](docs/development/system-disk-charwidth-20261214.md).

## Earlier milestones

On December 11, the normal Macintosh 128K ROM and installed 286 each
passed the supplied System Disk's SetApplBase call in three unassisted
BootHush cold starts. Startup now stops at the unimplemented GetResource
request, before Finder. The full System Disk boot remains incomplete.
[December 11 results](docs/development/system-disk-set-appl-base-20261211.md).

Later on December 11, an unqualified Linux developer build with a disk-backed
GetResource answered the selected disk's first resource request on both targets
under a Linux BootHush; the next unimplemented service is InitFonts. The pinned
Windows qualification has not been run and nothing has booted.
[Developer-build receipt](docs/development/system-disk-get-resource-20261211.md).

On December 12, the same unqualified developer build loaded the selected disk's
system font resource at InitFonts on both targets under a Linux BootHush and
returned; the next unimplemented service was SysError. The pinned Windows
qualification has not been run and nothing has booted.
[Developer-build receipt](docs/development/system-disk-init-fonts-20261212.md).

On the same day SysError's startup greeting code was accepted (without drawing
anything) on both targets, and the selected disk's next request is a data-fork
Open of its System file, which is not yet implemented.
[Developer-build receipt](docs/development/system-disk-sys-error-20261212.md).

Then the selected disk's data-fork Open of its System file and the Close that
follows were serviced (read-only, no reads yet) on both targets; the next request
is a NewHandle, which is not yet implemented. The pinned Windows qualification has
not been run and nothing has booted.
[Developer-build receipt](docs/development/system-disk-data-fork-20261212.md).

NewHandle then followed on both targets (the selected disk's system-heap, cleared
allocation returns); the next request is InitApplZone, which is not yet implemented.
The pinned Windows qualification has not been run and nothing has booted.
[Developer-build receipt](docs/development/system-disk-new-handle-20261212.md).

InitApplZone followed on both targets (the selected disk's request after NewHandle returns);
the next request, A04F, is not yet implemented. The 286 installer payload has 92 bytes of
headroom left. The pinned Windows qualification has not been run and nothing has booted.
[Developer-build receipt](docs/development/system-disk-init-appl-zone-20261212.md).

A04F followed (the selected disk's request after InitApplZone). It is only accepted, with no
effect, as a labelled scope boundary because no usable source documents it, so results that
depend on it say so; the next request is ReleaseResource (A9A3), not yet implemented. The 286
installer payload ceiling was raised so the payload has room again. The pinned Windows
qualification has not been run and nothing has booted.
[A04F receipt](docs/development/system-disk-rdrvr-install-20261212.md),
[installer headroom receipt](docs/development/pc286-installer-headroom-20261212.md).

ReleaseResource (A9A3) followed on both targets and is implemented from Apple's published
Resource Manager reference (the handle's master pointer is set to NIL, memory is leaked
because the startup allocator cannot free). The selected disk then asks GetResource for an
`INIT` resource, which returns, and then for DetachResource (A992), which followed. The 286 near
segment has about 5,200 bytes left. The pinned Windows
qualification has not been run and nothing has booted.
[Developer-build receipt](docs/development/system-disk-release-resource-20261212.md).

DetachResource (A992) followed on both targets, from the same published reference (the map record's
handle is set to NIL, the block and its master pointer stay, a later GetResource reloads under a new
handle). The selected disk walks `INIT` IDs 0 to 31, detaching the three that exist, and then asks for
CompactMem (A44C), which followed. The 286 near segment had about 5,000 bytes left. The pinned
Windows qualification has not been run and nothing has booted.
[Developer-build receipt](docs/development/system-disk-detach-resource-20261212.md).

CompactMem (A04C, and A44C for the system zone) followed on both targets, from Apple's published
Memory Manager reference: the startup allocator never frees, so nothing can move and the result is
the room left in the zone. The selected disk then asks for BlockMove twice, which is already served,
and for GetFileInfo (A00C), which followed (below). The 286 near segment had about 4,570 bytes
left. The pinned Windows qualification has not been run and nothing has booted.
[Developer-build receipt](docs/development/system-disk-compact-mem-20261212.md).

GetFileInfo by name (A00C) followed on both targets, from Apple's published File Manager reference:
the call returns the lock bit and the directory entry's Finder bytes, file number, fork block numbers,
lengths and dates, with by-index lookups, path names and files with an open fork still refused. The
selected disk's own request, for the file named "Finder", is answered with noErr; the disk then asks for
`_Launch` (A9F2), a Segment Loader call that is a much larger job than the services so far. The 286 near
segment has 3,923 bytes left, so its memory layout must change before more services are added. The
pinned Windows qualification has not been run and nothing has booted.
[Developer-build receipt](docs/development/system-disk-get-file-info-20261212.md).

`_Launch` (A9F2) and `_FlushEvents` (A032) followed on the Mac only: the selected disk's Finder now
starts running under BootHush. Its resource fork becomes the first resource file, its A5 world and segment 1
are built, and its preload resources are loaded; routine offsets in the jump table count from after the
four-byte segment header (decision L9, which supersedes an earlier rule and needs the owner's confirmation).
Its first request, `_FlushEvents`, returns, and its next request is `_InitGraf` (A86E), which needs QuickDraw
global initialization and its default pattern and cursor assets, an owner decision. **Nothing has booted:**
no window, menu or desktop exists. The 286 still refuses `_Launch` and has about 3,857 bytes left in its near
segment. The pinned Windows qualification has not been run.
[Developer-build receipt](docs/development/system-disk-launch-20261213.md).

`_LoadSeg` (A9F0) is implemented on the Mac as well: an unloaded jump table entry loads its code segment, every
entry the segment header names becomes a loaded entry, and the caller resumes with its registers and return
address intact (decisions L11 to L14 need the owner's confirmation). An authored two-segment application checks
it on the Mac, the 286 refuses it, and the selected disk's request order is unchanged. Nothing has booted.

`_InitGraf` (A86E) and the Finder's second `_InitFonts` (A8FE) are served on the Mac: the published QuickDraw globals
are written below the application's pointer with original placeholder patterns and cursor (decision Q1 in SPEC-0172,
which the owner must confirm; font and glyph data are not covered), and the second `_InitFonts` searches the
application's map before the System map (SPEC-0173). The selected disk's Finder now reaches `_InitWindows` (A912),
which is not served. Nothing has booted. [Developer-build receipt](docs/development/system-disk-init-graf-20261213.md).

`_InitWindows` (A912), `_MoreMasters` (A036), `_ZeroScrap` (A9FC) and `_InfoScrap` (A9F9) are served on the Mac, the zone records they read are
written, and `_GetResource` searches the application's map before the System map (SPEC-0174 to SPEC-0178). The desktop is an original
placeholder (decision W1: no text, no font data). The selected disk's Finder now calls `_LoadSeg` for segment 2, which the profile refuses for lack of
memory: that segment's code is larger than the application zone of SPEC-0146 (decision H1). Nothing has booted.
[Developer-build receipt](docs/development/system-disk-init-windows-20261213.md).

The zones now sit at `$4000` to `$7600` (system) and `$A000` to `$1A700` (application) on the Mac (SPEC-0179, decision H1), which lets `_LoadSeg` of
segments 2 and 3 through. `_SetApplLimit`, `_DisposHandle` of NIL, `_TEInit`, `_InitDialogs`, `_InitAllPacks`, `_GetCursor` and `_SetCursor` are served
(SPEC-0180 to SPEC-0186), and the selected disk's Finder then reaches `_EventAvail` (A971), which is not served: the next step is an Event Manager
and an event source. Nothing has booted. [Developer-build receipt](docs/development/system-disk-event-frontier-20261214.md).

The Event Manager's null event, `_GetWMgrPort`, `_OpenPort`/`_SetPort`/`_GetPort`, `_NewRgn`/`_RectRgn`/`_SetRectRgn` and `_TextFont`/`_TextFace`/`_TextMode`/`_TextSize` are now served
(SPEC-0188 to SPEC-0192). The Finder then asks `_CharWidth` (A88D), which needs font metrics: decision T1 (use the disk's own `FONT` resources at run time, original placeholder
metrics, or stop here) is the owner's. Nothing has booted. [Developer-build receipt](docs/development/system-disk-text-frontier-20261214.md). The follow-up [receipt](docs/development/system-disk-charwidth-20261214.md) covers the call-graph stack bound and `_CharWidth` served from the disk's own FONT resource, after which the Finder's next request is the unserved `$A9D2`.

## Earlier startup milestones

Next milestone, 2026-11-17: boot the owner-selected Macintosh System Disk against
ClasSICK on Mac128K and native 286. [Acceptance, current gaps and implementation order](docs/development/system-disk-boot-20261117.md).
2026-11-18: the exact disk is identified. Native Mac and 286 readers traverse
all 10 files and 20 forks with matching counts and digests in repeated runs.
[Read-only media evidence](docs/development/mfs-media-20261118.md).
System/Finder startup and the full-use workload remain unfinished.

The November 19 disk-startup developer build produces a 64 KiB Mac ROM
and a native 286 installer without embedding a System Disk. Both start
68k code loaded from a separate floppy. The Mac now reaches its Line-A
vector on the supplied disk. The 286 interpreter still stops during disk
startup. [Build and test the startup artifacts](docs/development/disk-startup-build-20261119.md).

On November 20, three read-only trials identified NewPtr as the first service
the supplied disk needs on the Mac. The installed 286 still stops on its
third dispatch. [Current startup results](docs/development/startup-service-boundary-20261120.md).

On November 21, the Mac ROM returned from NewPtr and completed 906 instructions
in the supplied disk's boot sectors. PBMountVol is the next missing service.
The installed 286 passed the same allocator tests and still stops on the third
dispatch from this disk. [Paired startup results](docs/development/startup-allocation-boundary-20261121.md).

On November 22, the Mac ROM and freshly installed 286 both mounted an
authored MFS floppy and returned its volume metadata to the same 68k caller.
All 50 generated cold boots passed. [Paired synthetic mount milestone](docs/development/mount-vol-20261122.md).

The Mac ROM subsequently mounted the **original System Disk** in all three
cold boots after startup published the internal drive number. The disk's
next unsupported call in that build was BlockMove. The installed 286 stopped during its
36th guest dispatch. [Original-disk results](docs/development/system-disk-boot-drive-20261122.md).

On November 23 the Mac ROM returned successfully from BlockMove in all
three original System Disk boots. The disk then reached the ROM's common
stop before another Line-A call. The installed 286 passed the same authored
BlockMove callers and still stopped during dispatch 36 on the original disk.
[BlockMove trial](docs/development/system-disk-block-move-20261123.md).

The next 286 build reached dispatch 999 on that disk after adding signed
and unsigned 68000 word multiplication. It mounted the original disk,
resumed guest execution after BlockMove, and later stopped at guest PC
$000144. On the Mac, execution reached address zero and then entered
the Line-F exception handler. [Original-disk trials on both targets](docs/development/system-disk-dispatch-20261123.md).

On November 24, both targets copied the original disk's System filename
into low memory and then called address zero after reading the screen-size
vector at `$0810`. Two diagnostic Mac ROMs supplied a returning callback.
The disk then requested `HideCursor` in six cold boots.
[Screen-vector results and reference test disk](docs/development/system-disk-screen-vector-20261124.md).

On November 25 the Mac ROM and installed 286 passed the cursor nesting
and patch tests. With a returning diagnostic screen-size routine, the
original disk executed HideCursor and requested PBOpen on both targets.
On the Mac, the requested startup-screen filename was absent from the disk.
[Developer build and original-disk results](docs/development/system-disk-cursor-20261125.md).

On November 27 both targets returned file-not-found for an absent file
on a mounted MFS disk. With the test screen-size callback, the original
System Disk got past its startup-screen lookup and requested InitResources
on both machines. Those normal builds stopped at the screen-size call.
[Boot trials and developer builds](docs/development/system-disk-open-20261127.md).

On November 29 both diagnostics read the full 1,612-byte System resource
map from the supplied disk on three cold starts each. Returning a usable
file reference to the disk and implementing the normal screen-size call
were still open. [Results on both targets](docs/development/system-disk-resource-map-20261129.md).

On November 30 a 68k caller on each normal product opened a resource
fork and used the returned file reference to query its 32-bit length.
On the original disk, the diagnostic bound and queried the System
resource fork at InitResources. [Boot and file-reference evidence](docs/development/system-disk-fork-reference-20261130.md).

On December 1 the normal Mac ROM and installed 286 gained a returning
InitResources call for the first read-only System resource map. A 68k
caller can follow the map handle in guest memory and use the returned
file reference. [Boot trials and remaining limits](docs/development/system-disk-init-resources-20261201.md).

Published 2026-11-17: [ROM 0.4.0-alpha.1](https://github.com/segaboy/ClasSICK-0.97/releases/tag/rom-v0.4.0-alpha.1) and [native 286 PC Preview 0.2.0-alpha.1](https://github.com/segaboy/ClasSICK-0.97/releases/tag/pc-v0.2.0-alpha.1).
The paired experimental interactive-window release includes both targets,
corresponding source, checksums, screenshots, GIF and video. All 16 public
asset downloads match. [Publication receipt](releases/paired-native-preview-2-publication.json),
[qualification](docs/development/paired-release-20261117.md), and
[setup and limits](releases/TRYING-mac286-20261117.md). System remains unreleased;
human mouse feel and physical hardware remain unqualified.

Historical work checkpoint, 2026-11-16: the active pair is Mac68000 and native 286; x64
development is paused. [Latest continuation and cross-project evidence](docs/development/paired-preview-readiness-20261116.md)
records the current tested images, BootHush capability and remaining release
dependencies. At that checkpoint the paired release was still unqualified. Entries below retain
their dated historical scope.

2026-10-19 source-review continuation, SRC-0314/0315: owner clears narrow published mouse review; earlier hold resolved, declaration excluded. First pointer/input contract/inventory slice complete with Mac adapter gaps M1-M7; no code, tests, build or trial. Next recommended: bounded cursor composition contract. [Review](docs/development/mac-pointer-source-review.md). Older held checkpoints below are historical. Existing gates and released capabilities remain unchanged.

2026-10-19: release2 pointer/input engineering contract reviewed;68 cases unexecuted. PC GUI/device/human evidence separated;Mac motion source review held for owner disposition. No runtime/release change. [Review](docs/development/pointer-input-contract-review.md).

2026-10-19 next proposed paired release: moving original cursor and one draggable/click-responsive native window on Mac68000 and x86-64 PC. ROM0.4.0-alpha.1/PC0.2.0-alpha.1 provisional;planning only,no code/trial/release. [Goal](releases/paired-native-preview-2.md).

2026-10-19: [Mac ROM0.3.0-alpha.1](https://github.com/segaboy/ClasSICK-0.97/releases/tag/rom-v0.3.0-alpha.1) and [native PC0.1.0-alpha.1](https://github.com/segaboy/ClasSICK-0.97/releases/tag/pc-v0.1.0-alpha.1) published as paired experimental drawing previews. All eight public assets verified;System unreleased and known input/GUI/hardware limits remain. [Receipt](releases/paired-native-preview-1-publication.json).

2026-10-19: paired ROM0.3.0-alpha.1 / PC0.1.0-alpha.1 packages reviewed,37 checks pass,ready for owner approval only. PC human-capture/GUI limits remain;published versions unchanged. [Proposal](releases/paired-native-preview-1-approval.md).

2026-10-18: reviewed native Mac/PC boot screenshots now live in Git for research/web discovery: [image index](docs/evidence/screenshots/README.md). SPEC-0048 defines the next paired native rectangle-outline contract; implementation and44 proposed checks remain pending.

2026-10-16: The original native C drawing workload now calls the rectangle service directly on native68000 and x86 paths. PC boot/Windows viewer and a distinct native Mac ROM use real native results/pixels; the separate40-byte68k compatibility fixture remains. Independent pixel/failure/legacy tests, nine-profile2280 checks, dependency audits and native candidates pass. No new boot observation or release; PC mouse/event parity remains open.

[Native drawing evidence](docs/development/native-drawing-evidence.md).

2026-10-16 owner scope clarification: advance the native68000 Mac experience
and native x86 PC port together, with per-feature parity evidence. The PC
interpreter supports legacy68k applications; OS services execute natively.
[Current paired plan and gaps](docs/development/native-parity-plan.md).

2026-10-16: [ClasSICK ROM0.2.0-alpha.1](https://github.com/segaboy/ClasSICK-0.97/releases/tag/rom-v0.2.0-alpha.1) is published as an experimental prerelease. Loaded68k drawing calls, shared monochrome512x342 scene and original branding; exact Snow-observed ROM, matching original source, setup and checksums. System software remains unreleased.

[Release notes](releases/rom/0.2.0-alpha.1.md); [download/setup](releases/rom/TRYING-0.2.0-alpha.1.md).

2026-10-16: One portable monochrome product scene now serves the drawing ROM, native-PC bootstrap and hosted Windows viewer. Both boot paths use the same original 68k drawing fixture, with real result/phase/pixel state. The logical canvas is512x342; PC640x480 centers it at(64,69), with exact pixel parity and white margins. The owner-supplied monitor/C mark is approximated in original black/white geometry. All 2,217 local checks, 2,735 CI checks and native construction pass; new-candidate boots remain unobserved. [Evidence](docs/development/shared-product-scene-evidence.md).

2026-10-16: The original loaded 68k application paints a rectangle and erases its center through two selected drawing calls. One authorized Snow128K boot now shows APP/097, the hollow rectangle and six completed phases; the counter advances to 0001 with identical result-panel pixels at captured points. Automated input delivery remains unqualified; no human input credited. All 2,181 local and 2,691 CI checks passed. [Boot evidence](docs/development/drawing-app-boot-trial.md). Published alpha assets and existing gates are unchanged.

[Current milestones](docs/milestones.md) · [ROM and System release tracks](releases/README.md).
[ROM `0.1.0-alpha.1`](https://github.com/segaboy/ClasSICK-0.97/releases/tag/rom-v0.1.0-alpha.1)
is our first experimental prerelease; the System has no release yet.
[Snow setup and rebuilding](releases/rom/TRYING-0.1.0-alpha.1.md).

2026-10-15 redraw refinement: byte fills and counter-only updates preserve12 original frames exactly. 2127 local and2625 CI checks and original ROM twins pass. One freshly authorized Snow trial shows the complete result and counter updates without observed full-scene redraw; automated input delivery remains unqualified. [Evidence](docs/development/loaded-app-redraw-evidence.md). Earlier checkpoints retain dated results.

2026-10-15: The original resource/CODE loader now runs our twelve-byte 68k test application in the native boot ROM, captures D0=97 and its 0x5A5A5A5A write, and retires the image. One owner-authorized isolated Snow Macintosh 128K cold boot displays APP/097, the full pattern and six completed phases; an automated mouse event advances the kernel counter to 0001. All 2,118 final local and 2,614 CI checks pass. This is an integrated prototype, with general SPEC-0034, desktop/QuickDraw and both System 1/ROM interoperability targets still incomplete.

[Integrated boot evidence](docs/development/loaded-rom-app-evidence.md). Future emulator/VM/reference trials still require fresh owner go-ahead. Earlier checkpoints are dated history.

2026-10-15: SPEC-0034 X-1 / IMPL-0038 / TEST-0042 implements guarded single-instruction interpreter transactions. Actual opcode, extension, read, write, target, instruction and final-state checks precede staged RAM/frame publication. All A-lines refuse before either service route; strict24, bounded even A7 and S=1/T=0/I=7 apply. Existing unguarded APIs retain their semantics. X-2..X-5 and full owned-image execution remain unimplemented. No application/image/session entry, reset/boot integration, native application or VM/emulator/reference trial. All24 research originals/copies and source/UART/native/physical/full128K/parity/edition/B2/human gates and both untested System1/ROM goals remain.

[Evidence](docs/development/guarded-interpreter-evidence.md). All2055 final CTests, inherited object audits, guard-test compiler twins and GNU68000 closure checks pass. Both publication CI jobs pass on source `f2f0341`; complete local/CI guard manifests match after stack-frame-row sorting; own-ROM bytes are unchanged.
Next: X-2 guarded session policy, entry/token/RTS and stop binding. Earlier checkpoints are dated history.

2026-10-15: SPEC-0034 / ADR-0038 finalizes an unimplemented controlled-image execution contract. One generation-bound root, strict guarded accesses/commit, explicit image/inventory authority, balanced return, distinct guest-fault/quarantine states and quiescent retirement precede any execution. X-1 guarded interpreter transactions are the first dependency. Claude authors the first draft; Grok checks one boundary; Codex integrates and remains the sole repository writer. Two bounded CLI calls, no truncated reads. No code/fixtures/TEST/IMPL/build, application/emulator/VM/reference run, native app or boot change. All24 originals/copies, compiled/build/edition/project pointers and both untested System1/ROM boot goals remain.

[Contract and lead dispositions](docs/development/owned-image-execution-review.md). Next: bounded X-1 guarded interpreter
transactions before any session/image execution integration. Earlier checkpoints
retain their dated scope; compiled/verified pointers and prior tests stay unchanged.

2026-10-15: SPEC-0033 / IMPL-0037 / TEST-0041 implements original host-only eager CODE staging, exclusive locked handles, A5-world data population and explicit image retirement. A first allocator OOM retains PREPARED; a later ordinary OOM retains PARTIAL with explicit cleanup and no world writes. Unexpected faults retain exact effects and block further admission. No application execution, guest binding, reset/boot integration, native application or VM/emulator/reference trial. Historical/source/native/physical/full128K/parity/edition/B2 and human-review gates remain open; both required System1/ROM boot directions remain untested.

[Implementation evidence](docs/development/code-image-evidence.md). All2010 final local CTests, ten width/endian object audits and compiler twins pass;
GNU68000 sixteen audits/two complete links pass. Both publication CI jobs pass on source `99d4a02`;
the complete local/CI68000 image and prior own-ROM manifests match.
Next is the controlled execution bridge contract; no automatic application launch.
Earlier checkpoints are dated history.

2026-10-15: SPEC-0033 / ADR-0037 finalizes an original host-only eager CODE image loading/ownership/retirement contract, unimplemented. Selected bytes stage in caller-owned native storage; exclusive locked handles and loaded-table data have one owner. First allocation commits effects; ordinary later OOM retains PARTIAL for explicit cleanup, unexpected faults stay quarantined. Destination EXEC permissions and physical executable aliases refuse; execution needs a later admission bridge. Claude/Grok each read one frozen public contract/API packet and return six lead-reviewed findings, not tests or historical evidence. All24 originals/copies, compiled/interface/boot/assets/build/edition/project pointers and both untested System1/ROM boot goals remain. No implementation/fixture/TEST/IMPL/build, guest binding, app execution, native application or VM/emulator/reference run. Human provenance and source/UART/native/physical/full128K/parity/B2 gates persist; Git wiki queue only.

[Contract/review](docs/development/code-image-contract-review.md). Next propose the original bounded load/cleanup implementation;
actual execution still needs its own ownership/fetch/write/re-entry bridge.
Earlier checkpoint paragraphs are dated history.

2026-10-15: SPEC-0032 / IMPL-0036 / TEST-0040 implements the original read-only hosted CODE inspection/layout checker. It checks64 entries/16 segments, literal resource-start offsets, header/group/routine bounds and explicit candidate A5/stack arithmetic without loading or executing an application. All1911 final CTests pass across nine configurations, ten width/endian object audits and matching compiler twins. GNU68000 twelve module audits/two complete relocatable links pass; manifest1440, workspace1632, layout68 bytes are partial costs, not full128K proof. Claude/Grok provide bounded read-only findings; Codex retains implementation and decisions. All24 originals/copies and prior interface/assets/boot/UART and edition records are preserved. Both required System1/ROM boot directions remain untested. No guest binding, loader/reset/boot integration, native application or VM/emulator/reference run. Human provenance and historical/physical/parity/full128K/B2 gates remain open.

[Implementation evidence](docs/development/code-preflight-evidence.md). Both publication CI jobs pass on source `724a72d`;
the complete local/CI68000 manifest matches. Next propose the
executable-image ownership and launch/population contract; dynamic LoadSeg and
transitive entry lifetimes remain separate. Earlier checkpoints are dated history.

2026-10-14: SPEC-0032 / ADR-0036 finalizes data-only CODE launch preflight, unimplemented:64 entries/16 segments, literal resource-start offsets flagged historically unverified, conservative total32K segments, complete header/group/target bounds and explicit B/S/H_min world/stack arithmetic. Source warnings and snapshot applicability remain distinct from execution authority. Current full-zone stack refusal and CLOSED-only resource execution/reset gate remain; a later executable owner/continuation/population contract is required. Grok reads one frozen reviewed-public packet and returns five lead-reviewed findings, not executed tests. All24 originals/copies and compiled/interface/boot/assets/build/edition/current project pointers are preserved. Both System1/ROM boot directions remain required/unverified. No code, fixtures, TEST/IMPL/build, registry/guest binding, loader, native application or emulator/VM/reference run. Source/UART/native/128K/physical/parity/edition/B2/human gates remain; Git/HQ/wiki queue only.

[Contract/review](docs/development/code-preflight-contract-review.md). Earlier checkpoint paragraphs are dated history.

Owner requirement2026-10-14: [System1/ROM compatibility](docs/development/system1-rom-boot-requirements.md)
now explicitly requires both original target disks on our replacement ROM and
our replacement System1 on a supported original Apple ROM. Both remain untested;
independent firmware/system distribution and existing boot/source gates remain.

2026-10-14: SPEC-0031 / IMPL-0035 / TEST-0039 implements the original hosted resource-residency service: one immutable fork,16 locked application copies and32 distinct native lease tickets. Checked ownership, saturating IDs, source/epoch lifetime, explicit eviction/close and retained partial-fault masks precede any future CODE loader. All1803 initial local CTests pass across nine configurations;90 final affected checks pass with1713 unaffected retained, ten final width/endian object audits and matching compiler twins. GNU68000 twelve module audits/two complete relocatable links pass. Native service3314, request52, report246, ticket36 bytes; source bytes/resident extents and existing controls are additional costs, not full128K or cumulative-stack proof. Claude/Grok read one frozen public/original packet each and supply lead-reviewed findings, without execution or historical authority. All24 research originals/copies, prior interface/assets/boot/UART inputs and edition gates are preserved. No guest Resource Manager binding, loader/execution, native application or VM/emulator/reference trial. Human provenance review and historical/physical/parity/full128K/B2 gates remain open.

[Implementation evidence](docs/development/resource-residency-evidence.md). Both publication CI jobs pass on compiled source `b94e2ff`;
the complete local/CI68000 manifest matches.
Next propose a bounded CODE-only launch/segment contract using these foundations;
dynamic LoadSeg and transitive executable-resource ownership remain separate.
Earlier checkpoint paragraphs are dated history.

2026-10-14: [SPEC-0031](docs/specifications/SPEC-0031-hosted-resource-residency.md)
/ ADR-0035 finalizes a hosted Resource Manager residency foundation: one immutable
source,16 locked application copies,32 explicit tickets, release/eviction/close
lifetimes, actual partial-fault diagnostics and FUTURE/REFUSE composition with
heap cleanup. [Lead review](docs/development/resource-residency-contract-review.md)
records bounded Claude/Grok findings and final dispositions. Contract only,
unimplemented; no new tests/fixtures/code/bindings/build or execution. All24
research originals/copies and prior verified inputs are preserved. Next propose
its original hosted implementation before CODE loading. Existing historical,
native/VM/UART/physical/128K/edition/B2/human-review gates remain separate.
Earlier checkpoint text below is dated history.

2026-10-14: SPEC-0030 v2 / IMPL-0034 / TEST-0038 implements the bounded hosted
application-heap lifecycle. Application allocations retire, persistent system
state and admitted resident scrap survive, single-use plans revalidate, epochs
saturate and partial faults retain diagnostics and block coordinated entry.
[Evidence](docs/development/heap-lifecycle-evidence.md) records1713 initial local
checks,99 final affected checks with1614 unaffected retained, ten object audits,
compiler twins and standalone68000 closure/storage. Both publication CI jobs pass on corrected source `89e3bbb`;
complete local/CI68000 manifests match, and prior ROM/media build identities are preserved.
Claude/Grok provide bounded read-only reviews; Codex retains decisions. All24
untracked research originals/copies and prior boot/interface/assets inputs are
preserved. No guest reset/loader/boot binding, new VM/reference trial or native
application. Next is Resource Manager service/lifetime design before CODE loading.
Historical/full128K/physical/edition/B2 and human review gates remain separate.
Earlier checkpoint text below is dated history.

2026-10-14: [supervised Claude/Grok work](docs/development/agent-orchestration.md)
now has a successful Claude read-only qualification and standing owner-approved
scope. SPEC-0030 v2 clarifies teardown/state transitions and remains unimplemented;
no compiled build/edition/historical status advances from this review.

2026-10-14: the [hosted heap-lifecycle contract](docs/specifications/SPEC-0030-hosted-heap-lifecycle.md)
is finalized as engineering design and remains unimplemented. The latest implemented
runtime boundary is SPEC-0029's typed Toolbox dispatcher. [Current status](docs/status.md)
and [contract review](docs/development/heap-lifecycle-contract-review.md) distinguish
design, executed evidence and outstanding gates. Earlier dated summaries below
are retained history, not the current next-step recommendation.

ClasSICK 0.97 is a new, independently implemented, portable operating environment
whose first compatibility target is the January 1984 Macintosh System 1.0
environment, identified in the project brief as System 0.97 internally.

The OS will run natively on each supported architecture. A contained Motorola
68000 execution engine may translate **legacy application instructions** on
non-68000 hosts; it will call the same independently implemented System 1 APIs.

This project is not a redistribution of Macintosh System Software, a patched
Apple system, a reconstruction of Apple's source, or a whole-Macintosh emulator.
It contains no Apple executable code or ROM code. Original graphical resources
will be replaced by independently created assets. Macintosh 128K hardware is a
planned target, not the definition of the portable OS.

## Current state

2026-10-12: the [bounded Memory Manager](docs/development/memory-manager-evidence.md)
implements eleven pointer/handle allocation, size, resize, lock and copy services.
The full chain passes 1,245 local checks and both CI jobs; the complete 68000
manager manifest matches local exactly. Its original 32-object table, fixed
zones and separate register adapter are a scoped engineering profile. Guest
trap binding, explicit data-address normalization and application loading remain
next. Existing boot-image fingerprints are unchanged, with no new native launch.
The owner's
[68k-first runtime plan](docs/development/m68k-runtime-plan.md) keeps x86
application work gated until his explicit confirmation of a complete 68k
experience. Own native OS/core/tool verification remains permitted.

The following paragraphs retain their dated earlier checkpoints.

The SPEC-0016 image now passes the measured self-test/controller and bit-20 memory
qualification on an isolated VirtualBox EFI64 machine. Three headless cold starts
and a separate live keyboard run complete the native 60-second sequence; the
owner confirmed Space scene changes. [Qualification trial](docs/development/qualification-vm-evidence.md)
records the exact candidate, timings, owned-stack observations and limitations.
Formal B2 remains partial on its unchanged firmware-image-hash requirement.
No full OS edition or historical compatibility is certified.
Real Macintosh/mini vMac with independent replacement startup remains required.

The component summaries below describe their named historical checkpoints;
the VM snapshot supersedes earlier statements that nothing had executed natively.

Project bootstrap began on **2026-10-07**. The first subsystem now implements
[SPEC-0001 bounded graphics surfaces](docs/specifications/SPEC-0001-surfaces.md):
caller-owned 1bpp MSB-first and RGBA8 storage, clear, clipped rectangle fill and
stable validation errors. Independent headless tests pass on Windows x64 and x86,
including validated ASan/UBSan on x64 and freestanding import checks.
This verifies our generic contract; no OS boot or Macintosh compatibility is proven.

[SPEC-0002 Windows presentation](docs/specifications/SPEC-0002-windows-presentation.md)
adds a native color/monochrome viewer with original geometric scenes. Space changes
views; resizing uses sharp integer scaling. See
[build, run and review instructions](docs/development/windows.md). The remaining
hosted-core acceptance gate is recorded in the [B1 audit](docs/development/hosted-start-audit.md).
Bounded [SPEC-0003 arenas](docs/specifications/SPEC-0003-arenas.md) now reserve all
viewer buffers from one host-owned region; independent boundary/ownership tests
and the full sixteen-check Windows matrix pass. See [arena results](provenance/records/TEST-0006-arenas.md).

[SPEC-0004 keyboard events](docs/specifications/SPEC-0004-input.md) now routes
Space/Escape press, release and repeat through one bounded portable queue.
Synthetic and Windows-message input share the viewer consumer. The current
24-check matrix passes; [input results](provenance/records/TEST-0007-input.md)
remain generic contract evidence, with full-input/native-driver work open.

[SPEC-0005 portable time](docs/specifications/SPEC-0005-clock.md) now supplies
checked elapsed-time arithmetic, monotonic observations and a controllable clock.
The Windows provider and original viewer's timed strip pass the full 34-check
matrix. See [clock results](provenance/records/TEST-0008-clocks.md). The owner's installed
VirtualBox is recorded as a future native-PC test option.

The x64 [debugger workflow](docs/development/debugging.md) is now exercised:
source breakpoints, typed core/viewer state, stepping, call stacks and clean resume.
The viewer accepts parsed launch arguments, including a debugger's trailing space.
Six scripted x64 sessions and three invalid-argument rejections pass; all 34 core/
adapter checks still pass. A 32-bit WOW64 debugger trial failed and is outside this
verified workflow. Native boot work remains open.

**B1/M0.1 hosted start now passes (2026-10-08).** The combined startup, input,
timing and clean shutdown test passes, and the owner completed a separate live
keyboard session. All 36 checks in five configurations and the x64 debugger replay
pass locally and in [Windows CI](https://github.com/segaboy/ClasSICK-0.97/actions/runs/37726362180).
This verifies a Windows development start; Mac/PC OS boot and
historical compatibility remain future work. See the [audit and repeat instructions](docs/development/hosted-start-audit.md).

The owner reaffirmed real Macintosh booting and mini vMac validation. Those native
images must use independently implemented OS/replacement firmware code. Emulator
startup support, physical boot and exact historical 0.97 identity remain unverified.

The [current-core link and second-compiler checkpoint](docs/development/core-link-evidence.md)
now passes locally and in [Windows CI](https://github.com/segaboy/ClasSICK-0.97/actions/runs/37774811569).
Clang/LLD and GCC/GNU ld link all four core modules without
standard startup or runtime libraries at two widths and optimizations. Eight
configuration pairs match; unresolved-helper and image rejection controls pass.
The full Clang matrix has 37 checks per configuration; GCC passes 22 portable-core
checks per configuration. These unloaded link fixtures precede native boot work.

The founding Windows setup has been exercised with built-in PowerShell. Two fresh
native Windows probe builds passed CTest and produced identical executable hashes.
See [verification evidence](docs/development/bootstrap-evidence.md) and
[current project status](docs/status.md).

[SPEC-0006 preboot contracts](docs/specifications/SPEC-0006-uefi-handoff.md) now
validate bounded framebuffer/map data and reserved allocations, with a finite
exit-outcome model. Independent hosted tests pass; the current matrix has 43
checks per Clang configuration and 28 per scoped GCC configuration locally and
in [Windows CI](https://github.com/segaboy/ClasSICK-0.97/actions/runs/37780598062).
Twenty-three named local/remote hashes match. See
[results and repeat instructions](docs/development/uefi-contract-evidence.md).
The [native-PC profile](docs/development/native-pc-profile.md) defines proposed
loader/device ownership. Exact firmware eligibility remains unresolved; actual
UEFI calls, native entry, drivers and boot still require implementation and evidence.

Every completed version requires original-hardware, native-PC without Linux, and
Linux-PC editions. Original/native-PC editions target the same behavior; Linux
extensions require explicit versioned divergence. All three boot gates are pending.

The historical internal-version claim above is a founding scope statement;
edition-specific primary evidence and reference behavior remain research tasks.

## Start here

Latest checkpoint: [SPEC-0014 boot media](docs/specifications/SPEC-0014-boot-media.md)
and [evidence](docs/development/boot-media-evidence.md). The audited loader is
packaged in an original, reproducible GPT disk image with a FAT32 EFI System
Partition, checked by two independent readers. Previous: [SPEC-0013 UART
diagnostics](docs/specifications/SPEC-0013-uart-diagnostics.md). No native OS boot
has occurred. VirtualBox EFI is cleared only as a black-box test platform
([decision](docs/development/firmware-eligibility.md)); a first VM trial needs the
owner's go-ahead, then machine qualification and B2.

- [Clean-room policy](docs/clean-room/POLICY.md)
- [Contribution rules](CONTRIBUTING.md)
- [Provenance rules](provenance/README.md)
- [Project charter and success criteria](docs/charter.md)
- [Architecture and subsystem boundaries](docs/architecture/overview.md)
- [Windows setup and build](docs/development/windows.md)
- [Milestones and first implementation](docs/roadmap.md)
- [Native boot gates and dependency graph](docs/architecture/boot.md)
- [Architecture decisions](docs/adr/README.md)
- [Research questions](docs/research/questions.md)
- [Testing and compatibility](docs/testing/methodology.md)
- [Approved license and option comparison](docs/development/licensing.md)
- [Founding assignment coverage](docs/bootstrap-assignment.md)

Public source repository:
[segaboy/ClasSICK-0.97](https://github.com/segaboy/ClasSICK-0.97).

## Licensing

ClasSICK 0.97 is licensed under the **GNU General Public License, version 3 or,
at your option, any later version** (`GPL-3.0-or-later`). The owner approved this
choice on 2026-10-07 for the project's own code, documentation, and assets.
See [LICENSE](LICENSE), [copyright and scope](COPYRIGHT.md), and
[contribution terms](CONTRIBUTING.md). Third-party tools retain their own terms.
All public contributions and discussions must follow the clean-room policy.

ClasSICK 0.97 is an independent project and is not affiliated with Apple.
