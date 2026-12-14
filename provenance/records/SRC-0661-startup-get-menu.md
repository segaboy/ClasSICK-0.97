<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0661 - Published menu resource and GetMenu interface

2026-12-14. [Inside Macintosh X-Ref, p. 85 of PDF](https://vintageapple.org/macprogramming/pdf/Inside_Macintosh_X-Ref_1988.pdf#page=85)
names trap $A9BF GetRMenu. Apple's [Macintosh Toolbox Essentials,
pp. 3-106 and 3-107](https://developer.apple.com/library/archive/documentation/mac/pdf/MacintoshToolboxEssentials.pdf#page=282)
describe GetMenu, the resource ID, result handle, NIL outcome and separate
insertion operation. [Pages 3-96 and 3-97](https://developer.apple.com/library/archive/documentation/mac/pdf/MacintoshToolboxEssentials.pdf#page=272)
cover the menu record. [Pages 3-148 to 3-154](https://developer.apple.com/library/archive/documentation/mac/pdf/MacintoshToolboxEssentials.pdf#page=324)
describe the menu definition interface, size message and packed resource.
The manual does not specify the exact pixel margins or row heights for
the original monochrome ROM. SPEC-0196 defines project choices.

The [InitMenus receipt](../../docs/development/system-disk-init-menus-20261214.md)
records the word and documented argument. The owner delegated the runtime
menu-data decision on December 14 after the request for resource 1.
The ROM may consume MENU data in the guest, using only the project's
own definition procedure. No external procedure code, menu content,
reference font values or captured disk items are source material.
