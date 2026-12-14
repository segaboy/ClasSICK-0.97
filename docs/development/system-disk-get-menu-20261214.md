<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# System Disk after GetMenu on Windows

December 14, 2026. SPEC-0196 / SRC-0661 / IMPL-0211 / TEST-0273.
Base `9491fa422d04c16f09f0bbbadc0aafc9da8edc5c` plus this commit.
Same pinned toolchains and BootHush executables as the [InitMenus
qualification](system-disk-init-menus-20261214.md). Mac runtime change only.

## Observed boundaries

The Mac returned from GetMenu with a nonzero heap handle at cycle
1,595,069,944 on all three selected trials. The next decoded trap was
DetachResource ($A992) at 1,595,070,202. A probe waiting for a detach
return did not complete. An independent run reached our stop at
1,595,074,158. The current implementation requires the System map alone
and rejects the application map chain. No menu insertion, titles on the
bar or menu interaction are claimed. The selected disk hash was unchanged.

The installed 286 again reported an unhandled Launch at cycle 264,550,436
three times. Neither target completed boot. No physical tests were run.

| Artifact | SHA-256 |
| --- | --- |
| Selected disk | `1e03b75a05bbf441ae4e1808f70e38ffe0a07e3cc3298de151c0d2775552c647` |
| Mac ROM, 41,748 bytes used | `6bcdb630b9ad39d748a128b2258c1ae8e1b92586d2bb53de66232f799d1f02b6` |
| 286 installer | `15280a74eb7d1515d0b453dcf66826f6679e57a7b7be97a55ed43941bd640155` |
| Installed disk | `ee5fd4a7c7da1a8552fd6bff90cd0cac3dd186bcf8e3ab96e59f1f0e0b479d4e` |
| Build manifest | `48e94941a3854d898beccb12576ca2a38e0a30de11e07abe01ce1a0925f6b2a4` |
| Twin-build report | `93c76c539e9fff32b84a5452ae32b22817c5181b9b6be15d1f30168b90fab897` |
| Launch report | `8c477bb39b8b9c5cd18eed71d047d2d85ec66af63df49063c8fd41286ab265a1` |
| 286 continuation report | `8a80370c977acbc7797c7d388305751e5a639233a7c1861f35426d331ee63206` |

## Windows controls

The first build correctly rejected a RAM address in the ROM entry list.
The builder now validates the RAM cell and ROM procedure handle separately.
The two builds matched, blank installation passed and all 90 generated
controls passed. Stack bounds for GetMenu and the size procedure were
632 and 616 bytes respectively on a 1,002-byte stack.

All 24 hosted tests passed, including 77 menu checks. The Launch runner
passed 61 cases per target including seven new menu cases. The Mac ran
the application. The 286 refused Launch. The other 19 runners from the
previous receipt completed, including the 16 Mac service cases, 44 native
classifier controls and the bounded ServiceBoundary observation.
Tool identities, exact commands and generated results remain outside Git.
The menu size policy is original. General menu definition procedures,
color tables, disposal and rendering remain outside this test.
