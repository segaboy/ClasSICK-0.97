<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# Owner-selected System Disk boot milestone - 2026-11-17

2026-11-19 scope clarification: the [original ROM parity audit](original-rom-parity-20261119.md)
defines the ROM/installed-286 responsibilities and the four-disk acceptance
corpus. This receipt retains the earlier selected-System-Disk evidence. Broader
ROM coverage and other-disk results must not be inferred from those probes.

## December 14 Windows qualification

The [latest trials](system-disk-insert-menu-20261214.md) reached AddResMenu
on the Mac after five insertions. The bar remained empty on screen.
The 286 refused Launch. Neither target completed boot.

The [application detach trials](system-disk-application-detach-20261214.md)
reached InsertMenu on the Mac with ResErr zero. The installed 286 still
refused Launch. Neither completed startup.

After [GetMenu](system-disk-get-menu-20261214.md), the Mac requested
DetachResource with an application map open. The 286 refused Launch.

After [InitMenus](system-disk-init-menus-20261214.md), the Mac requested
menu 1. The guest display at the stop matched the original empty desktop
and bar. The installed 286 still refused Launch. Neither completed boot.

After [TENew](system-disk-te-new-20261214.md), the Mac reached InitMenus
three times. The installed 286 still refused Launch. Neither completed boot.

The earlier [CharWidth receipt](system-disk-charwidth-20261214.md) records three
selected-disk trials per target. The Mac returned from CharWidth and
asked for `$A9D2`. The installed 286 refused Launch. Neither completed boot.

## December 2 original-disk results

The normal Mac ROM and installed 286 now supply the screen dimensions.
On three unassisted cold starts each, the supplied disk computed the
correct row length, resumed after InitResources and stopped at SetApplBase.
[Boot trials and remaining uncertainty](system-disk-screen-size-20261202.md).

## December 1 original-disk results

The normal products now implement the first read-only System map and
the Pascal result of InitResources. The [paired startup trials](system-disk-init-resources-20261201.md)
track what happens when control returns to the supplied disk.

## November 30 original-disk results

Both diagnostics bound the System fork to a file reference and used it
to resolve its 127,488-byte length. The normal products also returned
usable references to authored 68k callers. [Boots and outstanding work](system-disk-fork-reference-20261130.md).

## November 29 original-disk results

At the original disk's InitResources call, the returning diagnostics
loaded the entire 1,612-byte System resource map on both machines.
The normal builds still stop earlier in startup. [Qualification and
remaining guest-visible work](system-disk-resource-map-20261129.md).

## November 28 original-disk results

The mounted-file lookup now reads each visited catalog sector once.
The startup-screen lookup used 43.1% fewer modeled cycles on the Mac and
30.1% fewer on the installed 286. Both returning diagnostics still
reached InitResources. [Measurements and screen-size caller evidence](system-disk-directory-20261128.md).

## November 27 original-disk results

PBOpen can now return a disk-backed file-not-found result on the Mac and
installed 286. With a returning screen-size callback, both targets got
past the startup-screen lookup and reached InitResources on the supplied
disk. A normal boot still needs the screen-size routine. Opening an
existing file, loading the System resource map and launching Finder
remain open. [Build and boot evidence](system-disk-open-20261127.md).

## November 25 original-disk results

The normal Mac ROM and installed 286 now implement cursor nesting and
the replaceable HideCursor and ShowCursor handlers during startup. With
a returning test routine at the screen-size vector, the original disk hid
the cursor and then requested PBOpen on both targets. The Mac asked for the
startup-screen filename, which is absent from the supplied disk. The
normal builds still stop before this point at the screen-size callback.
[Paired build and original-disk measurements](system-disk-cursor-20261125.md).

## November 24 original-disk results

The 68k ROM and the installed 286 both copied the disk's System filename
to `SysResName`, read the screen-size vector, and called address zero. On
the Mac, changing just the vector redirected the call to each supplied target.
With a returning test routine the disk next requested `HideCursor`. The
original screen routine's return convention and the first System-file open
remain to be established. [Evidence and authored test floppy](system-disk-screen-vector-20261124.md).

## November 23 original-disk results

The installed 286 now gets through the disk's BlockMove and reaches 999
guest dispatches. On the Mac, BootHush identified the path from BlockMove's
return through address zero to the Line-F exception.
[Word-multiply build and cold trials](system-disk-dispatch-20261123.md).

The Mac returned from BlockMove and executed five more instructions in the
disk's boot sectors than the November 22 build. The installed 286 passed the
authored BlockMove callers and reached dispatch 36 on the original disk.
[Cold trials and remaining boot boundaries](system-disk-block-move-20261123.md).

## November 22 original-disk results

The real disk mounts on the Mac ROM and then requests BlockMove.
The installed 286 reaches its 36th dispatch. [Cold trials](system-disk-boot-drive-20261122.md).

## November 21 disk-startup results

The Mac completed 906 instructions in the supplied disk's boot sectors after
the ROM successfully allocated memory with NewPtr. Three cold diagnostic boots
identified PBMountVol as the next missing service. On the installed 286 the
allocator passed its guest-code tests. Execution of the supplied disk still
stops during the third interpreter dispatch. [Paired trial and build identities](startup-allocation-boundary-20261121.md).

## November 20 disk-startup results

Three cold runs identified **NewPtr** as the first ROM service requested by
the supplied System Disk. A separately qualified diagnostic selected the
published service name. The standalone Mac ROM handles GetTrapAddress and
SetTrapAddress, but the disk still stops on its first allocation request.
Two additional 286 decoder builds passed their generated controls; the
diagnostic still reports an unsupported instruction at $808E after two
completed steps. [Service identification](startup-service-labels-20261120.md)
and [paired disk trials](startup-service-boundary-20261120.md).

## Current checkpoint - 2026-11-19

Two cold trials on each target executed startup code from the supplied
System Disk. Both entered RAM at $8002 and completed a step to $808A.
On the Mac, BootHush observed **38 completed steps** in the loaded sectors
and reached the replacement ROM's Line-A handler at $400B24. In the
earlier model a read at $03FFF0 stopped execution on the eighth step.
Apple documents the 128 KiB RAM mirrors. Correcting the mapping advanced the
same ROM and disk to service dispatch. The installed 286 completed two
steps and its decoder stopped at $808E. The [paired rerun](boot-handoff-ram-alias-20261119.md)
records both observations and eight generated controls. The [initial receipt](boot-handoff-20261119.md)
records the experimental register and stack state. The [pointer profile](../specifications/SPEC-0137-startup-globals.md)
initializes four low-memory values on each target.

The [standalone developer ROM and 286 installer](disk-startup-build-20261119.md)
now boot from a separate data floppy using target-owned entry points. Three
[cold starts on the supplied disk](installed-disk-startup-20261119.md)
reproduced the same boundary on these artifacts. The 64 KiB ROM completed 38
disk steps and reached its vector 10 entry at $4004CE. After a normal
installation, the 286 entered its dispatcher three times and halted with
POST D2 during the third call. Only the diagnostic build above reports the
guest PC at refusal. The standalone builds exclude the demo scene, test
programs, diagnostic stop counters and synthetic return marker.

In a separate [segment load](streamed-segment-load-20261119.md), both native
targets copied the selected Shell's 3,140-byte first segment into guest RAM.
The resolved entry was 254 bytes into the body. Generated workloads exercised
the callable path with two distinct disk-supplied return values. Execution of
the supplied Finder remains open. The [file I/O trials](file-io-20261119.md)
verified a fragmented overwrite and cold reread through guest parameter blocks.
A separate [banked 286 trap trial](banked-patch-dispatch-20261119.md) executed
guest-installed OS handlers. Integrating those services into the installed
startup path and bringing up System and Finder remain release gates.

Tilt built and ran its moving side tilt on the same BootHush build. Across
six combat cases, both players could cover ground during the attack and land
a hit missed by the earlier ROM. All twelve framebuffer series and keyboard
witnesses matched the prior emulator. Repeating the 384 captures after the
RAM correction also reproduced the guest states and final GIF.
[Tilt evidence](https://github.com/segaboy/Not-Super-Tilt-Bro/blob/11f5d6d8e8d7711b1a59ae70deb2130f59c14fed/docs/side-dash-evidence.md).

## Earlier November 19 checks

The [installed 286 reader](installed-startup-20261119.md) opens both resource
maps from the separate supplied disk. Both native targets validate its Shell
jump-table metadata under the explicit [post-header offset profile](code-stream-20261119.md).
The [existing-fork writer](mfs-write-20261119.md) persists bounded changes on
generated media. A [native 286 trap test](banked-settrap-service-20261119.md)
installs, retrieves and calls a project-authored guest routine. The native Mac
and installed 286 also [execute a generated two-sector program](boot-block-image-20261119.md)
from a separate floppy and return the value encoded on that disk. The remaining
startup work includes the original boot calling convention, RAM initialization,
trap dispatch and actual disk-based System/Finder execution.

BootHush cc182c2 supports an explicit hard-disk start with separate floppy
media and a one-shot Mac checksum error. The [native Macintosh startup reader](startup-checksum-retry-20261119.md)
recovers from a single corrupt checksum and reports a persistent error after
one retry. Tilt's two-player fast-fall trials
ran on this build and the prior build. All 1,376 sampled checkpoints agreed.
The observation supports the repeatability of the emulator's keyboard and
framebuffer tests. [Tilt verification](https://github.com/segaboy/Not-Super-Tilt-Bro/blob/03504bb2f2b1a9aa49c5e3c26a6402b1672d6dbf/docs/fast-fall-evidence.md).

## Previous checkpoint - 2026-11-18

The exact private image is identified and read through both native providers.
[Identity and metadata](selected-disk-survey-20261118.md),
[Mac IWM provider](mac-floppy-provider-20261118.md),
[MFS volume service](mfs-volume-20261118.md), and
[complete fork-read integration](mfs-media-20261118.md) contain the scoped
evidence. Both lanes read all10 files/20 forks/284392 logical bytes with matching
digests and repeatable state. The original image is unchanged. Its January1984
release identity remains unverified; the filename is not version evidence.

Implementation-order items1-3 now have their stated bounded read-only service
coverage. [Streamed resources](resource-transport-20261118.md) and
[selected-media preflight](resource-media-20261118.md) additionally validate all
eight nonempty resource forks:75 type records and273 references on both targets.
[Boot-header metadata](mac-boot-header-20261118.md) agrees across both providers.
The native286 banked interpreter executes original128KiB workloads through the
same decoder, with atomic refusal and retained flat-runtime regression coverage.
These component results do not initialize the selected System or Finder.

[Startup-file selection](startup-files-20261118.md) now resolves both names from
the selected header and opens their resource sources on both native targets;
39type records/144references and post-return source checks agree. Original
[Mac sector writes](mac-floppy-write-20261118.md) and
[286 sector writes](pc286-floppy-write-20261118.md) pass explicit-copy export and
fresh read-only restart checks. These writes use original fixtures, not the
selected medium, and do not yet implement file-level mutations.

Boot handoff/initial state, bank-aware runtime services, required ROM services,
filesystem write operations and full-use acceptance remain unfinished. Historical API
completeness and physical timing are separate from the current model results.
No System/Finder startup or desktop is credited. The audit and older checkpoints
below retain their dated state and are superseded only for these exact claims.

## Direction and exact target

SRC-0612 records the owner's new priority: make the selected Macintosh System
Disk boot against ClasSICK on both the original Macintosh and the 286. This
follows the published paired interactive-window preview; published releases and
their qualification remain immutable.

The owner further clarifies that executing and fully using this boot disk is the
end-to-end target for a complete Mac ROM and a standalone 286 system capable of
executing 68k code. Reaching the first desktop frame is only an intermediate
checkpoint. Disk-resident startup, System, Finder, applications and accessories
are part of the intended 286 compatibility workload, not just an embedded demo.

The owner identifies a disk from their collection and confirms it is a local
image. Its path, byte length, hash, container format, locale and exact version
have not yet been supplied or verified. The discussion identifies the January
1984 System Disk as the intended candidate, not as an established identity of
this file. Do not substitute another download or infer identity from a filename.

The new direction authorizes bounded, read-only BootHush interoperability trials
of that owner-selected image once its exact location and identity are recorded.
It supersedes older statements that this goal is documentation-only or that a
fresh owner go-ahead is needed for every such retry. The disk remains a private
black-box runtime input; no Apple implementation becomes a development source,
distributed dependency or public fixture. No Apple ROM is required for this lane.

## Acceptance

| Lane | Required result | Current state |
| --- | --- | --- |
| Mac128K in BootHush | Cold start with independently built ClasSICK ROM and the exact selected disk reaches the disk's usable desktop and completes the full-use workload below. | Selected-disk read/resource/header probes pass; integrated System/Finder startup and full use remain unverified. |
| Native 286 in BootHush | Native 286 ClasSICK provides the required ROM/OS services and a defined legacy-code/media bridge for the same disk payload; the same full-use workload completes without a host OS dependency inside the guest. | Native selected-disk reads and original banked execution probes pass; installed full runtime, broad services and System/Finder startup remain incomplete. |
| Original physical Macintosh | The independently built replacement ROM and selected disk repeat the Mac acceptance workload on identified original hardware. | Required, unverified; emulator success does not close this row. |
| Physical 286 | An identified native 286 machine repeats the selected workload using a declared media-transfer method. | Unverified; no claim from emulator behavior. |

The desktop must come from successful disk-system startup, not the built-in
ClasSICK scene or a substituted original fixture. Log each stage reached and the
first unresolved dependency; a mounted image, motor command, successful sector
read, screenshot or absence of an immediate fault is not a boot pass.

For each executable lane, record three bounded cold starts with pinned source,
ROM/native image, disk and BootHush identities; retain failures and repeatability.
Verify that the original input hash is unchanged. Start with read-only boot
triage; use an explicit private disposable copy/overlay for write tests and
verify persistence from a newly started guest. Keep original-fixture no-disk,
truncated-media and injected-read-failure controls separate from reference runs.
Capture useful private frames/video when a visual startup milestone is reached;
reference pixels do not enter the public evidence gallery automatically.

## Full-use workload

Inventory the exact disk's available user-facing functions after admission and
track each as passed, failed, blocked or not present. Acceptance includes:

- Complete startup into Finder and sustained usable keyboard/mouse interaction.
- Browse the volume and open files; launch, use and close every application and
  desk accessory actually supplied on the selected disk, returning to Finder.
- Exercise their menus, dialogs, text entry, rendering and applicable clipboard,
  font, sound and settings functions using an explicit repeatable checklist.
- Create/save, reopen, rename, copy and delete original test files on disposable
  writable media; verify the saved state after a cold restart and retain the
  pristine input's unchanged identity. Eject/reinsert and storage-error handling
  are tracked where applicable.
- Match the substantive workload on Mac and native 286 and record unsupported
  operations explicitly. Peripheral-dependent operations need an actual provider
  or a named outstanding limitation; they are not silently counted as passed.

A full pass establishes compatibility with this exact disk and workload. ROM
services, CPU instructions and exception behavior that the disk does not exercise
still need independent coverage before an unrestricted complete-ROM or complete-
68000-runtime claim. Keep an interface/instruction coverage inventory alongside
the end-to-end result; successful startup alone is insufficient.

## Audit of the current implementation

Audit baseline: ClasSICK 0.97 dc6d823ae12e7aaa6c99b782c4724d2aef7721c8;
BootHush f7aa60b683de85b571ca01ce45966ca61f43f1c2. These are source observations,
not historical behavior or newly executed tests.

- Mac startup enters an original built-in demonstration. The separate loaded-app
  profile uses an embedded original resource fixture, not disk contents.
- The tracked MFS implementation area contains only a README. A Mac floppy
  driver, block-device layer, MFS mount, historical File Manager and System Disk
  startup coordinator are not implemented. The reviewed MFS intake retains an
  unresolved allocation-map packing question.
- The published 286 bootloader loads a fixed CHS native preview payload and checks
  its CRC. It has no filesystem. Its source list does not link the interpreter,
  Memory Manager, resource or CODE loader modules into that preview.
- Existing 68000 execution is a selected-instruction, constrained application
  profile. General System startup, callbacks, patches, interrupts and dynamic
  loading are not established; production segmented guest-memory integration on
  the 286 remains incomplete.
- BootHush already models a read-only single-sided 400 KiB Mac floppy with raw
  and validated DC42 containers. Its independent test fixture reads and executes
  a generated sector. These tests do not establish this System Disk's behavior.
- BootHush's PC floppy is a 1.2 MB PC geometry, not a Macintosh GCR drive. The 286
  needs an explicit media provider; padding a Mac disk is not boot compatibility.

## Implementation order

1. Establish private input identity and add side-effect-free Mac floppy state
   diagnostics, using existing independently generated sector-loader tests.
2. Implement a checked shared logical-block interface and original providers,
   with native 68000/C16 tests, failures and bounded staging across segments.
3. Complete eligible MFS format contracts and implement volume, directory and
   fork traversal; connect Mac floppy and an explicit PC media provider.
4. Define boot-block handoff, initial memory state, ROM entry/trap services and
   System/resource loading from published interfaces and authorized observations.
5. Integrate the 286 legacy execution/service bridge and missing instructions,
   preserving native kernel/device/manager work and measured memory budgets.
6. Add private writable-media/overlay support where needed for the full-use
   workload, preserving the original disk, and verify save/restart persistence.
7. Run the exact disk workload, fix the first evidenced failure and repeat until
   both emulator lanes satisfy the acceptance criteria; validate hardware separately.

A 68000 ROM binary cannot execute natively on a 286. The 286 lane therefore needs
an explicit boundary for disk-resident 68000 startup/System/Finder code and native
ClasSICK services. The new compatibility goal includes that execution need, but
this receipt does not silently replace the native 286 product with whole-machine
Mac emulation. Exact entry, service routing and ownership need a reviewed contract
before that bridge is implemented. The owner's full-use clarification includes
execution of disk-resident 68k system code within this compatibility boundary.
Running an identical ROM binary under an
interpreter, if added as a diagnostic lane, must be labeled separately.

## Scope and remaining work

The reverse requirement (our System disk on a supported original Apple ROM)
remains required but is not the immediate selected-disk milestone. x64 stays
paused. BootHush work is prioritized by the above dependencies; Not Super Tilt Bro
continues as a supporting source of independently reviewed hardware/input evidence.
Game-derived code/assets are not automatically eligible for ClasSICK.

No selected-disk boot, physical test or compatibility success is claimed here.
Only reviewed public/original project files were used for the audits. Two bounded
Codex agents examined the emulator and 286 dependencies; private HQ, protected
media/code and held UART bodies were excluded. The lead owns the milestone and
integration decisions. Exact diagnostic verification is appended when completed.

## First BootHush diagnostic increment

Latest 2026-12-11: both normal developer targets pass the selected disk's
ignored SetApplBase request in three unassisted cold starts per target.
GetResource is the next unimplemented service; Finder/full boot and persistence
remain open. [Current receipt](system-disk-set-appl-base-20261211.md).

Developer-build update, 2026-12-11: a disk-backed GetResource passes authored
cases and the selected disk's first request on both targets under a Linux
BootHush (not the pinned toolchains). The next unimplemented service is
InitFonts. [Receipt](system-disk-get-resource-20261211.md).

Developer-build update, 2026-12-12: InitFonts loads the system font resource from
the mounted disk and returns on both targets under a Linux BootHush (not the
pinned toolchains). SysError followed it (see below).
[Receipt](system-disk-init-fonts-20261212.md).

Developer-build update, 2026-12-12: the startup SysError greeting is accepted
(not drawn) on both targets; the next request on the selected disk is a data-fork
Open of the System file, which is not yet implemented.
[Receipt](system-disk-sys-error-20261212.md).

Developer-build update, 2026-12-12: a read-only data-fork Open and its Close are
serviced on both targets (the selected disk's Open of the System file returns, and
so does the Close); the next request is a NewHandle with the system-heap and clear
flags, which is not yet implemented.
[Receipt](system-disk-data-fork-20261212.md).

Developer-build update, 2026-12-12: NewHandle allocates from the startup heap on
both targets (the selected disk's system-heap, cleared request returns); the next
request is InitApplZone, which is not yet implemented.
[Receipt](system-disk-new-handle-20261212.md).

Developer-build update, 2026-12-12: InitApplZone resets the application zone on both
targets (the selected disk's request after NewHandle returns); the next request, A04F,
is not yet implemented, and the 286 payload has 92 bytes of headroom.
[Receipt](system-disk-init-appl-zone-20261212.md).

Developer-build update, 2026-12-12: the 286 installer's payload ceiling is raised from
43,008 to 51,712 bytes ([receipt](pc286-installer-headroom-20261212.md)), and A04F is accepted
with no effect on both targets as a labelled scope boundary (no usable source documents it);
the selected disk's next request is ReleaseResource (A9A3), which is not yet implemented.
[Receipt](system-disk-rdrvr-install-20261212.md).

Developer-build update, 2026-12-12: ReleaseResource (A9A3) is implemented on both targets
(the master pointer behind a resource handle is set to NIL; the startup allocator cannot
free, so the memory is leaked); the selected disk's next request is GetResource of an `INIT`
resource, then DetachResource (A992), which is not yet implemented. The 286 near segment has
5,237 bytes left. [Receipt](system-disk-release-resource-20261212.md).

Developer-build update, 2026-12-12: DetachResource (A992) is implemented on both targets (the
resource map's handle field is set to NIL; the block and master pointer stay). The selected disk
requests `INIT` IDs 0 to 31, detaching IDs 0 to 2, and then asks for CompactMem on the system heap
(A44C), which is implemented in the next update. The 286 near segment had 4,975 bytes left.
[Receipt](system-disk-detach-resource-20261212.md).

Developer-build update, 2026-12-12: CompactMem (A04C, A44C) is implemented on both targets (the
startup allocator never frees, so nothing moves and the result is the room left in the zone).
The selected disk then asks for BlockMove twice (already served) and for GetFileInfo (A00C),
which followed (below). The 286 near segment had 4,573 bytes left.
[Receipt](system-disk-compact-mem-20261212.md).

Developer-build update, 2026-12-12: GetFileInfo by name (A00C) is implemented on both targets. The
selected disk's own request, for the file named "Finder", is answered with noErr, and the disk then asks
for `_Launch` (A9F2), which is not implemented and needs the Segment Loader. The 286 near segment has
3,923 bytes left. [Receipt](system-disk-get-file-info-20261212.md).

Developer-build update, 2026-12-12: the platform-independent layout rules of the Segment Loader (segment 0,
the A5 world, segment headers and jump table entry states) exist as a tested shared core that no target
serves or links yet, so nothing in the boot changed. [Receipt](segment-loader-core-20261212.md).

Developer-build update, 2026-12-13: `_Launch` (A9F2) and `_FlushEvents` (A032) are implemented on the
Mac. The selected disk's Finder starts: its fork is opened as a second resource file, its A5 world and
segment 1 are built (routine offsets count from after the four-byte segment header, decision L9, which
supersedes SPEC-0032 LK-3), and its preload resources load. Its first request, `_FlushEvents`, returns and
its next request is `_InitGraf` (A86E), which the profile does not serve; the Mac stops there. The 286
is unchanged and has about 3,857 bytes left. Nothing has booted. [Receipt](system-disk-launch-20261213.md).

Developer-build update, 2026-12-13 (later): `_LoadSeg` (A9F0) is implemented on the Mac, so a launched
application can call routines in its other segments. The selected disk's request order is unchanged; its
Finder has not reached a segment call. [Receipt](system-disk-launch-20261213.md).

Developer-build update, 2026-12-13 (later still): `_InitGraf` (A86E) is implemented on the Mac with original placeholder
patterns and cursor (SPEC-0172 Q1), and the Finder's second `_InitFonts` is served with the application's map on top of
the System map (SPEC-0173). The selected disk's Finder now reaches `_InitWindows` (A912), which is not served. Nothing has
booted. [Receipt](system-disk-init-graf-20261213.md).

Developer-build update, 2026-12-13 (latest): `_InitWindows` (A912), `_MoreMasters` (A036), `_ZeroScrap` (A9FC) and `_InfoScrap` (A9F9) are
implemented on the Mac with an original placeholder desktop (SPEC-0174 W1), the two zone records are written (SPEC-0176) and `_GetResource`
searches the application's map first (SPEC-0177). The selected disk's Finder now reaches `_LoadSeg` for segment 2 (32,384 bytes), which the
profile refuses because the application zone of SPEC-0146 has 19,544 bytes free (owner decision H1). Nothing has booted.
[Receipt](system-disk-init-windows-20261213.md).

BootHush 0e9579224364257e6b2c32263561bf07ecaad573 adds the opt-in
`--mac-floppy-state 1` snapshot: modeled media, motor, track/controller state
and six device-activity counters, with no media bytes and no guest side effects.
Its existing third-party device/CPU components remain emulator dependencies, not
ClasSICK implementation inputs. No emulator implementation was imported here.

Native Windows active-profile twins match SHA-256
`ec4f037699b1e116ca74775f5b257e5deafd3dcfdfc973342ae6bfaa16832730`.
Eleven focused floppy/register tests passed, plus 22 shared CLI regression tests;
two optional ClasSICK-fixture tests were explicitly unset and skipped. Original
track-64 loader observations with the flag on/off match PC, cycles, registers,
loaded bytes and frame. Ignored writes preserve source media. The builder retains
an exactly pinned existing x64 archive; this is not a fresh x64 source build.
[BootHush interface and limitations](https://github.com/segaboy/boothush/blob/0e9579224364257e6b2c32263561bf07ecaad573/docs/mac-floppy.md).

### Released-ROM baseline

The published ROM `5d48f7877386e30f8e45e0456f528e93c1990aa7dd5b7ef37b40ddd7cf1de5a0`
was observed for 100,000,000 requested cycles in two headless runs: no disk, and
an independently generated all-zero 409,600-byte raw fixture. This fixture is
not a filesystem or historical disk. Both runs reach the cycle limit with equal
PC/cycles/frame. The inserted fixture is reported present and write-protected,
but the motor and controller remain off and all six activity counters are zero.
The fixture hash is unchanged. This corroborates that this preview has no disk
startup attempt; it is not a selected-System-Disk boot result.

Local command/result records, exact fixture identity and frames are retained in
`system-disk-boot-20261117/baseline` under the task-output directory. Reproduce
with the above pinned executable/ROM, `--machine mac128k --cycles 100000000`,
`--timeout-ms 20000 --mac-floppy-state 1 --mac-cpu-state 1 --frame OUTPUT.pbm`,
first without media and then with `--floppy` pointing to a newly generated
400 KiB zero fixture. These captures show the existing own-product preview and
add no new user-visible startup milestone. No reference image was used.

## First storage foundation

SPEC-0111 / IMPL-0141 / TEST-0200 now provide an original read-only logical-block
service with checked ranges/capacities and staged publication after every read
succeeds. Late provider failure leaves caller output unchanged. Hosted Release
and sanitizer checks, routine CTest integration, native 68000 and C16 compilation,
and original RAM-provider diagnostics on both BootHush targets pass. Deliberately
broken early-publication and missing-range implementations fail on both targets.
[Exact implementation, observations and budgets](block-read-foundation-20261117.md).
This is storage infrastructure, not a floppy driver, MFS or System Disk boot.

## Parallel port progress

Not Super Tilt Bro 3c751064f8b1244c355a13fa3631ecde6509dfd8 adds one aerial jump
for each player in its opt-in native-jab title. Twenty new scenarios, four mutation
controls and the prior 34-scenario suite pass using the same current BootHush
executable; six legacy profiles remain byte-identical. Original-art PNG/GIF
evidence is retained by the port project.
[Port evidence and limits](https://github.com/segaboy/Not-Super-Tilt-Bro/blob/3c751064f8b1244c355a13fa3631ecde6509dfd8/docs/aerial-jump-evidence.md).
The cross-project contribution is additional scheduled-input/state/framebuffer
validation of BootHush. Game-derived code, tests and assets stay in that project
and do not implement ClasSICK services. No new physical-hardware claim follows.

## MFS metadata and native disk transport

Later on 2026-11-17, SPEC-0112 / IMPL-0142 / TEST-0201 add the bounded MFS
volume-header and single-directory-entry reader. Host Release/sanitizer checks,
routine CTest and seven native Mac/286 baseline/defect outcomes pass.
[Metadata receipt and remaining format gates](mfs-metadata-20261117.md).

SPEC-0113 / IMPL-0143 / TEST-0202 add an explicit native 286 provider for a
declared subrange of original PC floppy media. Six actual-media native tests
pass, including MFS header/known-entry acquisition and injected-read failure.
[Transport mapping, identities and limitations](pc286-floppy-provider-20261117.md).
The Mac lane still needs its physical floppy provider; neither lane mounts or
boots the selected System Disk. Directory enumeration/map/fork services and
the native 286 legacy execution boundary remain outstanding.

BootHush 5d613614dd4f17d605de75ecc3f38c9129079488 adds a selected-sector GCR
checksum fault. Sixteen focused and 22 default CLI tests pass; two optional
ClasSICK-fixture tests were unset and skipped. Original guest retries reject
the persistent fault, and a fresh run with injection removed succeeds without
changing the input image. This is a boot-error testing capability, not a boot.
[Documented fault interface](https://github.com/segaboy/boothush/blob/5d613614dd4f17d605de75ecc3f38c9129079488/docs/mac-floppy.md).

Not Super Tilt Bro 67b58989bf3ca78206456bcaadd27405ce622940 adds opt-in
native aerial steering/drift for both players. The focused 14 gameplay cases,
522-step arithmetic probe, six native-call checks and defect controls pass on
the same 7adb8a74 BootHush build; broader 20/34-case regressions retain their
previous exact emulator identity. Seven older profiles remain byte-identical.
[Original gameplay evidence](https://github.com/segaboy/Not-Super-Tilt-Bro/blob/67b58989bf3ca78206456bcaadd27405ce622940/docs/aerial-control-evidence.md).
This supplies additional native-call/input/observer validation; game code and
assets remain in the port and do not become ClasSICK implementation inputs.
