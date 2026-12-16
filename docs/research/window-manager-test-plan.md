# Window Manager (tier 1) — test plan draft, 2026-10-14

Research draft prepared by Claude at the owner's request, companion to the
[Window Manager draft](window-manager-draft.md). It describes fixtures and
expected results only. It contains no generator, application code, executable
fixture or implementation test, assigns no stable identifiers and is not
committed.

Checked repository state: `C:\Repos\ClasSICK-0.97` at HEAD `33e203f`.

## 1. Ground rules

- Every expected result cites a documented fact in the draft or a proposed
  decision WK-n. Cases tied to WK decisions test ClasSICK's chosen policy only.
- Fixtures are original: invented window bounds, titles, reference values and
  input scripts. No Apple resource, WDEF, pattern, font or screenshot is used.
  Window artwork is not compared with Apple's; pixel checks use the owned WDEF's
  declared geometry.
- The oracle computes regions independently, as sets of pixels on the
  512 × 342 profile screen, from the declared geometry below. It never reads
  the implementation's regions to form expectations.
- The planned engineering profile runs the owned document WDEF natively;
  guest WDEFs and hooks are out of scope except where a case checks refusal.
- No observation is authorized; section 10 lists gated probes for the record.

## 2. Profile and geometry symbols

| Symbol | Meaning | Basis |
| --- | --- | --- |
| S | Screen rectangle (0,0)–(512,342) | Planned engineering profile |
| M | Menu bar rectangle, rows 0–19 | I-341 |
| P | GrafPort size selected by the QuickDraw contract (108 or 106) | WK-1; WQ-1 |
| F(r) | Structure region the owned document WDEF declares for content rectangle r (global): r plus its frame and 20-row title bar | I-269; WK-3; WQ-2 |
| T(w) | Title-bar part of F(w's content), where wHit returns wInDrag | WK-3 |
| C(w) | Close-box rectangle the owned WDEF declares inside T(w) | WK-3 |
| G(w) | Grow-box rectangle: the 15 × 15 area at the bottom right of the portRect | I-287 |

## 3. Observables

- Guest memory: window records, the window list, regions (as pixel sets),
  the globals in draft 2.4.
- Event queue state and the next event GetNextEvent would select under the
  guest event contract.
- Screen pixels, only where a case says so.
- Owned WDEF calls: message, param and order.
- Session result and diagnostics, including refusals.

## 4. Fixtures

Rectangles are written (left, top)–(right, bottom) and points (h, v), all in
global coordinates.

**Window set W3** (all documentProc, goAwayFlag TRUE, visible, userKind):

| Window | boundsRect (global) | Title | refCon | Created |
| --- | --- | --- | --- | --- |
| A | (40,60)–(240,200) | "Alpha" | $11111111 | First, behind = −1 |
| B | (120,100)–(360,260) | "Beta" | $22222222 | Second, behind = −1 |
| C | (380,40)–(500,180) | "Gamma" | $33333333 | Third, behind = NIL |

Expected list after creation: B, A, C (B frontmost). B's content overlaps A's
in (120,100)–(240,200); C's content overlaps neither, though frames may touch
depending on F.

**'WIND' templates** (application resource fork fixtures):

| ID | Contents |
| --- | --- |
| 128 | boundsRect (50,40)–(250,200); procID 0; visible $0100; goAwayFlag $0100; refCon $0000ABCD; title "Delta" |
| 129 | As 128 with visible $0000 |
| 130 | As 128 but truncated after refCon (no title length byte) |
| 131 | As 128 with goAwayFlag $0001 |

**Input scripts** for modal routines: sequences of (mouse point, button state)
samples consumed one per tracking step (WK-11).

## 5. Record, template and creation cases (R, T, N)

| Case | Setup | Expected | Basis |
| --- | --- | --- | --- |
| R1 | Create A with wStorage NIL | A nonrelocatable block of windowSize bytes (P + 48) | I-282; WK-1, WK-15 |
| R2 | A's fields | windowKind 8; visible 255; refCon $11111111; nextWindow per list; port portRect top left (0,0) and size 200 × 140 | I-276–277, I-282–283 |
| R3 | A's regions | contRgn = boundsRect in global coordinates; strucRgn = F(boundsRect) | I-271, I-277; WK-3 |
| R4 | A's windowDefProc | High byte 0 (variation 0); handle to the owned document WDEF | I-277, I-298 |
| R5 | Create a window with procID 19 (rDocProc + 3) | Variation 3 in the high byte; corner diameters 8, 8 stored in dataHandle | I-274, I-277 |
| T1 | GetNewWindow(128, NIL, −1) | Same record as NewWindow with the template's values; template released | I-283, I-302 |
| T2 | GetNewWindow(129, …) | Window created invisible: no frame drawn, no update event | I-283 |
| T3 | GetNewWindow(130, …) | NIL; window list, heap and events unchanged | WK-6, WK-7 |
| T4 | GetNewWindow(131, …) | goAwayFlag read as FALSE (bit 8 clear) with a warning | I-91 [INF]; WK-7 |
| T5 | GetNewWindow(999, …) (no such template) | NIL; nothing changed | I-283; WK-6 |
| N1 | NewWindow with procID 64 (no such WDEF) | NIL; nothing changed | I-283; WK-6 |
| N2 | NewWindow with wStorage NIL when the heap can't hold windowSize bytes | NIL; nothing changed; no partial regions | WK-6 |
| N3 | NewWindow with caller storage | Record written there; no record allocation | I-282 |
| N4 | Create W3 | List B, A, C; WindowList points to B | I-283 |
| N5 | CloseWindow(caller-storage window) | Removed from list; regions and title freed; record memory still owned by caller; owned WDEF receives wDispose | I-283–284, I-301 |
| N6 | DisposeWindow(A) | As N5, then A's record freed | I-284 |
| N7 | CloseWindow of a window with an owned windowPic | Picture disposed through KillPicture | I-284 |
| N8 | Set a guest-supplied windowDefProc on an invisible window, then ShowWindow | Refuse before effects | WK-3 |

## 6. Update cases (U)

| Case | Setup | Expected | Basis |
| --- | --- | --- | --- |
| U1 | Create A alone, visible | A's update region = content; next update event names A | I-283 |
| U2 | BeginUpdate(A) | visRgn = old visRgn ∩ update region; update region empty; SaveVisRgn holds a copy of the old visRgn | I-292–293 |
| U3 | EndUpdate(A) | visRgn restored exactly | I-293 |
| U4 | W3 after creation, before any update handled | Update events come in list order B, A, C | I-278, I-296 |
| U5 | Make A invisible (ShowHide FALSE) with a non-empty update region | CheckUpdate skips A | I-296 |
| U6 | Give A an owned windowPic and a non-empty update region; B also needs updating | CheckUpdate draws A's picture, continues, returns B's update event | I-296 |
| U7 | InvalRect on A with a rectangle extending 30 pixels past the content's right edge | Under the 1985 profile, only the part inside the content is added | I-291; WK-8 |
| U8 | ValidRect on A covering half its update region | That half removed; remainder stays | I-292 |
| U9 | Two BeginUpdate calls without EndUpdate, then one EndUpdate | visRgn restored to the value saved by the second call (SaveVisRgn overwritten) | I-293; WK-14 |
| U10 | SelectWindow(A) while B covers part of A | Exposed part of A's content added to A's update region; A's visRgn recalculated | I-272, I-297 |
| U11 | DisposeWindow(B) | Areas of A and C uncovered by B's structure region added to their update regions; desktop areas repainted | I-283–284, I-296–297 |
| U12 | CloseWindow(A) with a pending update event for A | A's update event no longer delivered | I-284 |

## 7. Activate cases (A)

| Case | Setup | Expected | Basis |
| --- | --- | --- | --- |
| A1 | Create A with behind = −1 when no other window exists | One activate event (activeFlag set) for A | I-279, I-283 |
| A2 | Create B with behind = −1 after A | Deactivate A, then activate B; A unhighlighted, B highlighted | I-279, I-283 |
| A3 | SelectWindow(A) from list B, A, C | CurDeactive = B and CurActivate = A until delivered; deactivate B is delivered before activate A | I-279–280 |
| A4 | As A3, then clear CurActivate before the next event | Only the deactivate event is delivered | I-280; WK-10 |
| A5 | DisposeWindow(front window B) with A behind | One activate event for A only | I-279, I-284 |
| A6 | HideWindow(B) | Deactivate B, activate A; A highlighted | I-285 |
| A7 | Any activate event | modifiers bit 1 (changeFlag) clear | WK-5 |
| A8 | CloseWindow of the rear window C | No activate events | I-284 |

## 8. Location and tracking cases (F, K, D, G)

| Case | Setup | Expected | Basis |
| --- | --- | --- | --- |
| F1 | FindWindow at (200,10), in the menu bar | inMenuBar; whichWindow NIL | I-287 |
| F2 | FindWindow at (500,300), outside every structure region | inDesk; NIL | I-287 |
| F3 | Point in B's content, away from the grow box | inContent; B | I-287; WK-16 |
| F4 | Point in T(B) outside C(B) | inDrag; B | I-287, I-300 |
| F5 | Point in C(B) (B active, goAwayFlag TRUE) | inGoAway; B | I-287, I-300 |
| F6 | Point in C(A) (A inactive) | inDrag; A | I-301 |
| F7 | Point in G(B) for documentProc, B active | inGrow; B | I-287 |
| F8 | Same point in a noGrowDocProc window | Never inGrow | I-288 |
| F9 | Point in a window with windowKind −12 | inSysWindow | I-287; WK-16 |
| F10 | DeskHook nonzero; desktop point | inSysWindow, NIL; no guest code runs | I-288 |
| F11 | Point inside B's frame but outside its title bar | inDesk; whichWindow NIL (WK-16, WQ-4 recorded) | I-287, I-301 |
| G1 | GhostWindow = B (front) | FrontWindow returns A | I-287 |
| G2 | All windows invisible | FrontWindow returns NIL | I-286 |
| K1 | TrackGoAway on B with script: press in C(B), stay, release in C(B) | TRUE; WDEF wDraw param 4 twice (highlight, unhighlight) | I-288, I-300 |
| K2 | Press in C(B), move out, release outside | FALSE; highlight toggled on, off | I-288 |
| K3 | Press, out, back in, release inside | TRUE; four toggles | I-288 |
| K4 | DragHook nonzero | Refuse before any toggle | WK-4 |
| K5 | Script ends before release | Diagnostic; window state as before the call | WK-11 |
| D1 | DragWindow(A, start in T(A), boundsRect = S inset 4 and below the menu bar); release 30 right and 20 down | A moved by (30,20); A selected (deactivate B, activate A); A's local coordinates unchanged | I-289; WK-12 |
| D2 | As D1 with Command held | A moved; not selected; no activate events | I-289 |
| D3 | Release outside boundsRect | No move, no selection | I-289 |
| D4 | After D1 | Areas uncovered by A's old structure region added to update regions behind it; desktop repainted | I-296–297 |
| D5 | DragHook nonzero | Refuse before effects | WK-4 |

## 9. Initialization and policy cases (I, P)

| Case | Setup | Expected | Basis |
| --- | --- | --- | --- |
| I1 | InitWindows | WMgrPort portRect = S; port allocated nonrelocatable in the application heap; WindowList 0 | I-271, I-281–282; WK-15 |
| I2 | InitWindows | GrayRgn = rounded rectangle 16,16 over S minus M (WK-13's choice; WQ-3) | I-282; WK-13 |
| I3 | Application fork has pattern resource 16 | Desktop painted with it; DeskPattern holds it | I-281–282 |
| I4 | No pattern resource 16 | Desktop painted with the owned pattern | WK-13 |
| I5 | DeskHook nonzero when the desktop must be repainted | Refuse before painting | I-282; WK-4 |
| P1 | PinRect with rectangle (0,0)–(100,100) and point (150,50) | 1985 profile: h 99, v 50; 5/30/84 profile: h 100, v 50 | I-293–294; WM-33; WK-8 |
| P2 | Same rectangle, point (100,50) on the right edge | Both profiles: h 100 (the documented 1985 edge case) | I-294 |
| P3 | DragGrayRgn released outside slopRect | 1985 profile: $80008000; 5/30/84 profile: −32768 as a long | I-294; WM-34; WK-8 |
| P4 | Title "A very long window title that cannot fit" in a narrow window with a close box, then without | 1985 profile: end truncated; centered and truncated at both ends | I-283; WK-8 |
| P5 | DrawGrowIcon on inactive B | 1985 profile: lines drawn and size box area erased | I-287; WK-8 |

## 10. Gated observation probes (not authorized)

| Probe | Question | Design |
| --- | --- | --- |
| WO-1 | WQ-11 changeFlag | Record modifiers of activate events when switching between an application window and an accessory window |
| WO-2 | WQ-4 whichWindow for a frame click | FindWindow on a document window's side frame |
| WO-3 | WQ-5 DragWindow limits | Drag past boundsRect and back; note when the outline disappears |
| WO-4 | WQ-10 SelectWindow on the active window | Count activate events |
| WO-5 | WQ-8 CloseWindow and pending activate globals | Close the window named in CurActivate before the event is delivered |
| WO-6 | WQ-6 template BOOLEAN words | Templates with visible $0001 and $00FF |

## 11. Traceability

| Decision | Cases |
| --- | --- |
| WK-1 | R1 |
| WK-2 | R2 |
| WK-3 | R3, R4, N8 |
| WK-4 | F10, K4, D5, I5 |
| WK-5 | A7 |
| WK-6 | T3, T5, N1, N2 |
| WK-7 | T3, T4 |
| WK-8 | U7, P1–P5 |
| WK-9 | U6 |
| WK-10 | A3, A4 |
| WK-11 | K1–K5, D1–D3 |
| WK-12 | D1–D3 |
| WK-13 | I2–I4 |
| WK-14 | U9 |
| WK-15 | R1, I1 |
| WK-16 | F3, F9, F11 |

Not covered: GrowWindow, SizeWindow and the other non-tier-1 routines; system
windows beyond part-code reporting; controls in windows; screen sizes other
than 512 × 342; January 1984 applicability.
