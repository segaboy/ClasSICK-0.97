<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Dean Howell. -->
# SRC-0659 - Published TENew and the monostyled edit record

December 14, 2026. Apple, [Inside Macintosh X-Ref, trap table](https://vintageapple.org/macprogramming/pdf/Inside_Macintosh_X-Ref_1988.pdf#page=78)
identifies $A9D2 as TENew. Apple's [Inside Macintosh: Text, chapter 2, pp. 2-67 to 2-70](https://developer.apple.com/library/archive/documentation/mac/pdf/Text.pdf#page=213)
describes the edit record, variable line index, initial empty text handle,
port and measurement fields. [Pages 2-78 to 2-79](https://developer.apple.com/library/archive/documentation/mac/pdf/Text.pdf#page=224)
describe the two rectangles, the current drawing environment and the
returned handle. SRC-0658 covers the font header. These are public
interface descriptions. The later manual does not establish the original
ROM's private layout or all initial field values.

The Windows trial in the [CharWidth receipt](../../docs/development/system-disk-charwidth-20261214.md)
identified the decoded trap in our own selector. A separate bounded check
of its two argument pointers found that they were equal. No instruction
stream, text, or font content was inspected. The tests use original inputs.
SPEC-0194 distinguishes the project choices from the published fields.
