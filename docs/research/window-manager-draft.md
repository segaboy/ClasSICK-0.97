# Window Manager for the first application — research draft, 2026-10-14

Research draft prepared by Claude at the owner's request, for lead review. It is
not a specification, assigns no stable identifiers, changes no code and is not
committed. Temporary labels: WQ-n for open questions and WK-n for proposed
engineering decisions. The companion [test plan](window-manager-test-plan.md)
describes cases only.

Scope: what an original ClasSICK Window Manager needs for the tier-1 routines in
[first-application-interfaces.md](first-application-interfaces.md) —
InitWindows, NewWindow, GetNewWindow, CloseWindow, DisposeWindow, SelectWindow,
FrontWindow, FindWindow, TrackGoAway, DragWindow, BeginUpdate and EndUpdate —
plus the documented machinery they depend on: the window record and list, the
regions, update and activate events, the window definition function interface,
the 'WIND' template and the Window Manager globals. Trap words, stack frames
and memory-movement flags are already in that record and the
[dispatch profiles](first-application-dispatch-profiles.md); they are not
repeated. Re-entry paths (DeskHook, DragHook, picture bottlenecks) were mapped
by the [re-entry review](reentry-event-package-lead-review.md) and are only
cross-referenced.

Checked repository state: `C:\Repos\ClasSICK-0.97` at HEAD `33e203f`.

## Sources, identity and labels

| Source | Identity | Pages used |
| --- | --- | --- |
| **SRC-0071**, *Inside Macintosh* I–III (1985) | 19,245,372 bytes; SHA-256 `b65fe8ef…1d97`; 1,284 pages | Window Manager chapter I-267–308 (PDF = page + 10); also I-86, I-91, I-253, I-341 and Appendix D III-227–231 (PDF = page + 1003) |
| **SRC-0068**, Promotional Edition (March 1985) | 53,888,388 bytes; SHA-256 `92490207…b237`; 1,326 pages | Window Manager chapter WM-1–51, footer "5/30/84 Rose-Davis", WM-n = PDF n + 408; Menu Manager MN-4 (PDF 500, 9/24/84); Toolbox Event Manager front matter (PDF 376, 11/19/84) |

The whole Window Manager chapter of each edition was read in extracted text and
compared passage by passage; printed headers and footers were matched to the
mappings above. No page image was needed for a disputed table in this draft.

Labels: **[BOTH]**, **[DOC85]**, **[DOCPE]** (5/30/84 chapter unless another
date is given), **[DIFF]**, **[INF]**, **[ENG]**, **[OPEN]**, as in earlier
drafts.

The PE chapter is dated 5/30/84, after the January 1984 release, and the 1985
book describes the May 1984 System file. Neither proves January 1984 behavior.
No Apple code, resource, ROM, emulator source or excluded draft was used. The
chapters show Pascal declarations, equates and two short call sequences; only
field names, widths, constants and prose rules were used. Window artwork is not
described beyond the dimensions the text states.

## 1. Findings in short

1. **The window record's field order and types agree in both editions**
   [BOTH] (I-276; WM-12). Its offsets are not printed. They follow from the
   Pascal packing rules (I-86) **after** the GrafPort, so every offset inherits
   the open QuickDraw question QK-1/2 (108 or 106 bytes). The 48-byte tail
   after the port is fixed (section 2.1).
2. **Visible and hilited are stored as 255, not 1** [BOTH] (I-276; WM-13). A
   BOOLEAN is "Boolean value in bit 0" (I-86), so readers must test for
   nonzero.
3. **Activate events change between editions** [DIFF]. The 5/30/84 chapter
   sets an activeFlag and a **changeFlag** bit (application to system window
   or back) in the modifiers (WM-17). The 11/19/84 Event Manager draft says the
   changeFlag bit "is no longer documented; it's unreliable and should not be
   used" (PDF 376). The 1985 book documents only activeFlag (I-253, I-279).
4. **The 1985 book adds behavior the 5/30/84 chapter lacks** [DIFF]:
   - NewWindow and GetNewWindow return NIL when the definition function or
     template can't be read, and GetNewWindow releases the template (I-283).
   - BeginUpdate nesting rules and the SaveVisRgn global (I-293).
   - DragHook is called by TrackGoAway and GrowWindow too (I-288, I-290).
   - the desktop pattern resource ID 16 (I-281).
   - the inactive size box is erased (I-287, I-302).
   - title truncation depends on the close box (I-283).
5. **Several documented results disagree outright** [DIFF]:
   - **PinRect:** 1985 returns right − 1 and bottom − 1 for points beyond
     those edges and notes an edge-case error (I-293–294); 5/30/84 returns the
     edge coordinates themselves (WM-33).
   - **DragGrayRgn** released outside the slop rectangle: 1985 says "both
     words contain −32768 ($8000)" (I-294); 5/30/84 says it "returns −32768
     ($8000)" (WM-34).
   - **InvalRect and ValidRect:** 1985 clips the rectangle to the content
     region (I-291–292); 5/30/84 states it "lies within" the content region
     (WM-31–32).
   - **DragHook:** 1985 has DragGrayRgn call it after any actionProc (I-295);
     5/30/84 has DragWindow pass it as DragGrayRgn's actionProc (WM-29).
   - **Erasing:** 1985 erases with the background pattern and paints the
     desktop with the desktop pattern (I-296–297); 5/30/84 paints white and
     gray (WM-36).
6. **Update events are produced by a front-to-back scan** [BOTH] (I-296;
   WM-35). CheckUpdate draws windowPic pictures itself and keeps scanning; the
   first visible window with a non-empty update region and no picture becomes
   the update event.
7. **Activate events come in a fixed order** [BOTH]: deactivate first, then
   activate (I-279; WM-17). Pending events are visible in CurDeactive and
   CurActivate and can be cancelled by clearing them (I-280; WM-18).
8. **FindWindow's part codes are the definition function's hit codes plus 2**
   [INF] (I-287, I-300; WM-27, WM-40): wInContent 1 → inContent 3, wInDrag 2 →
   inDrag 4, wInGrow 3 → inGrow 5, wInGoAway 4 → inGoAway 6.
9. **TrackGoAway and DragWindow are modal loops** [BOTH]: each "keeps control
   until the mouse button is released" (I-288–289; WM-27–28). An original
   implementation needs a mouse-input contract and a budget, not just a trap
   service.

## 2. Verified data structures

### 2.1 WindowRecord [BOTH]

Field order and Pascal types from I-276 and WM-12 (WM-12 types controlList as
Handle, 1985 as ControlHandle). Offsets are **[INF]**: I-86 gives INTEGER 2
bytes, BOOLEAN 1 byte, pointers and handles 4 bytes, with padding only before
a field longer than one byte that would start on an odd address. P is the
GrafPort size.

| Field | Type | Offset from the port end | With P = 108 | With P = 106 |
| --- | --- | --- | --- | --- |
| port | GrafPort | — | 0 | 0 |
| windowKind | INTEGER | +0 | 108 | 106 |
| visible | BOOLEAN | +2 | 110 | 108 |
| hilited | BOOLEAN | +3 | 111 | 109 |
| goAwayFlag | BOOLEAN | +4 | 112 | 110 |
| spareFlag | BOOLEAN | +5 | 113 | 111 |
| strucRgn | RgnHandle | +6 | 114 | 112 |
| contRgn | RgnHandle | +10 | 118 | 116 |
| updateRgn | RgnHandle | +14 | 122 | 120 |
| windowDefProc | Handle | +18 | 126 | 124 |
| dataHandle | Handle | +22 | 130 | 128 |
| titleHandle | StringHandle | +26 | 134 | 132 |
| titleWidth | INTEGER | +30 | 138 | 136 |
| controlList | ControlHandle | +32 | 140 | 138 |
| nextWindow | WindowPeek | +36 | 144 | 142 |
| windowPic | PicHandle | +40 | 148 | 146 |
| refCon | LONGINT | +44 | 152 | 150 |
| (size, "windowSize") | — | +48 | 156 | 154 |

Field meanings [BOTH unless marked] (I-276–277; WM-13–14):

- **windowKind:** negative = system window, holding the desk accessory's
  reference number; dialogKind = 2; userKind = 8, set by NewWindow; an
  application may use values above 8. **[DIFF]** 1985: "values 0, 1, and 3
  through 7 are reserved"; 5/30/84: "1 through 7 are reserved for system use".
- **visible, hilited:** TRUE stored as 255 (I-276; WM-13).
- **goAwayFlag:** with hilited, tells the definition function to draw a
  go-away region.
- **strucRgn, contRgn, updateRgn:** region handles, all in global coordinates
  (I-277; WM-13).
- **windowDefProc:** handle to the definition function, with the variation
  code in its high-order byte (I-277, I-298; WM-13, WM-37).
- **dataHandle:** reserved for the definition function, which may store up to
  four bytes directly; the rounded-corner function stores its diameters there.
- **titleHandle, titleWidth:** title string handle; title width in pixels in
  the system font and size, computed by the Window Manager.
- **nextWindow:** next window behind; NIL for the rearmost. WindowList points
  to the first; any window in the list may be invisible.
- **windowPic:** picture to draw instead of generating update events; NIL
  normally.
- **refCon:** the application's 32-bit value.
- **[DOCPE]** WM-13 and WM-38 say an application can include its own
  definition function in its code and store a handle to it in windowDefProc.
  The 1985 book doesn't repeat this.

### 2.2 Window definition IDs and standard types [BOTH]

- Window definition ID = 16 × resource ID + variation code; the resource is
  'WDEF' with that ID (I-298; WM-37–38).
- Standard IDs: documentProc 0, dBoxProc 1, plainDBox 2, altDBoxProc 3,
  noGrowDocProc 4, rDocProc 16; rDocProc + 1 … + 7 select corner diameters
  4, 6, 8, 10, 12, 20 and 24 (16 for rDocProc itself) (I-273–274; WM-8–10).
- Stated dimensions an original WDEF can honor:
  - **[DOC85]** a document window's title bar is 20 pixels high (I-269);
  - dBoxProc has "a two-pixel-thick border two pixels in from the edge";
    altDBoxProc has "a two-pixel-thick shadow instead of a border";
  - DrawGrowIcon's lines are 15 pixels in from the portRect's right and bottom
    (I-287; WM-26);
  - rounded-corner windows use FrameRoundRect with the listed diameters;
  - by convention a window can't be dragged so that less than a four-pixel
    square of its title bar stays visible (I-271; WM-6).
- Title text is in the system font and size; the Window Manager port is already
  set to them (I-300; WM-40).

### 2.3 'WIND' window template [BOTH]

From I-302 and WM-43:

| Bytes | Content |
| --- | --- |
| 8 | boundsRect, as for NewWindow (global coordinates) |
| 2 | procID |
| 2 | visible |
| 2 | goAwayFlag |
| 4 | refCon |
| n | title: length byte, then characters |

**[INF]** Each 2-byte BOOLEAN is "the same as" the parameter, and a BOOLEAN
parameter occupies 2 bytes with its value in bit 0 of the high-order byte
(I-91). The template's flags therefore read as TRUE when bit 8 of the word is
set. Whether other bit patterns occur is WQ-6.

### 2.4 Globals [BOTH unless marked]

Addresses from Appendix D (III-227–231); the PE gives sizes but no addresses
(WM-49).

| Global | Address | Meaning | Edition note |
| --- | --- | --- | --- |
| WindowList | $9D6 | First window in the list; "0 if using events but not windows" (III-231) | |
| SaveUpdate | $9DA | Word flag: whether to generate update events | |
| PaintWhite | $9DC | Word flag: whether to paint white (1985: erase) before an update event | |
| WMgrPort | $9DE | Window Manager port | |
| OldStructure, OldContent | $9E6, $9EA | Regions saved by SaveOld | **[DOC85]** |
| GrayRgn | $9EE | Desktop region | |
| SaveVisRgn | $9F2 | visRgn saved by BeginUpdate | **[DOC85]** |
| DragHook | $9F6 | Procedure called while dragging | 1985: during TrackGoAway, DragWindow, GrowWindow, DragGrayRgn, TrackControl and more (III-228); 5/30/84: "during DragWindow" |
| DragPattern | $A34 | 8-byte outline pattern | |
| DeskPattern | $A3C | 8-byte desktop pattern | |
| CurActivate, CurDeactive | $A64, $A68 | Windows to receive pending activate and deactivate events | |
| DeskHook | $A6C | Procedure for painting the desktop (D0 = 0) or handling desktop clicks (D0 = −1, A0 = event record) | |
| GhostWindow | $A84 | Window never considered frontmost | |

## 3. Regions, drawing and events

### 3.1 Region rules [BOTH]

- The content region is bounded by the portRect; for a document window it is
  the whole portRect (I-271; WM-6). The structure region is content plus frame.
- NewWindow sets the portRect's top left to (0,0). 5/30/84 says it does so by
  calling SetOrigin(0,0) (WM-21); 1985 just states the result and notes that
  portBits.bounds and visRgn move with it (I-282–283).
- **CalcVis:** visRgn = content region minus the structure region of every
  window in front (I-297; WM-36).
- **ClipAbove:** Window Manager port clipRgn = desktop ∩ current clipRgn minus
  the structure regions of all windows in front (I-296; WM-36).
- **SaveOld/DrawNew:** DrawNew updates (old structure XOR new structure) ∪
  (old content XOR new content), erasing it and, if asked, adding it to the
  update region (I-296; WM-36).
- **PaintOne:** draws the frame and erases any exposed content, adding it to the
  update region, clipped to the given region and to windows above; NIL means
  the desktop (I-296–297; WM-36). SaveUpdate and PaintWhite suppress the two
  steps (I-297; WM-17).
- The definition function computes regions only for visible windows and must
  not alter the window's clipRgn or visRgn (I-301; WM-41).

### 3.2 Update events [BOTH]

- The update region accumulates content areas needing redraw: newly exposed
  areas, SizeWindow growth (when asked) and InvalRect/InvalRgn (I-272, I-278;
  WM-7–8, WM-15).
- CheckUpdate, called by the Toolbox Event Manager, scans the list front to
  back for a **visible** window with a non-empty update region. A window with
  a picture is drawn and the scan continues; the first without one yields the
  update event (I-296; WM-35).
- BeginUpdate: visRgn := visRgn ∩ update region, then update region := empty.
  EndUpdate restores the visRgn (I-292–293; WM-32).
- **[DOC85]** Pascal callers can't nest BeginUpdate and EndUpdate; assembly
  callers can, by saving and restoring SaveVisRgn, which holds a copy of the
  original visRgn in global coordinates (I-293).
- NewWindow with visible TRUE draws the frame, then "generates an update event
  for the entire window contents" (I-283; WM-22). CloseWindow discards the
  window's update events (I-284; WM-23).

### 3.3 Activate events [BOTH unless marked]

- Each change between active and inactive generates an activate event whose
  message is the window pointer and whose modifiers' activeFlag says which
  (I-279; WM-17). Activate events have the highest priority (same pages).
- In a pair, the deactivate event comes first (I-279; WM-17).
- Routines that generate them: NewWindow placed in front (behind = −1),
  CloseWindow of the front window with another behind, SelectWindow,
  HideWindow of the front window, ShowWindow of an invisible front window,
  SendBehind of the active window, DragWindow and MoveWindow when they select
  (I-283–286, I-289; WM-22–25, WM-28).
- **[DIFF]** changeFlag (WM-17) versus its withdrawal (PDF 376, 11/19/84) and
  absence from 1985 (I-253).

### 3.4 Window definition function interface [BOTH]

FUNCTION MyWindow(varCode: INTEGER; theWindow: WindowPtr; message: INTEGER;
param: LONGINT): LONGINT, entry point at the beginning (I-298–299; WM-38).
The result is 0 unless stated.

| Message | Value | param | Result | Rules |
| --- | --- | --- | --- | --- |
| wDraw | 0 | 0 = whole frame; wInGoAway (4) = toggle go-away highlight only | — | Do nothing if not visible. Draw in the Window Manager port. Highlight if hilited; go-away region only if hilited and goAwayFlag. |
| wHit | 1 | Point in global coordinates, v in the high word, h in the low word | wNoHit 0, wInContent 1, wInDrag 2, wInGrow 3, wInGoAway 4 | Grow and go-away only if active; an inactive document window's close-box area returns wInDrag. wNoHit can mean inside the frame but outside the title bar. |
| wCalcRgns | 2 | — | — | From the portRect, in global coordinates; only sent for visible windows; must not alter clipRgn or visRgn |
| wNew | 3 | — | — | After the Window Manager initializes fields |
| wDispose | 4 | — | — | From CloseWindow and DisposeWindow |
| wGrow | 5 | Pointer to a rectangle in global coordinates | — | Draw the grow image with the port's pen pattern and mode, set to gray and notPatXor |
| wDrawGIcon | 6 | — | — | Draw the size box if active, otherwise the inactive form; nothing if the grow region is in the frame |

**[DIFF]** For wDrawGIcon on an inactive document window, 1985 draws the lines
"and erases the size box icon" (I-302); 5/30/84 draws "just the delimiting
lines" (WM-42), matching its DrawGrowIcon text "(again, without erasing
anything)" (WM-26).

## 4. Tier-1 routines

Effects are [BOTH] unless marked; edition notes are in section 5.

| Routine | Documented effects | Calls into | Events | Memory |
| --- | --- | --- | --- | --- |
| **InitWindows** | Creates the Window Manager port (whole screen as portRect, I-271); initializes GrayRgn to the desktop region, "a rounded-corner rectangle occupying the entire screen, minus the menu bar" (I-282); sets DeskPattern; paints the desktop; draws the empty menu bar (I-281; WM-20) | DeskHook on later desktop repaints (D0 = 0) | — | Port is a nonrelocatable block in the application heap (I-282; WM-20) |
| **NewWindow** | Allocates the record if wStorage is NIL; OpenPort defaults except the application font; portRect from boundsRect with top left (0,0); inserts behind `behind` (NIL = rearmost, −1 = front); asks the definition function for regions; sets userKind; draws if visible | WDEF wNew, wCalcRgns, wDraw | Update for the whole content if visible; activate pair if placed in front | Record nonrelocatable in the heap when wStorage is NIL (I-282; WM-21) |
| **GetNewWindow** | As NewWindow, from a 'WIND' template | As NewWindow, plus the Resource Manager | As NewWindow | **[DOC85]** releases the template; NIL if it can't be read (I-283) |
| **CloseWindow** | Removes from screen and list; releases all associated data structures but not the record; disposes windowPic with KillPicture (I-283–284; WM-22–23) | WDEF wDispose; KillPicture | Discards the window's update events; activates the next window if this was frontmost | Frees regions, title and other owned data |
| **DisposeWindow** | CloseWindow, then releases the record (I-284; WM-23) | As CloseWindow | As CloseWindow | Frees the record |
| **SelectWindow** | Unhighlights the previously active window, brings this one to the front, highlights it (I-284; WM-23) | WDEF wDraw | Deactivate then activate | — |
| **FrontWindow** | First visible window in the list, or NIL; skips GhostWindow when it heads the list (I-286–287; WM-26) | — | — | — |
| **FindWindow** | Part code and window for a global point: inDesk 0, inMenuBar 1, inSysWindow 2, inContent 3, inDrag 4, inGrow 5, inGoAway 6 (I-287; WM-27). inDesk may also mean inside a frame but outside the drag and go-away regions. With a DeskHook installed, a desktop click returns inSysWindow and SystemClick calls the hook (I-288; WM-27). | WDEF wHit | — | — |
| **TrackGoAway** | Holds control until release, toggling the go-away highlight as the mouse enters and leaves; returns TRUE if released inside (I-288; WM-27) | WDEF wDraw with param 4; **[DOC85]** DragHook repeatedly | — | — |
| **DragWindow** | Drags a gray outline through DragGrayRgn; on release inside boundsRect, MoveWindow, selecting unless Command was down; outside boundsRect, nothing (I-289; WM-28–29) | DragGrayRgn; MoveWindow; DragHook (mechanism differs by edition) | Activate pair when it selects | — |
| **BeginUpdate / EndUpdate** | Section 3.2 | — | Clears the pending update | **[DOC85]** SaveVisRgn copy |

## 5. Edition differences

| Item | 1985 (SRC-0071) | 5/30/84 chapter (SRC-0068) | Source |
| --- | --- | --- | --- |
| Title bar height | "20-pixel-high title bar" | Not stated | I-269; WM-4 |
| Reserved windowKind values | 0, 1, 3–7 | 1–7 | I-276; WM-13 |
| Definition function in application code | Not mentioned | Allowed; replace windowDefProc after creating an invisible window | WM-13, WM-38 |
| Activate modifiers | activeFlag only | activeFlag and changeFlag; changeFlag withdrawn as "unreliable" on 11/19/84 | I-253, I-279; WM-17; PE PDF 376 |
| InitWindows desktop | Rounded rectangle 16,16; pattern from resource ID deskPatID 16, overridable by the application | GrayRgn "normally" the rounded rectangle; pattern "normally gray"; no resource ID | I-281–282; WM-20 |
| "Call InitWindows in the main segment" | Present | Absent | I-282; WM-20 |
| NewWindow when the WDEF can't be read | Returns NIL | Not stated | I-283; WM-22 |
| GetNewWindow when the template can't be read | Returns NIL; releases the template | Not stated | I-283; WM-22 |
| Title truncation | End truncated with a close box; centered and truncated at both ends without | "only as much of the beginning of the title as will fit" | I-283; WM-22 |
| MoveWindow | Local coordinates "remain the same" | Saves them and calls SetOrigin to restore | I-289; WM-28 |
| DragHook mechanism | Called by DragGrayRgn after any actionProc; also by TrackGoAway and GrowWindow | DragWindow passes it as DragGrayRgn's actionProc | I-288–290, I-295; WM-29 |
| DragGrayRgn outside slop | Both words −32768 | Returns −32768 | I-294; WM-34 |
| PinRect beyond right or bottom | right − 1, bottom − 1; exact edge not adjusted | right, bottom | I-293–294; WM-33 |
| InvalRect, ValidRect | Clipped to the content region | Rectangle "lies within" the content region | I-291–292; WM-31–32 |
| DrawGrowIcon, inactive | Lines, and erases the size box icon | Lines only, erasing nothing | I-287; WM-26 |
| Erasing and the desktop | Background pattern; desktop pattern | White; gray | I-296–297; WM-36 |
| BeginUpdate nesting and SaveVisRgn | Pascal can't nest; assembly can with SaveVisRgn | Not stated | I-293 |
| SaveOld/DrawNew nesting | Pascal can't nest; assembly can with OldStructure/OldContent | "not nestable" | I-296; WM-36 |
| Desk accessory events | — | GetNextEvent may return TRUE for a system window's update or activate event; check the window | WM-19 |
| Menu bar border | "1-pixel black lower border" | "thin black lower border" | I-341; MN-4 |
| DragHook in the variables list | TrackGoAway, DragWindow, GrowWindow, DragGrayRgn, TrackControl… | "during DragWindow" | III-228; WM-49 |

## 6. Open questions

| ID | Question | Notes |
| --- | --- | --- |
| WQ-1 | GrafPort size, hence every window-record offset | QK-1/2 (QuickDraw review): 108 or 106 |
| WQ-2 | Document window frame geometry beyond the 20-pixel title bar: frame thickness, shadow, close-box position and size, exact title placement | Appearance belongs to the owned WDEF and the asset register (R-016) |
| WQ-3 | Exact desktop region: how "minus the menu bar" combines with the 16,16 rounded rectangle | I-282 |
| WQ-4 | Which window FindWindow returns in whichWindow when the WDEF returns wNoHit inside a frame | inDesk is documented; whichWindow isn't |
| WQ-5 | slopRect and limitRect DragWindow passes to DragGrayRgn, and the outline region it drags | Only boundsRect is a parameter |
| WQ-6 | Template BOOLEAN words with bits other than bit 8 set | I-91 reading only |
| WQ-7 | Whether CloseWindow disposes the window's controls | "all data structures associated with the window" |
| WQ-8 | Whether CloseWindow clears CurActivate, CurDeactive or thePort when they name the closed window | Not stated; also Gemini lead D2 |
| WQ-9 | Exact update-region contents after NewWindow behind other windows | "update event for the entire window contents", clipped by what? |
| WQ-10 | Whether SelectWindow of the already-active window generates events | Not stated |
| WQ-11 | changeFlag behavior in January 1984 software | Documented 5/30/84, withdrawn 11/19/84 |
| WQ-12 | Every edition difference in section 5, for January 1984 | Needs owner-approved observation |

## 7. Proposed engineering decisions (for lead review)

| ID | Decision | Recommendation |
| --- | --- | --- |
| WK-1 | Record layout | Use the field order of 2.1 after whichever GrafPort layout the QuickDraw contract selects; the 48-byte tail never changes. Report the selected windowSize. |
| WK-2 | Flags | Store 255 for TRUE in visible and hilited (documented); treat any nonzero byte as TRUE when reading guest-written flags. |
| WK-3 | Definition functions | First profile: only owned original WDEFs for IDs 0–4 and 16–23, implemented natively. A guest 'WDEF' resource or a guest-replaced windowDefProc refuses before effects (RA-E2). Variation code kept in the high byte as documented. |
| WK-4 | Hooks and data globals | DeskHook and DragHook nonzero: refuse the operation that would call them, before effects (RA-E2). GhostWindow, SaveUpdate, PaintWhite, CurActivate and CurDeactive are data and are honored as documented. |
| WK-5 | Activate modifiers | Set activeFlag only; never set changeFlag (bit 1). |
| WK-6 | NIL results | NewWindow and GetNewWindow return NIL, with no list change and no leaked allocation, when the WDEF or template is missing, the template is malformed, or any allocation fails. Preflight all allocations before linking the window. |
| WK-7 | Template decoding | 'WIND' needs at least 19 bytes plus the title length; flags TRUE when bit 8 is set; other set bits produce a warning. |
| WK-8 | Edition-specific results | Adopt the 1985 behavior for title truncation, InvalRect/ValidRect clipping, inactive DrawGrowIcon erasing, PinRect and DragGrayRgn's outside-slop result, each as a named profile choice with a discriminating test. |
| WK-9 | Update scan | Implement CheckUpdate's documented scan exactly. A windowPic path draws through owned QuickDraw only; a guest picture with custom bottlenecks refuses (RA-P20). |
| WK-10 | Activate bookkeeping | Keep pending events in CurDeactive and CurActivate as guest-visible state; report deactivate before activate; clearing either suppresses that event. |
| WK-11 | Modal tracking | TrackGoAway and DragWindow run as bounded loops over the guest mouse-input contract, with a step budget; in a scripted harness they consume a declared input script and fail with a diagnostic if it ends before release. |
| WK-12 | DragWindow limits (WQ-5) | Engineering choice: limitRect = boundsRect, slopRect = boundsRect, outline = strucRgn copy. Mark as unverified. |
| WK-13 | Desktop | GrayRgn = owned region for the 512 × 342 profile: rounded rectangle 16,16 over the screen, minus the 20-row menu bar. Desktop pattern from the application's pattern resource 16 if present (data, I-281; patterns are resource type 'PAT ', I-473), otherwise an owned original pattern. |
| WK-14 | BeginUpdate nesting | Implement SaveVisRgn as documented; a second BeginUpdate without EndUpdate overwrites it, so nesting works only if the caller saves and restores it, as I-293 says. |
| WK-15 | Storage | wStorage NIL allocates a nonrelocatable record of windowSize bytes through SPEC-0023; InitWindows allocates the port the same way, in the application heap. |
| WK-16 | Part-code mapping | FindWindow returns inMenuBar for menu-bar points, inSysWindow for negative windowKind, otherwise the WDEF hit code + 2, and inDesk with whichWindow NIL for wNoHit (WQ-4 recorded). |

## 8. Dependencies

| Need | State |
| --- | --- |
| GrafPort layout, OpenPort defaults, regions, FrameRoundRect, pictures | QuickDraw research (QK/QQ items); no implementation |
| System and application fonts, string width for titleWidth | Font Manager and owned fonts (asset register) |
| 'WDEF', 'WIND' and 'PAT ' lookup | Resource Manager search order (I-103, I-113, I-119); SPEC-0024 reads forks only |
| Record, port and region allocation | SPEC-0023 nonrelocatable blocks and handles |
| Update and activate delivery | Guest event queue and selection (ES-O1–O6) |
| Mouse position and button for modal loops | Guest input contract (not yet drafted) |
| Menu bar drawing in InitWindows | Menu Manager (tier 2) |
| inSysWindow handling | Desk Manager SystemClick (tier 2) |

## 9. Citation record

- 1985 chapter read in full in extracted text, I-267–308, with printed footers
  checked. Appendix D entries for all fifteen globals read on III-227–231.
- PE chapter read in full in extracted text, WM-1–51, with the "5/30/84
  Rose-Davis" footer on every page; MN-4 (PDF 500) and the Event Manager front
  matter (PDF 376, "Second Draft (ROM 7) … 11/19/84") read for single facts.
- Single facts were also read on I-86 (data sizes), I-91 (stack BOOLEAN),
  I-253 (modifier masks), I-341 (menu bar), I-473 (pattern resource type) and
  I-103, I-113 and I-119 (resource search order).
- Offsets in 2.1 were computed from the field list and I-86 by script.
