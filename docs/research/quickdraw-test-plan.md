# QuickDraw drawing model — test plan draft, 2026-10-13

Research draft prepared by Claude for the implementation lead, companion to the
[QuickDraw drawing model draft](quickdraw-draft.md). It assigns no stable
identifiers, changes no code and is not committed. Rule and decision references
(G-5, D-2, QK-3 and so on) point to that draft. Expected results assume the
draft's recommended decisions (QK-1 to QK-9); rows naming a decision change if
the lead decides otherwise.

Every expected value below is small enough to recheck by hand from the rule it
cites. Rectangles are written (left, top, right, bottom) and points (h, v), as
in the draft. Pixel grids use `#` for a black bit and `.` for a white bit. Grids show
x increasing to the right and y increasing downward, both starting at 0, in the
bit image's own (global) coordinates.

## 1. Fixture and oracle rules

- **Original data only.** Bit images, patterns, cursors and fonts are invented
  for the tests. No Apple pattern, cursor, icon, font, picture, sample program
  or screen image is copied, converted or used as a model. The manuals' example
  values (the striped StuffHex string, the barbell, the triangle) are not used.
- **Small bit maps.** Most tests use a 16 × 8 bit map (rowBytes 2, 16 bytes)
  or a 16 × 10 one (20 bytes), allocated by the test, with bounds starting at
  (0,0) unless stated. Each test states the starting contents: all white
  (zeros) or all black (ones).
- **Test patterns.**
  - `TP0` is all zeros.
  - `TP1` sets only the top-left bit of the tile: bytes `80 00 00 00 00 00 00 00`.
  - `TP8` is all ones.

  `TP1` reveals the pattern origin directly.
- **Test font.** Tests needing text use an original engineering font whose only
  defined property here is its character widths: `A` = 6, `B` = 7, space = 4.
  Its format and glyphs belong to the font contract, so these tests check pen
  movement and widths only.
- **Independent oracle.** Tests compute expected pixel sets from a separate
  per-pixel predicate written from the cited rules, for example "in r and
  outside the inner rectangle". They must not use the implementation's own
  helpers. Region tests compare against a plain set-of-pixels model.
- **Profile.** Unless a row says otherwise, the profile is the planned
  512 × 342 engineering profile (FA-4) with the 1985 choices in QK-1 and QK-2.
  Passing these tests shows conformance to ClasSICK's contract, not historical
  qualification.

## 2. Geometry and calculations (no drawing)

| ID | Call | Expected | Rule |
| --- | --- | --- | --- |
| QT-01 | PtInRect((3,3), (0,0,4,4)) | TRUE | G-5 |
| QT-02 | PtInRect((4,0), (0,0,4,4)) | FALSE | G-5 |
| QT-03 | PtInRect((0,4), (0,0,4,4)) | FALSE | G-5 |
| QT-04 | EmptyRect((5,5,5,9)) and EmptyRect((0,9,4,3)) | TRUE, TRUE | G-6 |
| QT-05 | EqualRect((5,5,5,5), (0,0,0,0)) | FALSE | EqualRect, G-6 |
| QT-06 | SectRect((0,0,10,10), (10,0,20,10)) | FALSE; destination (0,0,0,0) | SectRect |
| QT-07 | SectRect((0,0,10,10), (5,5,20,20)) with the destination also the first source | TRUE; (5,5,10,10) | SectRect |
| QT-08 | InsetRect((0,0,4,4), 2, 0) | (0,0,0,0) (width becomes 0) | InsetRect |
| QT-09 | InsetRect((0,0,4,4), −1, −1) | (−1,−1,5,5) | InsetRect |
| QT-10 | UnionRect((0,0,2,2), (5,5,6,6)) | (0,0,6,6) | UnionRect |
| QT-11 | Pt2Rect((7,1), (2,5)) | (2,1,7,5) | Pt2Rect |
| QT-12 | OffsetRect((1,2,3,4), 10, −2) | (11,0,13,2) | OffsetRect |
| QT-13 | AddPt((1,2) as src, (10,20) as dst); SubPt((1,2), (10,20)) | dst (11,22); dst (9,18) | AddPt, SubPt |
| QT-14 | ScalePt((1,1), src (0,0,10,10), dst (0,0,2,2)) | (1,1), the documented minimum | ScalePt [DOC85] |
| QT-15 | Port with bounds (−20,−40,492,302): LocalToGlobal((0,0)); GlobalToLocal((20,40)) | (20,40); (0,0) | LocalToGlobal |

PtToAngle, MapPt and UnionRect with an empty input wait for QQ-13 and the lead's
rounding choices; record the chosen results as ClasSICK behavior, not as
historical parity.

## 3. Ports and their defaults

| ID | Scenario | Expected | Rule |
| --- | --- | --- | --- |
| QT-20 | InitGraf; then thePort | NIL; randSeed 1 | Port routines |
| QT-21 | OpenPort on a 512 × 342 screenBits | Every field as the 1985 column of "Initial values"; clipRgn rectangle (−32767,−32767,32767,32767); visRgn rectangle (0,0,512,342); thePort is the new port | Section 5 table, QK-2 |
| QT-22 | Same, 3/2/83 alternative profile (only if the lead keeps it) | clipRgn (−30000,−30000,30000,30000); record 106 bytes | QK-1 |
| QT-23 | Change pen and text fields, then InitPort | All fields back to defaults; region handles unchanged | InitPort |
| QT-24 | Port P with bounds and portRect (0,0,16,8): SetOrigin(10,20) | portRect (10,20,26,28), and bounds and visRgn offset by the same (10,20); clipRgn and pnLoc unchanged | SetOrigin |
| QT-25 | After QT-24: EraseRect((10,20,12,21)) on an all-black 16 × 8 map | Pixels (0,0) and (1,0) white, rest black | SetOrigin, G-5 |
| QT-26 | PortSize(5,3) on a port with portRect (2,2,10,10) | portRect (2,2,7,5); clip, visRgn and bounds unchanged | PortSize |
| QT-27 | MovePortTo(3,2) on a port with bounds (0,0,16,10) and portRect (0,0,16,10) | portRect (3,2,19,12); bounds, clip and visRgn unchanged | MovePortTo |
| QT-28 | SetClip(r1), then change r1 | clipRgn unchanged by the later change; handle unchanged | SetClip |
| QT-29 | Call every ClasSICK Toolbox entry implemented so far with a port P current, origin (5,5) and clipRgn C | Afterwards thePort is P, the origin is (5,5) and the clipRgn equals C | Cross-manager rules [DOC85] |

QT-29 is a standing regression check that every new manager must pass.

## 4. Clipping

| ID | Scenario | Expected | Rule |
| --- | --- | --- | --- |
| QT-30 | 16 × 8 all black. Bounds (0,0,16,8), portRect (1,1,15,7), visRgn rectangle (4,0,16,8), clipRgn rectangle (0,0,8,8). EraseRect((−100,−100,100,100)) | grid K1 | D-2 |
| QT-31 | Same port, MoveTo(0,0), LineTo(200,0) | No pixel changes; GetPen gives (200,0) | D-4 |
| QT-32 | Off-screen 16 × 8 bit map (baseAddr not screenBits.baseAddr), port visRgn set to the empty region, EraseRect over everything | Under QK-9 the visRgn is ignored off screen, so every pixel in portRect ∩ clipRgn changes. Repeat on the screen bit map: nothing changes. | D-3, QK-9 |

Grid K1 (white pixels after QT-30; every other pixel stays black):

```
................
....####........
....####........
....####........
....####........
....####........
....####........
................
```

## 5. The pen and rectangle drawing

All on a 16 × 8 map (only the left 12 columns shown; the rest stay white), all
white at the start, pen pattern black, patCopy, unless stated.

| ID | Scenario | Expected | Rule |
| --- | --- | --- | --- |
| QT-40 | FrameRect((2,1,10,6)), pen (1,1) | grid F1 | N-9, FrameRect set |
| QT-41 | FrameRect((2,1,10,6)), pen (2,1) | grid F2 | N-9 |
| QT-42 | FrameRect((2,1,6,4)), pen (3,2): inner rectangle empty | grid F3 (all of r) | FrameRect set |
| QT-43 | FrameRect((5,5,5,9)) (empty) | No change | G-6 |
| QT-44 | PaintRect((2,1,10,6)) | Every pixel in r black | N-8 |
| QT-45 | Map all black; EraseRect((2,1,10,6)) with pnPat white and pnMode patXor | Every pixel in r white; pen pattern and mode ignored | N-8 |
| QT-46 | InvertRect((0,0,4,1)) twice | Original image restored | N-8 |
| QT-47 | MoveTo(2,3); LineTo(8,3), pen (2,2) | grid L1; pen at (8,3) | Line rule |
| QT-48 | MoveTo(9,1); LineTo(9,4), pen (1,1) | grid L2 | Line rule |
| QT-49 | PenSize(−1,3); FrameRect((2,1,10,6)) | pnSize (0,0); no change | N-2 |
| QT-50 | PenMode(srcOr); FrameRect((2,1,10,6)) | No change | N-3 |
| QT-51 | PenMode(−1); FrameRect | No change | N-3 |
| QT-52 | HidePen; FrameRect; PaintRect; DrawString | No change (QK-4); pen still moves for DrawString | N-4, QK-4 |
| QT-53 | HidePen, HidePen, ShowPen ×3; then FrameRect | pnVis 1; the frame is drawn | N-4 |
| QT-54 | GetPenState; change everything; SetPenState | Location, size, mode and pattern restored; pnVis unaffected | N-5 |
| QT-55 | PenNormal after PenSize(4,4), PenMode(patXor), PenPat(TP1), MoveTo(7,7) | Size (1,1), patCopy, black; location (7,7) | N-5 |

Grids (12 columns × 7 rows):

```
F1              F2              F3              L1              L2
............    ............    ............    ............    ............
..########..    ..########..    ..####......    ............    .........#..
..#......#..    ..##....##..    ..####......    ............    .........#..
..#......#..    ..##....##..    ..####......    ..########..    .........#..
..#......#..    ..##....##..    ............    ..########..    .........#..
..########..    ..########..    ............    ............    ............
............    ............    ............    ............    ............
```

Slanted lines (QQ-7): test only what N-7 fixes. Both end-point pen rectangles
are drawn, no pixel lies outside the bounding rectangle of the two pen
rectangles, and the pen ends at the destination. Record exact pixel sets as
ClasSICK's own golden images.

## 6. Transfer modes

For every mode, draw one pixel with pattern bit s onto destination bit d. Use
PaintRect with `TP8` or `TP0` for pattern modes, and CopyBits from a one-pixel
source for source modes. Expected d′:

| Mode | s=0, d=0 | s=0, d=1 | s=1, d=0 | s=1, d=1 |
| --- | --- | --- | --- | --- |
| srcCopy, patCopy | 0 | 0 | 1 | 1 |
| srcOr, patOr | 0 | 1 | 1 | 1 |
| srcXor, patXor | 0 | 1 | 1 | 0 |
| srcBic, patBic | 0 | 1 | 0 | 0 |
| notSrcCopy, notPatCopy | 1 | 1 | 0 | 0 |
| notSrcOr, notPatOr | 1 | 1 | 0 | 1 |
| notSrcXor, notPatXor | 1 | 0 | 0 | 1 |
| notSrcBic, notPatBic | 0 | 0 | 0 | 1 |

(Section 8 of the draft; 1 = black.) These are QT-60 to QT-75, one per mode.

## 7. Pattern placement

| ID | Scenario | Expected | Rule |
| --- | --- | --- | --- |
| QT-80 | 16 × 8 white. Port bounds (0,0,16,8). SetOrigin(3,2); PenPat(TP1); PaintRect(thePort^.portRect) | Under QK-3 (portRect top-left): black at (0,0) and (8,0). Local-origin reading: (5,6) and (13,6). Bit-image reading: same as QK-3. | P-1, P-3 |
| QT-81 | 16 × 10 white. Port bounds (0,0,16,10). MovePortTo(3,2); PortSize(13,8); PenPat(TP1); PaintRect(thePort^.portRect) | Under QK-3: black at (3,2) and (11,2). Local-origin and bit-image readings: (8,8) only. | P-3 |
| QT-82 | Two adjacent PaintRects with TP1 in one port: (0,0,8,8) then (8,0,16,8) | Same pixels as one PaintRect((0,0,16,8)) | P-3 (blending) |

QT-80 and QT-81 together separate all three readings of P-3. Keep both, and
switch only their expected values when QQ-2 is settled.

## 8. Regions

The model is a plain set of pixels. Each row also checks rgnSize and rgnBBox.

| ID | Scenario | Expected | Rule |
| --- | --- | --- | --- |
| QT-90 | NewRgn | Empty; rgnBBox (0,0,0,0); rgnSize 10 | R-2, R-4 |
| QT-91 | SetRectRgn(rgn, 5,5,3,9) | Empty; (0,0,0,0); rgnSize 10 | R-4 |
| QT-92 | RectRgn((1,2,5,6)) | rgnBBox (1,2,5,6); rgnSize 10 | R-2 |
| QT-93 | UnionRgn((0,0,4,4), (2,2,6,6)) | grid R1; bbox (0,0,6,6); rgnSize greater than 10 **[INF]** | R-6 |
| QT-94 | XorRgn of the same two | grid R2 | R-6 |
| QT-95 | DiffRgn(A = (0,0,4,4), B = (2,2,6,6)) | grid R3; bbox (0,0,4,4) | R-6 |
| QT-96 | DiffRgn(A, A), XorRgn(A, A) | Empty, canonical (0,0,0,0), rgnSize 10 | R-4 |
| QT-97 | SectRgn of (0,0,2,2) ∪ (6,6,8,8) with (3,3,5,5) | Empty, canonical | R-4, R-6 |
| QT-98 | Each set operation with the destination equal to source A, then to source B | Same results as with a separate destination | R-6 |
| QT-99 | RectInRgn((3,3,5,5), (0,0,2,2) ∪ (6,6,8,8)) | FALSE (QK-5 exact); the bounding boxes intersect | R-7 |
| QT-100 | PtInRgn((5,5), R1 region); PtInRgn((6,5), R1 region) | TRUE; FALSE | R-7 |
| QT-101 | EqualRgn(NewRgn, an empty DiffRgn result) | TRUE | R-8 |
| QT-102 | OffsetRgn(R1 region, 10, −3) | Same shape; bbox (10,−3,16,3) | R-5 |
| QT-103 | InsetRgn(RectRgn((0,0,8,8)), 2, 3) | Rectangle (2,3,6,5), same as InsetRect | R-5 |
| QT-104 | InsetRgn(L, 1, 1) with L = (0,0,8,4) ∪ (0,0,4,8) | grid R4b **[INF]** | R-5, draft inset reading |
| QT-105 | FrameRgn(R1 region), pen (1,1) | Pixels of R1 minus InsetRgn(R1,1,1); never outside R1 | R-10 |
| QT-106 | OpenRgn; FrameRect((0,0,4,4)); FrameRect((2,2,6,6)); CloseRgn | Depends on QQ-10 (union or parity). Record the chosen result. | R-9 |

Grids (8 × 8):

```
R1 union    R2 xor      R3 A-B      R4 L        R4b inset L
####....    ####....    ####....    ########    ........
####....    ####....    ####....    ########    .######.
######..    ##..##..    ##......    ########    .######.
######..    ##..##..    ##......    ########    .##.....
..####..    ..####..    ........    ####....    .##.....
..####..    ..####..    ........    ####....    .##.....
........    ........    ........    ####....    .##.....
........    ........    ........    ####....    ........
```

## 9. Text placement (widths only)

With the test font, pen at (10,20) and plain style:

| ID | Scenario | Expected | Rule |
| --- | --- | --- | --- |
| QT-110 | CharWidth('A'), CharWidth(' ') | 6, 4 | T-4 |
| QT-111 | StringWidth('AB A') | 23 | T-4 |
| QT-112 | DrawString('AB A') | Pen at (33,20); v unchanged | T-1, T-3 |
| QT-113 | SpaceExtra(2.0 as Fixed); CharWidth(' '); StringWidth('AB A') | 6; 25 | T-4, T-8 |
| QT-114 | DrawText of bytes 1–2 of 'AB A' (firstByte 1, byteCount 2) | Pen moves by 7 + 4 = 11 | T-3 |
| QT-115 | TextMode default; draw 'A' twice at the same pen location | Second drawing ORs (srcOr); no pixel cleared | T-6 |
| QT-116 | TextSize(0); GetFontInfo | Font Manager uses the 12-point system size (1985 profile) | T-7 |

Fractional spExtra (for example 0.5) is described only as an "average"
(T-8). Record ClasSICK's accumulation rule as its own behavior.

## 10. Cursor

| ID | Scenario | Expected | Rule |
| --- | --- | --- | --- |
| QT-120 | InitCursor | Level 0; arrow; visible | C-4 |
| QT-121 | HideCursor ×2; ShowCursor; ShowCursor; ShowCursor | Levels −2, −1, 0, 0; visible only at 0 | C-4 |
| QT-122 | ObscureCursor; then a mouse move | Hidden, then visible; level stays 0 | C-4 |
| QT-123 | SetCursor while hidden; ShowCursor | The new image appears only when shown | C-4 |
| QT-124 | Composite an original test cursor over a known background | The four data/mask cases of C-2, pixel by pixel | C-2 |
| QT-125 | Draw into an off-screen bit map while the cursor is visible | No cursor pixels appear in it | C-3 |

## 11. Guest records and 68000 calls (after trap binding)

- **QT-130 record layout.** An original 68000 test program opens a port and
  reads each GrafPort field at the offsets in the draft's layout table.
  - QK-1 profile: 108 bytes, grafProcs at 104.
  - Also: BitMap 14 bytes, Cursor 68 bytes, PenState 18 bytes.
  - The interface registry records the same offsets, and an independent check
    compares the two.
- **QT-131 tier-1 sequence.** InitGraf, OpenPort on an off-screen 64 × 32 bit
  map, EraseRect(portRect), FrameRect((4,4,60,28)), MoveTo(8,20),
  DrawString('AB'). Check:
  - the frame pixels against the oracle;
  - the pen at (21,20);
  - no pixel outside the frame and glyph boxes changes.

  Glyph pixels are checked once the font contract exists.

## 12. Observation probes (gated, later)

These settle open questions by black-box observation. They need a reviewed
probe plan and the owner's go-ahead, and run only on owner-held 1984 hardware
with an original probe application. Record only coordinates, widths, counts
and pixel positions produced by the probe's own drawing. Never record glyph
bitmaps, cursor images or other Apple artwork.

| Probe | Settles | Method |
| --- | --- | --- |
| OB-1 | QQ-1 | Read thePort^ fields at both candidate offsets after ForeColor/BackColor and SetStdProcs |
| OB-2 | QQ-2 | QT-80 and QT-81 run through the real QuickDraw; read pixels with GetPixel |
| OB-3 | QQ-3 | TextFace([bold]); read both bytes at offset 70 |
| OB-4 | QQ-4, QQ-5 | QT-52 and QT-32 on and off screen |
| OB-5 | QQ-6 | CopyBits into a port whose portRect is smaller than its bounds |
| OB-6 | QQ-7 | Slanted lines and small ovals; record pixel positions |
| OB-7 | QQ-8 | ForeColor(whiteColor); PaintRect on the screen |
| OB-8 | QQ-10 | QT-106 |
| OB-9 | QQ-12 | First 16 values of Random after randSeed := 1 |

## 13. Coverage summary

| Draft section | Tests |
| --- | --- |
| 2 Geometry | QT-01 to QT-15 |
| 5 GrafPort and ports | QT-20 to QT-29, QT-130 |
| 6 Clipping | QT-30 to QT-32 |
| 7 Pen and shapes | QT-40 to QT-55 |
| 8 Transfer modes | QT-60 to QT-75 |
| 4 Patterns | QT-80 to QT-82 |
| 10 Regions | QT-90 to QT-106 |
| 9 Text | QT-110 to QT-116 |
| 4 Cursors | QT-120 to QT-125 |
| Tier-1 integration | QT-131 |
| Open questions | OB-1 to OB-9 |

Not covered here: ovals, rounded rectangles, arcs, polygons, pictures and
CopyBits scaling. They wait for QK-7 and QK-8.
