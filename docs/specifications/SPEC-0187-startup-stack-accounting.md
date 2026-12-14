<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SPEC-0187 - Stack accounting for the startup Mac ROM

2026-12-14; IMPL-0206 / TEST-0268. `scripts/Build-DiskStartup.py` required the sum of the C frame sizes of every function it compiled
to stay under the stack reservation (`$4000` minus the end of the mount storage, 5,120 bytes). The sum counted functions the linker
never needed (twelve of them, 600 bytes), and had only 4 bytes left (5,116) with the services of SPEC-0180 to SPEC-0186; the
resource-map probe build was over it (5,188).

The Mac build now compiles with `-ffunction-sections` and links with `--gc-sections`, and the check counts only functions that are in
the linked image (the symbols the linker kept). A discarded function cannot run, so the bound is still the sum of the frames of every
function that can. The linker script keeps `.mount_stack`, which only assembly refers to. Result: 4,516 bytes in the ROM and 4,944 in
the resource-map probe build, against 5,120. The ROM is smaller by 868 bytes. This is a build-script change only: no
identity check was loosened.

Update (same day, after SPEC-0188 to SPEC-0192): the ROM summed to 5,112 of 5,120 bytes, so no further Mac service fitted, and the
resource-map probe build (two more linked functions) summed to 5,540 and failed the check. The owner decided (S4) to replace the
frame sum by a call-graph depth bound. The sum rule above is superseded by the rule below.

## Rule: call-graph depth

A frame sum is neither a bound nor a safe one. It adds functions that never run on one stack, and it ignores that the services do
not run on the stack the sum was compared with. The Mac services run on three stacks, and each assembly entry names its own:

| Stack | Where | Bytes | Who runs on it |
|---|---|---|---|
| service | `__mount_stack_top - 22` down to `__mount_work_end` (`$2BEA` to `$2800` in the ROM link) | 1,002 | the toolbox glue in `arch/m68k/disk-startup-get-resource.S` |
| reset | `$4000` down to `__mount_stack_top` | 5,120 | `cs_mac_reset` (`cs_mac_load_startup_disk`) |
| probe | `lea $A000` in `probes/mac128k/startup-resource-entry.S`, 3 KiB below the system zone | 3,072 | the resource-map probe |
| guest | the caller's own stack | none | OS-trap entries (`Open`, `GetFileInfo`, `MountVol`, dispatch); depth is reported only |

`scripts/Build-DiskStartup.py` (`stack_depths`) reads `objdump -d` of the linked ELF and the `-fstack-usage` frames. For every C
function an assembly function calls, the depth is the deepest chain below it: each frame, 4 bytes per return address, and the bytes
the assembly pushed for arguments before the call. The build fails when a depth is over the budget of its stack, when a call
cycle exists, when no stack report exists, or when a call through a register cannot be resolved. A register call resolves to the
functions whose entry address the same function materializes (an immediate or a symbol operand), plus the reviewed table
`INDIRECT_CALLS` in the script (`cs_block_read` to `startup_read`, `find_matching` to the two name predicates,
`cs_startup_get_stream` to its sink, `cs_startup_get_find_record` to `release_visit`). A jump to another function's entry (a
tail call) counts as a call with its caller's frame still live, which over-counts and never under-counts. Frames come from the same
`-fstack-usage` output as before and `c_stack_frames` in the manifest is unchanged. This is a build-script change only: no identity
check was loosened.

## What the depth bound found

The old sum never saw that `_Launch` descended 1,292 bytes on the 1,002-byte service stack, 290 bytes into the mount staging
buffer below it (`cs_launch_prepare`, 392 bytes of locals, was live under the directory search `find_matching` > `directory_next`
> `cs_block_read` > the floppy driver). The tests passed because those staging bytes were idle at that point. `cs_launch_prepare`
now keeps only the 24-byte map header while that search runs: `launch_check` and the span helpers are leaves that run before it,
and `launch_build` (the large frame) starts after it returns. `_Launch` is 984 bytes.

Result on the Linux development build of the same sources (SHA-256 of the Mac ROM `c6b2f3f8ed03ff37ad274d873e4362909efbde2612b2acd95694ce8651957faf`,
286 installer unchanged at `15280a74eb7d1515d0b453dcf66826f6679e57a7b7be97a55ed43941bd640155`):

| Entry | Bytes | Budget |
|---|---|---|
| `cs_mac_launch` | 984 | 1,002 (service) |
| `cs_mac_init_resources` | 952 | 1,002 (service) |
| `cs_mac_get_file_info` | 944 | guest stack |
| `cs_mac_open` / `cs_mac_open_rf` | 932 | guest stack |
| `cs_mac_load_seg` | 664 | 1,002 (service) |
| `cs_mac_get_resource` | 612 | 1,002 (service) |
| `cs_mac_init_fonts` | 608 | 1,002 (service) |
| `cs_mac_get_cursor` | 596 | 1,002 (service) |
| `cs_mac_mount_vol` | 480 | guest stack |
| `cs_mac_reset` (`cs_mac_load_startup_disk`) | 296 | 5,120 (reset) |
| every other service | at most 164 | 1,002 (service) |

The resource-map probe build now runs on its own 3 KiB stack and the frozen ResourceMap suite passes. The margin on `_Launch` is 18
bytes and on `cs_mac_init_resources` 50: a change to the shared directory search (`find_matching` is 384 bytes, shared with the 286)
is the place to win more room. The build check, not this table, is the authority.
