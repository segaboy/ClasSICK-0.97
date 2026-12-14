<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0662 - Resource ownership after application launch

December 14, 2026. Apple's [Inside Macintosh: More Macintosh Toolbox,
chapter 1, pp. 1-22 to 1-24](https://developer.apple.com/library/archive/documentation/mac/pdf/MoreMacintoshToolbox.pdf#page=52)
shows removal of a handle from the resource map while retaining access to
the allocated block. SRC-0647 covers DetachResource. SPEC-0177 defines
the current two-map chain. The [GetMenu receipt](../../docs/development/system-disk-get-menu-20261214.md)
identifies the previously refused request through our selector. The search
order, guard checks and refusal policy are original implementation choices.
No resource payloads, disk code or reference implementation were examined.
