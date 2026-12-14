<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0660 - Published Menu Manager initialization

December 14, 2026. Apple's [Inside Macintosh X-Ref, trap table](https://vintageapple.org/macprogramming/pdf/Inside_Macintosh_X-Ref_1988.pdf#page=84)
names InitMenus at $A930. The [global table](https://vintageapple.org/macprogramming/pdf/Inside_Macintosh_X-Ref_1988.pdf#page=91)
places the current list handle at $A1C. Apple's [Macintosh Toolbox Essentials,
chapter 3, p. 3-103](https://developer.apple.com/library/archive/documentation/mac/pdf/MacintoshToolboxEssentials.pdf#page=279)
describes the no-argument procedure, its three manager prerequisites,
allocation in the application heap and drawing a blank bar.
[Page 3-98](https://developer.apple.com/library/archive/documentation/mac/pdf/MacintoshToolboxEssentials.pdf#page=274)
gives a conceptual organization only. The menu list is private to the
manager. Empty storage, initial zero values and fail-closed repeat policy
are independent project choices. The later color table is out of scope
for the monochrome startup profile.

The [previous trial](../../docs/development/system-disk-te-new-20261214.md)
observed only the decoded selector in our own gateway. No menu resources
or disk code were examined. The existing bar uses the project's original
monochrome shapes under SPEC-0174.
