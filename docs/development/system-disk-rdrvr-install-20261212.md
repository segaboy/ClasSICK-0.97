<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# System Disk A04F scope boundary on Macintosh 128K and installed 286 (Linux developer build)

On December 12, a Linux developer build of both targets accepted trap word `A04F` with no
effect. Under a Linux BootHush the selected System Disk's call to it (the request that
follows InitApplZone) returned on both targets. The next request is `A9A3`, which the
profile refuses. **This is a scope boundary, not an implementation:** no usable source
documents what `A04F` does (SRC-0645), so nothing is installed, nothing is returned in a
register and nothing about the disk's driver setup is modelled. Every result below that
depends on it is labelled "with A04F as a no-op scope boundary". These are
developer-build results: the pinned Windows qualification suites for this slice have not
been run, and Finder and the System desktop have not booted. No caller or runtime was
patched to make the selected-disk trials proceed.

## Implemented scope

SPEC-0163 / SRC-0645 / IMPL-0195 / TEST-0257.

| Situation | Effect |
| --- | --- |
| Call | accepted; nothing is read, written, allocated, installed or returned |
| Registers | D0, A0, D1, A1 and the stack kept; D0 is not set to a result code |
| Flags | those of a word test of D0 (Z when its low word is zero, N when its top bit is set) |
| Memory | memory-error word, TheZone, ApplZone, SysZone, HeapEnd, ApplLimit and both cursors untouched |
| RAM patch on slot $4F | the patch runs in place of the acceptance; the dispatcher restores A0 |
| RAM patch on InitApplZone's slot | no effect on A04F |

The Mac ROM publishes a routine at trap slot $4F that returns at once. The installed 286
publishes native token $400038, served by the callback that already serves NewPtr,
SetApplBase, NewHandle and InitApplZone; a new banked-dispatcher profile
(`cs_s1_banked_rdrvr_install_step`) is the only one that admits A04F.

Open decisions, with the encoded defaults: A1 accept rather than refuse (reversible by not
publishing slot $4F); A2 D0 untouched, no result code; A3 no driver or device state; A4
flags from the dispatcher; A5 A0 preserved by the dispatcher. The routine name
`rdrvr_install` labels the word from published trap-name lists and is not evidence of
behavior.

## Verification

Everything below ran under a Linux BootHush (`d347b43a94d51e1b3f317b764d7ffca6b19470ebfd335f3810667e8acfe7d426`,
the Linux port committed locally as BootHush `c871714` on `claude/linux-build`) on
ClasSICK `ee95197` (branch `claude/init-fonts`) plus this slice's and the 286 installer
headroom change's uncommitted changes. The toolchain is the private Linux developer
wrapper described in the [GetResource receipt](system-disk-get-resource-20261211.md):
Ubuntu GCC 11.4 with GNU binutils 2.46 for m68k-unknown-elf and the Open Watcom snapshot of
2026-10-01. This is not the qualified toolchain. Two independent builds produced
byte-identical ROM, installer, installed disk and manifest.

| Check actually executed | Result |
| --- | --- |
| New hosted dispatcher test (`tests/banked-rdrvr-install.c`), ASan/UBSan, `-Wall -Wextra -Werror -Wconversion -Wsign-conversion` | 318 checks passed |
| Hosted dispatcher tests InitApplZone, SysError, InitFonts, GetResource, banked-services, banked-trap-set, and the startup-heap test (unchanged) | 258, 212, 214, 183, 619,707 and 701,974 checks passed; startup-heap exit 0 |
| 286 build; link | clean; payload 43,050 bytes (the old 43,008-byte installer ceiling is gone, see the [headroom receipt](pc286-installer-headroom-20261212.md)); BSS 11,149 bytes |
| Mac ROM, repo layout, stack and BSS checks | 18,888 of 65,536 bytes |
| Authored A04F cases (plain, patch, independent), cold boots on both targets | 3 cases x 2 targets passed; guest state byte-identical across targets |
| The `plain` case against the previous build (no A04F) | fails on the Mac ROM, as it should (cycle limit, the profile refuses the word) |
| GetResource, InitFonts, SysError, data-fork, NewHandle and InitApplZone authored suites | 9, 10, 6, 8, 4 and 4 cases passed on both targets |
| Installer on a blank 21,411,840-byte disk | installed disk matches the manifest; blank input unchanged |
| Paired disk-startup build suite (`run_dsb`, six shards) | all six passed |
| InitResources, fork-reference, SetApplBase, resource-map, service-boundary and 286-continuation suites | passed (continuation with the selected disk) |
| Selected disk, three cold starts per target | the Mac passes through the A04F routine and stops at the next request; the 286 reaches the A04F callback and stops at the next request (POST $D2); identical repeats |
| Observer controls (A000, A002, A8FE, A912, A9A0, A722, and a branch with no following word) | all read back correctly |
| Following trap word on the selected disk | `A9A3`, identical on all three repeats |
| System Disk image hash after the runs | unchanged, `1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647` |

Artifacts: Mac ROM `90ed5aef2d39ddf920f954f654ccf82335dbaada6c3c99071abd69915615e55d`,
installer floppy `474aa0dcf758f9c234d221d6c2be8452c5ac826d867d275d5f08c2844c96ed9f`,
installed disk `3f25ed3276933f7c11baf51beaf3cccc56a98d1be35f55d6961c29d7e1be9eab`,
manifest `ff6c6ddb3dc688a969e0b16dfce38c00232f071bcc28d47c692f340f6c770b87`.

## Limits and next blocker

`A9A3` is the next request; the repository's service-label catalog and published
documentation name it ReleaseResource, which is the next slice. The selected disk may well
depend on whatever the real `A04F` does; this build cannot tell, because it never performs
it. The 286 near-segment budget (payload plus BSS below `$F000`) has about 7,200 bytes of
room left. Not run: the pinned Windows build and qualification, the indexed repository
guard (no PowerShell on the Linux VM), `Test-ScreenSizeCaller`, `Test-StartupSystemName`,
and CMake registration of the new hosted test target and of `Test-StartupRDrvrInstall.py`.
The new suite has not been run through its own `Test-StartupRDrvrInstall.py` entry point;
the authored cases and selected-disk observation ran through a private Linux runner that
reuses the suite's fixtures and checks unchanged. No physical hardware was used.
