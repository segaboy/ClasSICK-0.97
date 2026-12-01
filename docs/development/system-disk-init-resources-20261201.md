<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# The original System Disk returns from InitResources on both targets

On three BootHush cold starts per target with the returning screen-size
callback, the supplied 690-5003-C disk resumed after InitResources and
requested SetApplBase. Both targets stopped at that unimplemented call.
The screen callback was the only experimental substitution on this path.
Startup mounted the supplied disk, opened its System resource fork, read
its 1,612-byte map, published a system-heap handle and returned the file
reference to the disk's own 68k code. The 286 ran that code through the
interpreter in the installed runtime.

The new Resource Manager code ships in the normal developer ROM and
installer. On authored floppies, an ordinary guest followed SysMapHndl
to the master pointer, followed that pointer to the map and copied all
578 map bytes. The guest then passed the returned reference to PBGetEOF
to recover the correct 1,600-byte fork length. An empty type list, a
different 19-character System filename and calling a saved handler
while its directory entry was patched also succeeded.

## What the boot trials establish

| Input and configuration | Mac128K and installed 286 |
| --- | --- |
| Normal products, 12 authored InitResources cases per target | Successful calls returned through the Pascal result word. Missing media state, malformed maps, preloads, indirect references, an occupied map and a late read fault stopped before publication. Failure controls preserved the caller's result, globals and 2,064 marked heap bytes. |
| Normal products, prior startup and fork-reference tests | All 88 startup and 18 resource-fork cold boots passed. |
| Original System Disk, normal products | Startup still stopped before InitResources. The normal screen-size routine at $0810 remains open. |
| Original System Disk, returning screen callback | Guest execution resumed and reached SetApplBase on each of three starts per product. |

The Mac observer matched the next request at ClasSICK's own Line-A
dispatcher. The 286 observer followed native map publication, resumed
guest dispatch and the subsequent unhandled OS trap. Both observers were
qualified with authored guest programs, including six Mac service-name
controls and 48 installed 286 status controls. The original-disk reports retain
service classifications and timing without exporting disk code or maps.
The [earlier resource-fork work](system-disk-fork-reference-20261130.md)
qualified a terminal diagnostic. This trial follows the return into the
disk caller. Finder startup and physical Macintosh behavior remain open.

## Scope and build

The read-only startup profile admits one System map of up to 2,048 bytes
with ordinary, initially unloaded resources. It initializes the in-memory
fork header, file reference, link, attributes and master pointers.
The profile defers eager preloading and cross-file references. It does
not implement general Resource Manager calls or heap compaction.
The Mac uses private, linker-reserved work memory from $2C00 through
$3BFF after startup has switched away from its reset stack.

The normal ROM uses 15,100 bytes of its 64 KiB image. The native 286
payload is 36,258 bytes and occupies 71 sectors. The expanded installer
passed a blank-disk install and cold boot at its 84-sector limit.
Both normal products rebuilt byte-for-byte. The host suite passed 2,155
checks in each of the optimized and sanitizer builds.
[Service contract](../specifications/SPEC-0154-startup-init-resources.md) ·
[Published manual](../../provenance/records/SRC-0636-startup-init-resources.md).

## Reproduction

Build and exercise the normal twins with
[Test-DiskStartupBuild.py](../../scripts/Test-DiskStartupBuild.py).
Supply that output and its qualification digest to the
[paired InitResources runner](../../scripts/Test-StartupInitResources.py).
For the optional selected-disk trials, supply the external identified
disk, the returning-screen twin build and the qualified BootHush observers.
The [286 continuation test](../../scripts/Test-PC286InitContinuation.py)
replays the service-name controls and checks the installed interpreter's
first terminal after the call.

| Artifact or receipt | SHA-256 |
| --- | --- |
| Normal build manifest | `66bf25b69b1f8c96f91040705297f72973b46b44490385bfe73fd492115554cb` |
| Paired InitResources and original-disk trials | `5ff88dcc852264305e74c0349076f7c0293dc92708956c91f50c74df6bdd3f6b` |
| Normal startup qualification | `071990417474ab26a914c06e77e2dc8c39f52dca4606597cc0416353d4fe1253` |
| Normal fork-reference qualification | `26c0cc34553efbec316005b64fd95b284a6b68e24b7d401d445822f336da7641` |
| Returning-screen manifest | `ce271e4eacbc5ad7dbbdf0284f4109e793d652d5089e1c2df4ef8ff3abf23c86` |
| Installed 286 post-return service identification | `9c0dc2530d5f8c0f1b6b41083f38809e78bd57cb68e4632de4a4c6b83438b294` |
| Prior terminal map diagnostic | `30a9fe2cead1158f478dc4acd62bd643ce1d9d72639997f5fe62fed51239b7f1` |
| Installed 286 loader bounds | `95f3a22e9adf15a9f8bdc9d3683191b0943439cc96044b14f9d4ea335d33cf76` |
| Banked-service regression | `de97d988f765fde7c687a39886da815079e6c334a39bcc8de6ada71638620916` |
| Selected original disk | `1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647` |
