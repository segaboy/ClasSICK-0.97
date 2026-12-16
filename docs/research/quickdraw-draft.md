# QuickDraw drawing model — research draft, 2026-10-13

Research draft prepared by Claude at the owner's request. It is not a
specification, assigns no stable identifiers, changes no code and is not
committed. The implementation lead decides what to adopt.

It records what the two eligible manuals say about where and how QuickDraw puts
pixels: the coordinate plane, bit images, patterns, cursors, the GrafPort,
clipping, the pen, transfer modes, text placement and regions. It concentrates
on what the [first original application](first-application-interfaces.md)
needs (InitGraf, SetPort, EraseRect, FrameRect, MoveTo, DrawString,
InitCursor) and on the model under the Window Manager. Other shapes, pictures
and bit transfer are summarized more briefly. The companion
[test plan](quickdraw-test-plan.md) turns the rules into original tests.

Related: trap words and stack layouts are in
[first-application interfaces](first-application-interfaces.md); the 13
QuickDraw bottleneck routines reached through `grafProcs` are group C7 of the
callback catalog draft; cursor and pattern artwork is tracked in the
[asset register](../compatibility/assets.md). The
[lead review](callback-application-lead-review.md) of that research
(SRC-0113–0115) settled FA-1 to FA-5. This draft follows FA-2 (original private
QuickDraw state) and FA-4 (a planned 512 × 342 engineering profile, which is
not a claim of historical qualification).

## Sources, identity checks and labels

| Source | Identity verified 2026-10-13 | Page mapping and check |
| --- | --- | --- |
| **SRC-0071**, *Inside Macintosh* I–III (1985), owner's PDF | 19,245,372 bytes; SHA-256 `b65fe8ef…1d97`; 1,284 pages | I = PDF − 10. QuickDraw is I-135–213 (PDF 145–223). The printed footer of every cited page was checked (section 16). |
| **SRC-0068**, Promotional Edition (March 1985), local scan | 53,888,388 bytes; SHA-256 `92490207…b237`; 1,326 pages | The QuickDraw chapter (QD) is dated 3/2/83. **The scan interleaves pages of the SANE numerics manual inside it**: QD-2–18 are PDF n + 166; QD-19–28 are PDF 189, 200, 211, 222, 233, 244, 255, 266, 277 and 282; QD-29–89 are PDF n + 254. The printed header of every cited page was checked (section 16). |

Labels:

- **[BOTH]** both editions say the same thing.
- **[DOC85]** only the 1985 book says it.
- **[DOC83]** only the 3/2/83 chapter says it.
- **[DIFF]** the editions disagree; both readings are kept.
- **[INF]** inferred from documented facts.
- **[ENG]** ClasSICK proposal.
- **[OPEN]** undocumented or ambiguous.

Notation: rectangles are written (left, top, right, bottom), the order SetRect
takes and the manuals use; points are (h, v).

What each edition describes:

- The 3/2/83 chapter says it "describes version 2.1 of the ROM" (QD-3), a
  pre-release ROM. It is the only eligible chapter dated before the January
  1984 release, and it calls QuickDraw by JSR through a jump table rather than
  by trap (QD-5, QD-76).
- The 1985 book describes ROM version 105 and the System file of May 2, 1984
  (I-4).
- Neither proves January 1984 behavior. Agreement between them is the best
  evidence available; where they differ, January 1984 is unknown.

No QuickDraw source code (including source published by museums), Apple
equate file, sample program, ROM, disk image or emulator source is an input.
The manuals' examples (the barbell region, the triangle polygon, the ball
conversion) are not used. Figures were read for their facts; no cursor, pattern,
glyph or style-sample artwork is reproduced.

## 1. Main findings

1. **The pixel model is exact enough for pixel-level tests** [BOTH]:
   - points lie on infinitely thin grid lines, and pixels lie between them;
   - a rectangle encloses the pixels between its edges;
   - drawing is limited to bounds ∩ portRect ∩ visRgn ∩ clipRgn;
   - the 16 transfer modes are per-pixel Boolean rules;
   - text starts at the pen with the baseline on it, and the pen advances by
     the character widths.

   Tier 1's EraseRect and FrameRect can be tested pixel by pixel now, and
   DrawString placement once a font exists.
2. **The GrafPort layout differs between editions** **[DIFF]**. `spExtra` is
   INTEGER in 3/2/83 (QD-18, QD-81) and Fixed in 1985 (I-148). Every later
   field moves by 2 bytes: `grafProcs` is at offset 102 or 104, and the record
   is 106 or 108 bytes **[INF]**. Applications that store into `grafProcs` (as
   I-150 invites) or read colors directly depend on this (QQ-1).
3. **Seven defaults and limits differ** **[DIFF]**:
   - the default clip region;
   - the coordinate range;
   - the maximum pen size;
   - what a text size of 0 means;
   - the arrow cursor's hot spot;
   - the range of Random;
   - the StdText scaling parameter types.

   Section 12 collects them.
4. **Four rules are stated in both editions but are ambiguous** [OPEN]:
   - which origin patterns align to;
   - which operations a hidden pen suppresses;
   - how "not displayed on the screen" is decided for the visRgn;
   - whether CopyBits clips to the portRect.
5. **Neither edition documents** [OPEN]:
   - which pixels a slanted line, oval, rounded rectangle or arc covers;
   - CopyBits scaling;
   - the data formats of non-rectangular regions and of pictures;
   - the Random algorithm;
   - the exact style-synthesis amounts (I-227 says "experiment").

   ClasSICK needs original definitions. Pictures matter most, because 'PICT'
   data travels between applications through the Clipboard and Scrapbook.
6. **The 1985 book binds every other manager** [DOC85]:
   - only SetPort changes the current port (I-165);
   - every other Toolbox and OS routine preserves the current port's local
     coordinates (I-166) and clip region (I-167).

   ClasSICK's own Window, Control and Dialog Managers must keep these rules.
7. **The 1985 book misprints the style bits** in one place. I-152 lists
   `shadowBit` as 5 and omits `condenseBit`. I-210 and the 3/2/83 chapter
   (QD-77) agree: bold 0, italic 1, underline 2, outline 3, shadow 4,
   condense 5, extend 6.

## 2. The coordinate plane, points and rectangles

| # | Rule | Source |
| --- | --- | --- |
| G-1 | Coordinates are integers; grid lines are infinitely thin. **[DIFF]** Range −32767..32767 (1985) or −32768..+32767 (3/2/83). | I-138; QD-7 |
| G-2 | A point is the intersection of two grid lines. Pixels (bits) lie between points. | I-139, I-145; QD-7, QD-14 |
| G-3 | The origin (0,0) is mid-plane; h grows rightward, v grows downward. | I-139; QD-7 |
| G-4 | `Point` is v then h; `Rect` is top, left, bottom, right, or topLeft then botRight. 4 and 8 bytes. | I-139, I-141, I-210; QD-7, QD-9 |
| G-5 | A rectangle H points wide and V points tall encloses exactly (H−1)(V−1) bits. So pixel (x, y), meaning the pixel whose top-left corner is the point (x, y), is in rectangle r exactly when `left ≤ x < right` and `top ≤ y < bottom` **[INF]**. | I-145; QD-14 |
| G-6 | A rectangle is empty when bottom ≤ top or right ≤ left; it contains no bits. | I-141, I-176; QD-9, QD-48 |
| G-7 | Calculations ignore the current port; parameters from different ports must first be converted to one coordinate system. | I-174; QD-46 |

The 1985 book counts 4,294,836,224 points (I-139). That is one less than
65,535², the count its own range implies. The 3/2/83 figure, 4,294,967,296
(QD-7), matches its range.

### Rectangle and point calculations [BOTH unless marked]

| Routine | Documented result | Source |
| --- | --- | --- |
| SetRect | Assigns (left, top, right, bottom). | I-174; QD-46 |
| OffsetRect | Adds dh to both h coordinates and dv to both v coordinates. | I-174; QD-46–47 |
| InsetRect | Moves each side inward by dh or dv (outward if negative), changing the size by 2·dh and 2·dv. If width or height becomes less than 1, the result is (0,0,0,0). | I-175; QD-47 |
| SectRect | Intersection. Rectangles that only touch at a line or point do not intersect. On no intersection, returns FALSE and sets (0,0,0,0). The destination may be a source. | I-175; QD-47 |
| UnionRect | Smallest rectangle enclosing both; the destination may be a source. Treatment of an empty input is not stated [OPEN]. | I-175; QD-47 |
| PtInRect | Tests the pixel below and to the right of the point (G-5). | I-175; QD-47 |
| Pt2Rect | Smallest rectangle enclosing two points. | I-175; QD-47 |
| PtToAngle | 0–359 degrees clockwise from 12 o'clock, measured relative to the rectangle (its top-right corner is 45). Rounding is not stated [OPEN]. | I-175–176; QD-48 |
| EqualRect | TRUE only for identical coordinates, so two different empty rectangles are unequal **[INF]**. | I-176; QD-48 |
| EmptyRect | G-6. | I-176; QD-48 |
| AddPt, SubPt, SetPt, EqualPt | As named; SubPt computes dst − src. | I-193; QD-65 |
| LocalToGlobal, GlobalToLocal | Offset by the top-left corner of the current port's `portBits.bounds`; global (0,0) is the bit image's top-left. | I-193–194; QD-66–67 |
| ScalePt, MapPt, MapRect | Proportional scaling between two rectangles. [DOC85] ScalePt never returns less than (1,1). MapPt rounding is not stated [OPEN]. | I-195–196; QD-68–69 |

Arithmetic overflow (for example, OffsetRect past the coordinate range) is not
documented [OPEN].

## 3. Bit images, bit maps and the screen

| # | Rule | Source |
| --- | --- | --- |
| B-1 | A bit image is words laid end to end, bit 15 of the lowest word leftmost, cut on word boundaries into equal rows, first row on top. Row width is bytes per row. This is the most-significant-bit-first, 1-bit layout of SPEC-0001 surfaces **[INF]**. | I-143; QD-12 |
| B-2 | Bit 0 is white and bit 1 is black. | I-143; QD-12 |
| B-3 | The Macintosh 128K/512K screen is 512 × 342, row width 64, 21,888 bytes, 72 square pixels per inch. [DOC85] Programs should take screen size from `screenBits.bounds`, never from constants. | I-143; QD-12 |
| B-4 | `BitMap` is baseAddr (4), rowBytes (2), bounds (8): 14 bytes **[INF]**. **[DIFF]** baseAddr and rowBytes "must" be even (1985) or "should" be even (3/2/83). | I-144; QD-13 |
| B-5 | The top-left corner of `bounds` is aligned around the first bit. The bounds width must not exceed the bits in a row, and its height must not exceed the rows in the image (QD-14 gives both as formulas). If bounds is smaller, the low-order bits of each row and the last rows are never affected. | I-145; QD-14 |
| B-6 | The global `screenBits` describes the whole screen. **[DIFF]** 1985: "The entire screen" (I-163). 3/2/83: bounds (0,0,512,342) (QD-34). | I-163; QD-34 |

## 4. Patterns and cursors

| # | Rule | Source |
| --- | --- | --- |
| P-1 | A pattern is an 8 × 8 bit image, 8 bytes, row width 1 byte. By B-1, byte i is row i and its most significant bit is the leftmost pixel **[INF]**. | I-145–146; QD-15 |
| P-2 | Predefined globals: white, black, gray (50%), ltGray (25%), dkGray (75%). Their bit values are not given; ClasSICK's are original (asset register). | I-162; QD-34 |
| P-3 | Patterns drawn in the same port blend into one continuous pattern. "Always aligned with the port's coordinate system: the top left corner of the pattern is aligned with the top left corner of the portRect." | I-145, I-151; QD-15, QD-22 |
| C-1 | `Cursor` is 16 words of data, 16 words of mask and a hotSpot point: 68 bytes **[INF]**. It must start on a word boundary. | I-146; QD-16 |
| C-2 | Each screen pixel under the cursor: data 0/mask 1 gives white; 1/1 gives black; 0/0 leaves the pixel; 1/0 inverts it. | I-147; QD-16 |
| C-3 | hotSpot is a point in the (0,0)–(16,16) frame of the image. The cursor appears only on the screen, never in off-screen images. **[DIFF]** The arrow's hot spot is (1,1) in 1985 and (0,0) in 3/2/83. | I-146–147; QD-15, QD-17 |
| C-4 | InitCursor sets the arrow and cursor level 0 (visible). HideCursor removes the cursor, restoring the bits under it, and decrements the level. ShowCursor increments it but never above 0, and shows the cursor at 0. SetCursor while hidden takes effect when shown. ObscureCursor hides until the mouse moves and leaves the level alone. | I-167–168; QD-39–40 |
| C-5 | [DOC83] The level is 0 at boot. Before InitCursor the cursor is undefined or whatever the previous program set. There is no way to read back the cursor image or to move the cursor from software. | QD-17, QD-39–40 |
| C-6 | [DOC85] The Finder shows the wristwatch while an application starts; the application calls InitCursor when ready. | I-160 |

P-3 is ambiguous. The pattern's origin is the local origin by the first clause
and the portRect's top-left corner by the second. The two agree whenever the
portRect's top-left local coordinates are multiples of 8, which includes every
newly opened port. They differ after SetOrigin to other values. A third
reading, alignment to the bit image itself (global), also matches a new port but
not a window placed at an arbitrary position (QQ-2).

## 5. The GrafPort

### Record layout

Offsets are computed from the Pascal record, using the sizes on I-86 (INTEGER
2; LONGINT, Ptr and Handle 4) and the field sizes on I-211–212 (Pattern 8 bytes,
spExtra long). I-211–212 omit `patStretch`, and neither edition prints numeric
offsets or the record size, so the offsets are **[INF]**.

| Field | 1985 offset, size | 3/2/83 offset, size | Notes |
| --- | --- | --- | --- |
| device | 0, 2 | 0, 2 | Font Manager device; 0 = screen |
| portBits | 2, 14 | 2, 14 | bounds at 8 (`portBounds`, I-211) |
| portRect | 16, 8 | 16, 8 | |
| visRgn, clipRgn | 24, 28 | 24, 28 | handles |
| bkPat, fillPat | 32, 40 | 32, 40 | |
| pnLoc, pnSize | 48, 52 | 48, 52 | |
| pnMode | 56, 2 | 56, 2 | |
| pnPat | 58, 8 | 58, 8 | |
| pnVis | 66, 2 | 66, 2 | |
| txFont | 68, 2 | 68, 2 | |
| txFace | 70, 2 | 70, 2 | style; byte position is QQ-3 |
| txMode, txSize | 72, 74 | 72, 74 | |
| spExtra | 76, **4** (Fixed) | 76, **2** (INTEGER) | **[DIFF]** |
| fgColor, bkColor | 80, 84 | 78, 82 | shifted |
| colrBit, patStretch | 88, 90 | 86, 88 | shifted |
| picSave, rgnSave, polySave | 92, 96, 100 | 90, 94, 98 | shifted |
| grafProcs | 104 | 102 | shifted |
| total | 108 | 106 | |

The style set: I-152 says that in assembly language it "is stored as a word
whose low-order byte contains bits representing the style". TextFace receives
a word with bit 0 = bold … bit 6 = extend (QD-77). I-86 pads one-byte fields to
the next word. Whether the style bits sit at offset 70 or 71 is not settled
(QQ-3).

### Initial values (OpenPort; InitPort repeats them without allocating)

| Field | 1985 (I-163–164) | 3/2/83 (QD-35) |
| --- | --- | --- |
| device | 0 | 0 |
| portBits | screenBits | screenBits |
| portRect | screenBits.bounds | screenBits.bounds (0,0,512,342) |
| visRgn | rectangular region equal to screenBits.bounds | rectangle (0,0,512,342) |
| clipRgn | rectangle (−32767,−32767)(32767,32767) **[DIFF]** | rectangle (−30000,−30000,30000,30000) **[DIFF]** |
| bkPat, fillPat | white, black | white, black |
| pnLoc, pnSize | (0,0), (1,1) | (0,0), (1,1) |
| pnMode, pnPat, pnVis | patCopy, black, 0 | patCopy, black, 0 |
| txFont, txFace, txMode | 0, plain, srcOr | 0, normal, srcOr |
| txSize | 0 (system font size) **[DIFF]** | 0 (Font Manager decides) **[DIFF]** |
| spExtra | 0 (Fixed) | 0 (INTEGER) |
| fgColor, bkColor, colrBit, patStretch | blackColor, whiteColor, 0, 0 | same |
| picSave, rgnSave, polySave, grafProcs | NIL | NIL |

OpenPort allocates the two regions and makes the port current (I-163; QD-35).
ClosePort disposes of both regions (I-164; QD-36).

### Port routines [BOTH unless marked]

| Routine | Documented effect | Source |
| --- | --- | --- |
| InitGraf | Sets the globals: thePort NIL, the five patterns, arrow, screenBits, randSeed 1. The globals' layout and A5 are covered in first-application interfaces. | I-162–163; QD-34 |
| SetPort, GetPort | Set and read thePort. All drawing affects `thePort^.portBits` in thePort's local coordinates. Each port keeps its own pen and text state. [DOC83] Never SetPort to an unopened port. | I-165; QD-36 |
| GrafDevice | Sets `device`. | I-165; QD-36 |
| SetPortBits (`_SetPBits`) | Replaces portBits with a fully prepared bit map. | I-165, I-213; QD-37 |
| PortSize | Moves portRect's bottom-right so its size is (width, height). Clip region, visible region and coordinates are unchanged. | I-165–166; QD-37 |
| MovePortTo | Places portRect's top-left at the given distance from portBits.bounds' top-left, without changing clip, visible region or coordinates. | I-166; QD-37–38 |
| SetOrigin | Sets portRect's top-left local coordinates to (h, v), offsetting portBits.bounds, portRect and visRgn. **The clipRgn and pen are not offset**, so they move on the screen. | I-166, I-153–155; QD-38, QD-25–26 |
| SetClip, GetClip, ClipRect | Copy a region or rectangle into or out of clipRgn. The handle is unchanged and later changes to the source don't affect the port. | I-166–167; QD-38 |
| BackPat | Sets bkPat, used by every erase and by ScrollRect. | I-167; QD-39 |

Cross-manager rules [DOC85]:

- Only SetPort, OpenPort and InitPort change the current port. Every other
  Toolbox and OS routine leaves it as it found it (I-165).
- Every other routine preserves the current port's local coordinate system
  (I-166) and clip region (I-167).

Applications may read every field but should change fields only through the
routines (I-148; QD-18).

## 6. Where drawing happens

| # | Rule | Source |
| --- | --- | --- |
| D-1 | portBits.bounds defines the port's local coordinates. Ports sharing a bit image share the anchor at their bounds' top-left corners. | I-153; QD-25 |
| D-2 | Drawing happens only in portBits.bounds ∩ portRect, clipped to visRgn and clipRgn. A pixel is drawable exactly when it is in all four **[INF]**. | I-149, I-155, I-166; QD-27, QD-37 |
| D-3 | "The visRgn has no effect on images that aren't displayed on the screen." How QuickDraw decides that is not stated (QQ-5). The clipRgn applies on and off screen. | I-149; QD-19 |
| D-4 | Clipping never changes mathematical state. The pen moves to the end of a line even when none of it is drawn. | I-156; QD-28 |
| D-5 | CopyBits clips to maskRgn (if not NIL) and dstBits.bounds. If dstBits is the current port's portBits, it also clips to clipRgn ∩ visRgn. **portRect is not named** (QQ-6). | I-188; QD-60 |
| D-6 | ScrollRect moves only the bits in r ∩ visRgn ∩ clipRgn ∩ portRect ∩ portBits.bounds. Bits shifted out are lost, the vacated area is filled with bkPat, and updateRgn becomes that area. The pen and clipRgn don't move. | I-187; QD-59–60 |

## 7. The pen, lines and shapes

| # | Rule | Source |
| --- | --- | --- |
| N-1 | The pen's top-left corner is at pnLoc; the pen hangs below and to the right. | I-151; QD-21 |
| N-2 | pnSize defaults to (1,1). **[DIFF]** Range (0,0)–(30000,30000) in 1985, (0,0)–(32767,32767) in 3/2/83. If either dimension is less than 1, the pen doesn't draw. PenSize with a negative value sets (0,0). | I-151, I-169; QD-21, QD-41 |
| N-3 | pnMode must be a pattern mode (8–15). A source mode or a negative value means "no drawing is performed". | I-170; QD-41 |
| N-4 | HidePen decrements pnVis and ShowPen increments it. While pnVis is negative "the pen doesn't draw on the screen". Unlike the cursor level, ShowPen can raise pnVis above 0. OpenRgn, OpenPicture and OpenPoly call HidePen; CloseRgn, ClosePicture and ClosePoly call ShowPen. | I-168–169; QD-40 |
| N-5 | GetPen returns pnLoc. GetPenState and SetPenState save and restore location, size, mode and pattern (`PenState`: 18 bytes **[INF]**). PenNormal resets size (1,1), patCopy and black, and keeps the location. | I-169–170; QD-40–42 |
| N-6 | MoveTo and Move set the pen without drawing. LineTo and Line draw, then leave the pen at the end point. While a region or polygon is open, lines add an infinitely thin outline and ignore size, mode and pattern. | I-170–171; QD-42–43 |
| N-7 | A line moves the pen's top-left corner along the mathematical path from start to end, and the pen hangs below and right of the path. | I-155; QD-27 |
| N-8 | Shapes are framed (outline drawn with pen size, pattern and mode), painted (pen pattern and mode), erased (bkPat in patCopy, ignoring the pen), inverted (ignoring patterns and modes) or filled (given pattern in patCopy). Pen location never changes. | I-162, I-176–177; QD-49 |
| N-9 | A framed shape's outline lies entirely inside the enclosing rectangle, as wide as the pen width and as tall as the pen height. The exception is polygons. | I-156, I-176; QD-28, QD-49 |
| N-10 | Only lines and framed shapes use pnSize. | I-169; QD-41 |
| N-11 | While a region is open, a framed shape adds its outside outline to the region. FrameArc does not. | I-176, I-180; QD-49, QD-53 |

Exact pixel sets **[INF]** for the tier-1 shapes, with r = (left, top, right,
bottom) and pen (w, h), w ≥ 1 and h ≥ 1, before clipping (D-2):

- **PaintRect, EraseRect, InvertRect, FillRect**: all pixels in r (G-5). An
  empty r affects nothing.
- **FrameRect**: pixels in r but not in the inner rectangle
  (left + w, top + h, right − w, bottom − h). If the inner rectangle is empty,
  every pixel in r. This follows from N-9 and the pen size; the 1985 FrameRgn
  definition (region minus the region inset by the pen) gives the same set for
  a rectangle (I-186).
- **LineTo, horizontal or vertical**: from (h1, v) to (h2, v), the pixels with
  min(h1, h2) ≤ x < max(h1, h2) + w and v ≤ y < v + h; the vertical case is
  symmetric (N-1, N-7).
- **LineTo, slanted**: which pixels the pen touches between the end points is
  not documented. Only the end-point pen rectangles and the bounding rectangle
  are fixed by N-7 (QQ-7).
- **Zero-length line** (LineTo the current location): N-7 implies one pen-sized
  rectangle. Not stated directly [OPEN].

The pattern pixel used for screen pixel (x, y) follows P-1 and the origin chosen
for P-3.

### Other shapes (beyond tier 1)

- **Ovals, rounded rectangles, arcs and wedges** are drawn "just inside" the
  rectangle (I-177–181; QD-50–54).
  - Arc angles: StartAngle is taken MOD 360; positive arcAngle runs clockwise;
    0 is 12 o'clock; angles are relative to the rectangle (I-180; QD-52).
  - Rounded corners use ovalWidth and ovalHeight as curvature diameters
    (I-178; QD-51).
  - The pixel shapes are not documented (QQ-7).
- **Polygons** are replayed lines (I-159–160, I-190–192; QD-32–34, QD-62–65).
  - FramePoly extends beyond polyBBox by the pen size.
  - The other operations stay inside the polygon and close it if it is open.
  - OffsetPoly changes only the stored offset (I-191; QD-63–64).
- **Complexity limits** [DOC85]: results are undefined for regions or polygons
  that a horizontal or vertical line crosses more than 50 times (25 for
  FrameRgn) (I-186, I-191).

## 8. Transfer modes and color

| Mode (value) | Pattern or source bit 1 | Pattern or source bit 0 |
| --- | --- | --- |
| srcCopy (0), patCopy (8) | force black | force white |
| srcOr (1), patOr (9) | force black | leave |
| srcXor (2), patXor (10) | invert | leave |
| srcBic (3), patBic (11) | force white | leave |
| notSrcCopy (4), notPatCopy (12) | force white | force black |
| notSrcOr (5), notPatOr (13) | leave | force black |
| notSrcXor (6), notPatXor (14) | leave | invert |
| notSrcBic (7), notPatBic (15) | leave | force white |

Source: I-157, I-201, I-209; QD-29–30, QD-78 [BOTH].

As Boolean operations on a bit s from the pattern or source and a destination
bit d, the four basic operations are **[INF]**:

- Copy gives s.
- Or gives d OR s.
- Xor gives d XOR s.
- Bic gives d AND NOT s.

Each "not" variant first inverts s.

Color [BOTH]:

- fgColor defaults to blackColor (33) and bkColor to whiteColor (30). The
  constants are on I-158 and QD-30.
- For color, read "force black" as "force foreground color" and "force white"
  as "force background color" (I-158; QD-30).
- Non-white colors appear black on black-and-white devices (I-173; QD-45).

Whether the 1-bit screen applies fgColor and bkColor at all is not stated
(QQ-8). ColorBit selects a color plane for color imaging (I-174; QD-46) and is
outside tier 1.

## 9. Text placement

| # | Rule | Source |
| --- | --- | --- |
| T-1 | Text ignores pnSize, pnPat and pnMode but uses pnLoc. The baseline is at the pen location, and each character starts at the pen and moves it right by its width. There is no wrapping or line break. | I-151, I-156; QD-28–29 |
| T-2 | DrawChar draws one character with the left end of its baseline at the pen, then advances. A character missing from the font draws the font's missing symbol. | I-172; QD-44 |
| T-3 | DrawString and DrawText call DrawChar for each character; the pen ends to the right of the last one. [DOC85] Inside a picture, DrawText's byteCount is at most 255. | I-172; QD-44 |
| T-4 | CharWidth is the pen advance, including style effects and, for a space, spExtra. StringWidth and TextWidth sum CharWidths. [DOC83] StringWidth is the amount the pen moves when the string is drawn (QD-45). | I-173; QD-44–45 |
| T-5 | GetFontInfo returns ascent, descent, widMax and leading in pixels for the current font, size and style; line height is their sum. | I-173; QD-45 |
| T-6 | txMode should be srcOr (default), srcXor or srcBic. [DOC85] With srcCopy, extra blank space is appended. | I-153, I-171; QD-24, QD-43 |
| T-7 | txSize: **[DIFF]** 1985: sizes 1–127, and 0 means the 12-point system font size. 3/2/83: any size, and 0 lets the Font Manager pick the available size closest to the system font size. | I-153, I-171; QD-25, QD-43 |
| T-8 | spExtra: **[DIFF]** 1985: Fixed, the average extra pixels per space. 3/2/83: INTEGER, extra pixels per space. Negative values are accepted. | I-153, I-172; QD-25, QD-44 |
| T-9 | Styles: bold redraws each character "one bit to the right an appropriate number of times". Italic skews bits above the baseline right and below it left. Underline is drawn below the baseline but skips the pixel on each side of a descender. Outline is hollow; shadow is hollow and thickened below and right. Bold with outline or shadow widens the hollow. Condense and extend change the spacing between all characters by an amount the Font Manager chooses. [DOC83] "You may specify either outline or shadow." | I-152–153; QD-24 |
| T-10 | Text is clipped like all other drawing. | I-156; QD-29 |
| T-11 | [DOC85] QuickDraw temporarily copies all the text to the stack, even if it is clipped. | I-172 |
| T-12 | Fonts hold up to **[DIFF]** 255 (1985) or 256 (3/2/83) characters, plus a missing symbol. | I-152; QD-23 |

Style amounts come from the Font Manager. Its screen font characterization
table supplies the factors QuickDraw uses, but I-227 says to "experiment" to
learn exactly how. Its one worked example is that bold plus shadow widens each
character by 3 pixels (I-225–227). Exact style rendering is open (QQ-9). Fonts
themselves are the subject of the next research item.

## 10. Regions

| # | Rule | Source |
| --- | --- | --- |
| R-1 | A region is an arbitrary set of pixels. It may be concave, disjoint or have holes. It is defined by drawing closed loops. | I-141; QD-9 |
| R-2 | `Region` is rgnSize (word, bytes), rgnBBox (rect enclosing it) and private data. Rectangular and empty regions are 10 bytes with no data. [DOC85] Maximum 32K. Regions are accessed through handles. | I-142; QD-10–11 |
| R-3 | The data format of non-rectangular regions is not documented ("stored in a compact way"). | I-142; QD-10 |
| R-4 | The empty region is the rectangle (0,0,0,0). NewRgn, SetEmptyRgn, empty SetRectRgn and RectRgn, and empty results of the set operations produce it. | I-181–185; QD-54–58 |
| R-5 | CopyRgn duplicates. SetRectRgn (`_SetRecRgn`) and RectRgn replace with a rectangle. OffsetRgn (`_OfsetRgn`) moves. InsetRgn moves the boundary in or out, and on a rectangle equals InsetRect. None of them creates the destination. | I-183–184; QD-55–57 |
| R-6 | SectRgn, UnionRgn, DiffRgn (A minus B) and XorRgn (union minus intersection) write a third region, which may be a source. | I-184–185; QD-57–58 |
| R-7 | PtInRgn tests the pixel below and right of the point. RectInRgn returns TRUE when the intersection encloses at least one bit. [DOC85] It "will sometimes return TRUE" when only the bounding rectangle intersects. | I-185; QD-58 |
| R-8 | EqualRgn requires identical size, shape and location; any two empty regions are equal. EmptyRgn tests emptiness. | I-185; QD-58 |
| R-9 | OpenRgn records the lines and framed shapes (except arcs) drawn until CloseRgn as an infinitely thin outline, and hides the pen. Opening a second region or polygon is not allowed. [DOC85] SetPort during formation suspends it until the original port is set again. | I-181–182, I-190; QD-55–56, QD-63 |
| R-10 | FrameRgn draws inside the region, never outside it. PaintRgn, EraseRgn, InvertRgn (`_InverRgn`) and FillRgn work as for rectangles. [DOC85] FrameRgn is a CopyRgn, an InsetRgn and a DiffRgn. | I-186–187; QD-58–59 |

InsetRgn on a general region: a pixel stays when the box of pixels within dh
horizontally and dv vertically of it lies entirely inside the region, and
grows by the same box when the values are negative. This is the reading that
reproduces InsetRect on rectangles **[INF]**. When loops overlap during OpenRgn,
how they combine (union or parity) is not stated (QQ-10).

## 11. Pictures, bit transfer and customization (beyond tier 1)

- **Pictures** have a header of picSize (word), picFrame (rect) and data in an
  undocumented "compact representation" (I-158–159; QD-31–32). DrawPicture
  scales to the destination rectangle (I-190; QD-62).
  - [DOC85] Shrink the default clipRgn before OpenPicture, or playback may draw
    nothing (I-189–190).
  - The undocumented format is QQ-11.
- **CopyBits** transfers between any two bit maps in a source mode, scaling to
  fit dstRect, with the clipping in D-5 (I-188; QD-60–61).
  - [DOC85] The source must use at most half the available stack (a rule of
    thumb is 3K).
  - [DOC85] For overlapping ports, use global coordinates with screenBits as
    both source and destination.
  - The scaling algorithm is not documented (QQ-7).
- **Customization**: `grafProcs` points to 13 bottleneck routines, and SetStdProcs
  fills in the standard ones (I-197–200; QD-70–73); see callback catalog group
  C7.
  - **[DIFF]** StdText's numer and denom are Point (1985) or INTEGER (3/2/83,
    whose prose still uses numer.v and numer.h) (I-198; QD-71).
  - When the verb is fill, the pattern is in fillPat (I-198; QD-71).
- **Random** returns a uniform pseudo-random integer from randSeed, which
  InitGraf sets to 1 (I-194–195; QD-67).
  - **[DIFF]** Range −32767..32767 (1985) or −32768..32767 (3/2/83).
  - The sequence is not documented (QQ-12).
- **GetPixel** reports the pixel below and right of a point, which may belong
  to another port (I-195; QD-68).
- **StuffHex** writes hex digits into any structure without range checking
  (I-195; QD-68).
- **Calling convention** **[DIFF]**: 1985 traps, with the stack-based Toolbox
  convention (first-application interfaces). 3/2/83: JSR through a low-RAM jump
  table; QuickDraw may destroy A0, A1, D0, D1 and D2 and preserves the rest
  (QD-76).

## 12. Edition differences, collected

| Item | 1985 | 3/2/83 | Source |
| --- | --- | --- | --- |
| Coordinate range | −32767..32767 | −32768..+32767 | I-138; QD-7 |
| spExtra type, GrafPort size | Fixed; 108 bytes **[INF]** | INTEGER; 106 bytes **[INF]** | I-148; QD-18, QD-81 |
| Default clipRgn | (−32767,−32767)(32767,32767) | (−30000,−30000,30000,30000) | I-163; QD-35 |
| Maximum pen size | (30000,30000) | (32767,32767) | I-151; QD-21 |
| txSize 0 | 12-point system size; sizes 1–127 | Font Manager picks the size nearest the system size | I-153; QD-25 |
| Characters per font | 255 | 256 | I-152; QD-23 |
| Arrow hot spot | (1,1) | (0,0) | I-147; QD-17 |
| Random range | −32767..32767 | −32768..32767 | I-194; QD-67 |
| StdText numer, denom | Point | INTEGER | I-198; QD-71 |
| Calling | trap | JSR via jump table | first-application interfaces; QD-76 |
| screenBits | "The entire screen" | (0,0,512,342) | I-163; QD-34 |
| RectInRgn may answer by bounding box | stated | not stated | I-185; QD-58 |
| Cross-manager port, origin and clip preservation | stated | not stated | I-165–167; QD-36–38 |
| Outline and shadow together | not restricted | "either outline or shadow" | I-153; QD-24 |
| Cursor undefined before InitCursor; level 0 at boot | not stated | stated | QD-39 |

## 13. Implications for ClasSICK [ENG]

1. Build the QuickDraw core in `core/graphics` on SPEC-0001's 1-bit surfaces,
   which already match B-1. Do not use guest pointers.
2. Expose GrafPort, BitMap, Region header, Cursor, Pattern, PenState and
   FontInfo as typed guest records in the interface registry, with the layout
   chosen under QK-1.
3. Define clipping as an intersection of pixel sets (D-2) and the transfer modes
   as the Boolean table (section 8). Both can be checked exhaustively.
4. Use an original region representation whose only public parts are rgnSize
   and rgnBBox (R-2, R-3), with the canonical empty region (R-4) and exact set
   operations.
5. Keep the edition choices (section 12) in one profile table, so a later
   observation changes data rather than code.
6. ClasSICK's Window, Control, Menu and Dialog Managers must obey the
   cross-manager rules in section 5.
7. Text depends on a font contract. Placement rules T-1 to T-4 can be tested
   now with an original test font in an engineering format.

## 14. Decisions for the implementation lead

| ID | Decision | Recommendation |
| --- | --- | --- |
| QK-1 | GrafPort layout for the planned 512 × 342 engineering profile (FA-4) | The 1985 layout (108 bytes, Fixed spExtra). The 3/2/83 chapter describes pre-release ROM 2.1, while 1985 describes ROM 105, which I-4 names for both the 128K and 512K. Keep 106 bytes only as a documented alternative until QQ-1 is observed. |
| QK-2 | Default clipRgn, coordinate limits, pen limit, txSize 0, Random range | Follow 1985 with QK-1, all in the profile table |
| QK-3 | Pattern origin (P-3) | The literal portRect top-left reading, behind one parameter, until QQ-2 is observed |
| QK-4 | What a hidden pen suppresses | All drawing in the port, not only lines and frames. I-189 says no drawing occurs while a picture is open, and pictures record every drawing call. Apply it off screen too until QQ-4 says otherwise. |
| QK-5 | RectInRgn | Exact. It satisfies both editions. |
| QK-6 | CopyBits and portRect | Follow D-5 literally (no portRect clip) until QQ-6 is observed |
| QK-7 | Undocumented pixel shapes (slanted lines, ovals, arcs, scaling) | Original algorithms with stated invariants: inside the rectangle, symmetry, end points. Record them as ClasSICK's own, not as parity. |
| QK-8 | Picture data | Defer DrawPicture of foreign data until QQ-11 has an eligible answer. Pictures recorded by ClasSICK itself may use an original format. |
| QK-9 | When the visRgn applies (D-3) | Treat a port as on screen when its portBits.baseAddr equals screenBits.baseAddr, and apply the visRgn only then, until QQ-5 is observed |

## 15. Open questions

| ID | Question |
| --- | --- |
| QQ-1 | Which GrafPort layout the January 1984 ROM used (106 or 108 bytes). Observable through field offsets that 1984 applications read or write. |
| QQ-2 | Pattern origin: local coordinates, portRect top-left, or the bit image itself |
| QQ-3 | Whether the style bits are at GrafPort offset 70 or 71 |
| QQ-4 | Which operations a negative pnVis suppresses, and whether it applies to off-screen bit maps |
| QQ-5 | How "not displayed on the screen" is decided for the visRgn (D-3) |
| QQ-6 | Whether CopyBits into the current port is clipped to portRect |
| QQ-7 | Pixel sets for slanted lines, ovals, rounded rectangles, arcs, and CopyBits scaling |
| QQ-8 | Whether fgColor and bkColor change drawing on the 1-bit screen |
| QQ-9 | Exact style synthesis (bold repetitions, italic skew, underline position and thickness, outline, shadow, condense, extend) |
| QQ-10 | How overlapping loops combine in OpenRgn |
| QQ-11 | The picture data format, needed to read 'PICT' data from 1984 applications through the Clipboard, Scrapbook and resources |
| QQ-12 | Random's sequence from a given seed |
| QQ-13 | Arithmetic past the coordinate range (OffsetRect, InsetRect, region offsets) |

QQ-1–QQ-8, QQ-10 and QQ-12 can be settled by black-box observation on owner-held
1984 hardware with an original probe application. That needs a reviewed probe
plan and the owner's go-ahead. QQ-9 and QQ-11 may also be answered by later
published Apple documentation, if the owner registers it as a source.

## 16. Citation verification

Text came from poppler `pdftotext -layout` 24.02.0 of both verified PDFs.

- The printed page number of every page cited above was matched against its
  PDF page using the mappings in the source table. That means the 1985 footer
  "I-n" and the 3/2/83 running header with its page number and the 3/2/83 date
  footer.
- Checked as page images:
  - 1985: I-139 (point count), I-147 (cursor table, arrow hot spot), I-151 (pen size, pattern
    alignment), I-152 (style bits), I-163 (OpenPort table), I-210 (style
    constants) and I-212 (GrafPort field sizes);
  - 3/2/83: QD-7 (coordinate range), QD-17 (arrow hot spot), QD-18 (GrafPort
    record), QD-35 (OpenPort table), QD-71 (StdText) and QD-81 (summary
    GrafPort).
- Offsets, sizes and pixel-set formulas marked **[INF]** were recomputed by hand
  from the cited field sizes and rules.
