<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0663 - Published pull-down insertion and the current list

December 14, 2026. Apple's [Inside Macintosh X-Ref, trap table](https://vintageapple.org/macprogramming/pdf/Inside_Macintosh_X-Ref_1988.pdf#page=84)
names $A935 InsertMenu. [Macintosh Toolbox Essentials, pp. 3-108 to 3-109](https://developer.apple.com/library/archive/documentation/mac/pdf/MacintoshToolboxEssentials.pdf#page=284)
describes insertion before a menu ID, appending, duplicate and capacity
behavior and the special submenu request. [Page 3-98](https://developer.apple.com/library/archive/documentation/mac/pdf/MacintoshToolboxEssentials.pdf#page=274)
describes handles and left edges conceptually. The representation is
private and the profile uses its own spacing and capacity. SRC-0658
and SRC-0661 cover font data and menu record inputs.

A bounded replay at the ClasSICK selector compared the documented handle
argument with our prior result and read beforeID zero. This establishes
an append request. No menu data, font values or instructions were examined.
