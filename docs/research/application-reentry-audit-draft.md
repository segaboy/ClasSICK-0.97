# Application re-entry and retained-pointer audit — research draft, 2026-10-13

Untracked research draft for lead review. Research only:
- nothing was implemented or executed;
- no fixture, generator, harness or test was created;
- no stable ID was assigned.

Local labels used here:

| Label | Meaning |
| --- | --- |
| RA-P | Re-entry path |
| RA-C | Call-site convention |
| RA-L | Lifetime finding |
| RA-R | Refusal-timing finding |
| RA-Q | Open question |
| RA-E | Engineering proposal |
| RA-S | Review scenario |

The companion [application-reentry-audit-draft.json](application-reentry-audit-draft.json)
holds the same matrix as supporting research data. It is not registry records
and is not for automatic import.

Scope: the existing 41-routine tier-1/tier-2 application set
([first-application-interfaces.md](first-application-interfaces.md)) only. This
is not a catalog of the whole Toolbox.

## 0. Baseline, inputs and sources

### 0.1 Checkout state

- **Expected HEAD:** `7d515a8bcb6d477ca867408f58721c73ffd42c57`.
- **Observed HEAD:** `e6248a5f277f4acb914d23b9ae97827825bee774`, one commit
  later ("Implement bounded typed Toolbox dispatch and session exit"). That
  commit added SPEC-0029.
- **Tracked modifications already present before this audit:**
  `personality/system1/toolbox.c` and `tests/toolbox.c`. These are concurrent
  implementation work and were not touched.
- **Untracked research originals:** all thirteen present and unchanged.
- No reset, stash, clean or pull was performed.

### 0.2 Inputs read

The following were read:
- AGENTS.md, POLICY.md, provenance/README.md;
- the runtime plan;
- heap-dispatch-lead-review.md and callback-application-lead-review.md;
- first-application-interfaces.md/.json and first-application-dispatch-profiles.md;
- callback-catalog-draft.md/.json;
- SPEC-0026, SPEC-0027 and SPEC-0028;
- SPEC-0029, the new reviewed contract at the observed HEAD, read for context.

No implementation body was opened.

### 0.3 Sources reidentified in this session

| Source | Bytes | SHA-256 | Pages | Other | Catalog |
| --- | ---: | --- | ---: | --- | --- |
| SRC-0071 (1985 Volumes I–III) | 19,245,372 | `b65fe8efe782799a333a0b59b225e2bbaf9e2e150dc949dd555571971b331d97` | 1,284 | — | match |
| SRC-0068 (March 1985 Promotional Edition) | 53,888,388 | `924902074a9798457949c46f83ac016c98b10f50258ef36c277dcd0f8278b237` | 1,326 | SHA-1 `4ed5b3c20289835996b160d7ab3a628f497f13c5`, MD5 `d3822276bc5f99a0e3e3beb69b609cbe` | match |

### 0.4 Page mapping

- **SRC-0071:** I-n = PDF n + 10; II-n = PDF n + 568; III-n = PDF n + 1003.
- **SRC-0068 chapter offsets** (PDF = page + offset), with footer dates:

| Chapter | Offset | Footer date |
| --- | ---: | --- |
| RM | 118 | 11/28/84 |
| QD | 254 | 3/2/83 |
| EM | 375 | 11/19/84 |
| WM | 408 | 5/30/84 |
| MN | 496 | 9/24/84 |
| DL | 564 | 7/6/84 |
| DS | 608 | 8/22/84 |
| MM | 714 | 10/9/84 |
| SL | 776 | 8/24/84 |
| DV | 930 | 6/15/84 |
| System Error Handler | 1142 | 9/26/84 |

These footer dates sit inside a March 1985 publication. Neither edition is
evidence of January 1984 behavior.

### 0.5 Page images checked in this session

**SRC-0071:** I-258, I-261, I-262, I-301, I-355, I-356, I-357, I-361, I-443,
I-447, II-188, II-189 (PDF 268, 271, 272, 311, 365, 366, 367, 371, 453, 457,
756, 757).

**SRC-0068:** EM-22, EM-26, EM-27, MN-21, MN-22, MN-26, DS-11, WM-41, DV-20
(PDF 397, 401, 402, 517, 518, 522, 619, 449, 950).

The lead review had already checked images of I-282 and I-288 (PDF 292/298).
All other citations come from text extraction with the printed footer or header
checked.

### 0.6 Exposure

Two manual instruction samples appeared beside prose I needed:
- I-447: a DialogSelect null-event sequence;
- II-194: a jump-vector use.

Neither was used. No SRC-0070 material, web source, Apple or Microsoft
implementation, ROM, binary, resource, disk image, disassembly, emulator source
or private heap structure was an input. No emulator, VM or reference run was
made.

## 1. Findings in short

1. **New omissions** beyond the lead's FKEY and DeskHook corrections, in the
   dispatch profiles' re-entry table:
   - **MenuSelect and MenuKey run desk-accessory code.** When the chosen item
     belongs to an accessory's menu, they call SystemMenu, which sends the
     accessory's control routine accMenu. RA-P11 [BOTH]
   - **GetNextEvent makes a Control call to a journaling driver** whenever
     JournalFlag is non-zero. RA-P15 [BOTH]
   - **ExitToShell can lead to driver code.** Its heap reinitialization is
     preceded by a goodBye Control call to drivers with dNeedGoodBye.
     RA-P18 [INF: II-59 + II-188/189; SL-11 + DV-20]
   - **AppendMenu can run the menu definition procedure.** It reaches CalcMenuSize
     [BOTH name it], and CalcMenuSize asks the menu's definition procedure to
     size the menu. RA-P8 [INF link] The 1985 text widens this to every routine
     that changes a menu, which brings in AddResMenu. The Promotional Edition
     lists only AppendMenu, SetItem, SetItemIcon and SetItemStyle. [DIFF]
   - **A window's picture can run QuickDraw bottleneck routines.** The Window
     Manager draws a window's `windowPic` instead of generating an update event.
     Picture drawing goes through the port's grafProcs, so any routine that
     redraws window contents can reach guest bottleneck routines. RA-P20 [INF]
   - **SystemClick runs several chains:**
     - SelectWindow, DragWindow or TrackGoAway (I-441), with their WDEF,
       DragHook and DeskHook paths;
     - asking the accessory to close itself (close routine);
     - the DeskHook click call.
   - **SystemTask reaches more than desk accessories.** It calls the control
     routine of any open driver with dNeedTime set (II-189), and sends accCursor
     while an accessory is active (I-447).
   - **FindWindow can run guest code.** It is not in Appendix B, yet it can run
     a guest window definition function (wHit, [INF]).
2. **Corrections to the dispatch profiles** (section 4):
   - FindWindow does not call DeskHook; SystemClick does (I-288; WM-27).
   - InitWindows' first desktop paint uses the pattern, not DeskHook. I-282 says
     DeskHook is called "any subsequent time".
   - OpenDeskAcc and CloseDeskAcc reaching the open and close routines is
     documented, not inferred (I-445/446; DS-13/14).
   - The callback catalog draft (B2/D1) is right that the TrackGoAway DragHook
     note is 1985-only.
3. **Paths that cut across every routine** (RA-P22 to RA-P25):
   - The resume procedure: a system error during any routine can end in a jump
     that never returns.
   - Interrupt-level guest code can run asynchronously during any routine.
   - Any guest callback can call Toolbox routines in turn (I-447 requires
     accMenu handlers to call HiliteMenu(0)).
   - A grow-zone function can run inside any allocation in a zone that has one.
4. **Routines with no documented guest path of their own:** InitGraf,
   InitCursor, FlushEvents, SetPort, BeginUpdate, EndUpdate, MoveTo,
   FrontWindow, GetItem.

   InitFonts, InitWindows, InitMenus, TEInit, InsertMenu, DrawMenuBar and
   HiliteMenu add only the conditional grow-zone path. InitDialogs runs no guest
   code but installs the resume procedure. All of these still carry the
   cross-cutting resume and interrupt paths and their own retained-pointer
   obligations.
5. **Retained pointers.** Only some hook globals are documented as reset when
   an application starts:
   - MenuHook and MBarHook by InitMenus (1985);
   - ResumeProc and DABeeper by InitDialogs;
   - the application zone's grow-zone function by InitApplZone.

   **DeskHook, DragHook, ResErrProc and JournalFlag/JournalRef have no
   documented launch-time reset.** A stale code pointer surviving an
   application transition is therefore an open historical question and an
   engineering obligation (RA-L5).
6. **Pre-effect refusal splits three ways:**
   - **Readable before the call:** hook globals, port grafProcs, definition
     handles, zone grow-zone pointers, open drivers.
   - **Discovered only during the call:** the next event, the user's menu
     choice, allocation failure, desktop exposure geometry.
   - **Undocumented:** internal ResError use, txMeasProc use by DrawString,
     CalcMenuSize from GetMenu or NewMenu.

   A promise of refusal before effects is possible only for a closed-world
   profile that refuses whenever any enabling state exists (RA-E1 to RA-E4).

## 2. Path families and call-site conventions

These are the documented ways guest code (application, resource, accessory or
driver code) can run while one of the 41 routines is active. The convention
columns record only what the cited pages state. Anything else is [OPEN].
"Catalog" refers to the existing callback-catalog-draft entry.

| Path | Code reached | Identity / enabling state | Documented shape | Return | Context | Catalog | Evidence |
| --- | --- | --- | --- | --- | --- | --- | --- |
| RA-P1 | Window definition function (WDEF) | `windowDefProc` handle from `GetResource('WDEF', procID div 16)` | Pascal function (varCode, theWindow, message, param) : LONGINT; entry at start; messages wDraw0 … wDrawGIcon6 | Function result | Ordinary; draws in WMgrPort | D1 | I-298/299 (PDF 308/309); WM-38/39 [BOTH] |
| RA-P2 | WDEF wNew | As RA-P1 | Message 3 after fields initialized when a window is created | As RA-P1 | Ordinary | D1 | I-301 (PDF 311, image); WM-41 (PDF 449, image) [BOTH] |
| RA-P3 | WDEF wCalcRgns | As RA-P1 | Message 2; only if visible | As RA-P1 | Ordinary | D1 | I-282, I-301 [BOTH] |
| RA-P4 | WDEF wDraw | As RA-P1 | Message 0; param 0 draws the whole frame, param wInGoAway (4) toggles the go-away region | As RA-P1 | Ordinary | D1 | I-283 (NewWindow), I-288 (TrackGoAway), I-299/300 [BOTH] |
| RA-P5 | WDEF wHit | As RA-P1 | Message 1; param = point (v high, h low); returns a hit code | As RA-P1 | Ordinary | D1 | I-300; routine-to-message link [INF] |
| RA-P6 | WDEF wDispose | As RA-P1 | Message 4, sent by CloseWindow and DisposeWindow | As RA-P1 | Ordinary | D1 | I-301 (image); WM-41 (image) [BOTH] |
| RA-P7 | Menu definition procedure (MDEF), draw/choose | `menuProc` handle (GetMenu: the ID stored in the MENU resource; NewMenu: the standard one, read if not in memory) | Pascal procedure (message, theMenu, VAR menuRect, hitPt, VAR whichItem); mDrawMsg 0, mChooseMsg 1; also blinks the chosen item | Procedure | Ordinary; WMgrPort | D3 | I-361–364 (PDF 371–374); MN-28/29 [BOTH] |
| RA-P8 | MDEF mSizeMsg via CalcMenuSize | As RA-P7 | mSizeMsg 2 stores menuWidth and menuHeight. CalcMenuSize runs "after every routine that changes a menu" (1985) or after AppendMenu, SetItem, SetItemIcon, SetItemStyle (PE) | Procedure | Ordinary | D3 (caller missing) | I-361 (image); MN-26 (image) [DIFF scope]; CalcMenuSize→mSizeMsg [INF] |
| RA-P9 | DragHook | Global $9F6, non-zero | No parameters; called repeatedly while the button is down | [OPEN, RTS assumed] | Ordinary | B2 | DragWindow: I-289; WM-29 [BOTH]. TrackGoAway: I-288 [DOC85] |
| RA-P10 | MenuHook / MBarHook | Globals $A30 / $A2C | MenuHook: no parameters, repeated. MBarHook: a pointer to the menu rectangle on the stack; returns D0 0, or 1 to abort; cleanup [OPEN] (CQ-3/K-5) | — | Ordinary | B3 / B4 | I-356 (image); MN-22 (image) [MenuHook BOTH; MBarHook DOC85] |
| RA-P11 | Accessory control routine, accMenu, via SystemMenu | Menu ID < 0 belongs to an accessory; MBarEnable non-zero means every menu does | Device Manager Control call: A0 = parameter block (csCode 67; csParam = menu ID, csParam+2 = item); A1 = device control entry | D0; RTS or JMP IODone | Ordinary | D4 (caller missing) | I-355, I-357 (images), I-443, I-447 (images); MN-21/22, DS-11, DS-15 [BOTH] |
| RA-P12 | Accessory control routine, accEvent | Event for an accessory window or the active accessory, filtered by drvrEMask; SEvtEnb byte $15C | Control call, csCode 64, csParam = event record pointer | As RA-P11 | Ordinary | D4 | I-258, I-442/443, I-445/446; DS-10/11, DS-14 [BOTH]. SEvtEnb: SystemEvent always FALSE (1985, I-443) versus GetNextEvent not calling SystemEvent (EM-22) [DIFF] |
| RA-P13 | Accessory control: accRun, accCursor, accUndo–accClear | dNeedTime and drvrDelay (any driver, II-189); active accessory; active window an accessory's | Control call, csCode 65 / 66 / 68–73 | As RA-P11 | Ordinary (not interrupt, I-445) | D4 | I-442, I-444–447; II-189 (image); DS-9/10/15; DV-20 (image) [BOTH; PE SystemTask says "each open desk accessory"] |
| RA-P14 | Accessory open / close routines | Named accessory DRVR read into the application heap (OpenDeskAcc); refNum from windowKind | A0 = parameter block, A1 = device control entry; synchronous; RTS; no registers need be preserved. Close returns D0; the open result is in ioResult (1985, II-193) or D0 with an unfinished note that D0 is zeroed (PE DV-25, PDF 955) | RTS | Ordinary | D4 | I-440, I-441, I-445/446; II-193; DS-7/8, DS-13/14; DV-25 [DIFF on the open result] |
| RA-P15 | Journaling driver control routine | JournalFlag $8DE ≠ 0; JournalRef $8E8 | Control call, csCode 16 (playback, flag < 0) or 17 (record, flag > 0); csParam = pointer to the polled data (event record for GetNextEvent); csParam+4 = journal code 4 | As RA-P11 | Ordinary | Missing call site | I-261/262 (images); EM-25–27 (images) [BOTH]. PE EM-27 adds the standard journaling driver refnum −2 (jRefNum) [PE only] |
| RA-P16 | FKEY resource code | Command-Shift-digit key; ScrDmpEnb byte $2F8 ≠ 0; FKEY resource with ID = digit (1 and 2 fixed; 3 and 4 in the system file) | "A routine having no parameters" | [OPEN] | Ordinary, inside GetNextEvent | D6 | I-258 (image); EM-22 (image) [BOTH] |
| RA-P17 | DeskHook | Global $A6C | Paint: D0 = 0; paints thePort^.clipRgn with DeskPattern. Click: D0 = −1, A0 = event record; called by SystemClick when FindWindow returned inSysWindow | [OPEN] | Ordinary | B1 | I-282, I-288 (images by lead); WM-20, WM-27 [BOTH] |
| RA-P18 | Driver goodBye | dNeedGoodBye (bit 4 of drvrFlags) | Control call, csCode −1, before the heap is reinitialized | As RA-P11 | Ordinary | D4 (caller missing) | II-188/189 (images); DV-20 (image) [BOTH]; reached from ExitToShell [INF] |
| RA-P19 | QuickDraw bottleneck routines | thePort^.grafProcs ≠ NIL | Same calling sequences as StdRect (verb, r) and StdText (byteCount, textBuf, numer, denom), and so on | Pascal | Ordinary | C7 | I-197/198 (PDF 207/208); QD-70/71 [BOTH] |
| RA-P20 | Bottlenecks through windowPic drawing | A redrawn window with windowPic ≠ NIL whose port has grafProcs ≠ NIL | As RA-P19 (picture playback) | Pascal | Ordinary | C7 (caller missing) | I-277, I-293; I-197 [INF chain] |
| RA-P21 | Grow-zone function | The zone's function (SetGrowZone), and allocation still failing after compaction, growth and purging | FUNCTION (cbNeeded: Size) : LONGINT (1985), or Size plus GZCritical (PE); repeated; must honor GZSaveHnd | Function | Ordinary | A8 | II-42/43; MM-45/46 [DIFF] |
| RA-P22 | Resume procedure | ResumeProc $A8C (InitDialogs); system error and the Resume button | Jumped to; A5 restored; SP = CurStackBase; stack discarded | **Never returns** | Exceptional | A9 | II-358, I-411; DL-18/19, EH-5 [DIFF wording] |
| RA-P23 | ResErrProc | Global $AF2 | Called by the ResError function with the error in D0 | [OPEN] | Ordinary | B5 | I-116 (PDF 126); RM-19 [BOTH]. Internal Toolbox calls to ResError are undocumented [OPEN] |
| RA-P24 | Interrupt-level guest code (VBL tasks, completion routines) | Installed by the application or accessory | Catalog C9–C11, E1 | Interrupt | Asynchronous to every routine | C9–C11, E1 | K-6 deferral |
| RA-P25 | Nested traps from guest code | Any guest code above | For example, accMenu handlers call HiliteMenu(0); accessories save and restore the port and resource file | — | Recursive | — | I-447 [BOTH: DS-15] |

The purge-warning procedure (catalog C8) can run only when a block is purged.
This profile has no purging (LK-10), and the procedure's shape is unknown
(CQ-2). It is not mapped further.

## 3. Per-routine re-entry matrix

The "Timing" column says when the enabling condition can be known:
- **pre:** readable before the routine has any effect;
- **during:** discovered only while the routine runs;
- **undoc:** detection or timing is undocumented.

All rows also carry RA-P22 (resume) and RA-P24 (interrupt). They are omitted
from the table to avoid repetition.

### Tier 1

| Routine | Paths | Condition | Timing | Completion | Notes |
| --- | --- | --- | --- | --- | --- |
| InitGraf | None of its own | — | — | Returns | Retains the QuickDraw globals pointer at (A5) (RA-L1) |
| InitFonts | RA-P21 | Allocation failure with a guest grow-zone function; Appendix B lists it | pre (function installed) / during (failure) | Returns | Font loading is a resource read [INF] |
| InitWindows | RA-P21 | Allocates the WMgrPort as a nonrelocatable block (I-282) | pre / during | Returns | First desktop paint uses DeskPattern (I-282; WM-20). Desk pattern resource 16 may come from the application file (data, not code). DeskHook is not documented as reset (RA-L5) |
| InitCursor | None | — | — | Returns | — |
| FlushEvents | None | — | — | Returns | Register convention; not among the journaled routines (I-261) |
| GetNewWindow | RA-P1/P2/P3/P4, RA-P21, RA-P23? | WDEF resolved by procID from the template. wNew always. wCalcRgns and wDraw if visible. behind = −1 unhighlights the previous active window (its own WDEF) | WDEF identity: pre if the resource lookup can be evaluated read-only [OPEN]; otherwise during | Returns; NIL if the template or WDEF can't be read | Releases the template resource before returning (I-283) |
| NewWindow | RA-P1/P2/P3/P4, RA-P21, RA-P23? | As GetNewWindow, from procID | As above | Returns; NIL if the WDEF can't be read (I-283) | "Asks the window definition function to calculate those regions" (I-282) |
| SetPort | None | — | — | Returns | Retains thePort (RA-L2) |
| BeginUpdate | None | — | — | Returns | Must be balanced by EndUpdate (I-292). Changes the visRgn until then (RA-L3) |
| EndUpdate | None | — | — | Returns | — |
| EraseRect | RA-P19, RA-P21 | thePort^.grafProcs ≠ NIL (rectProc); Appendix B lists it, but its allocation is undocumented | pre / undoc | Returns | — |
| MoveTo | None | — | — | Returns | — |
| DrawString | RA-P19, RA-P21 | textProc. Whether txMeasProc is also used is [OPEN]; I-197 names CharWidth, StringWidth and TextWidth as its callers | pre / undoc | Returns | Font loading [INF] |
| FrameRect | RA-P19, RA-P21 | rectProc | pre / undoc | Returns | — |
| GetNextEvent | RA-P12, RA-P16, RA-P15, RA-P21 | Accessory event (depends on the next event); Command-Shift-digit with ScrDmpEnb ≠ 0 and an FKEY resource; JournalFlag ≠ 0. Alarm and disk-inserted handling are system code | Journal: pre. Accessory and FKEY: during (next event) | Returns. RA-P15 runs on every call when enabled | Dequeue versus SystemEvent order is [OPEN] (RA-Q3) |
| FindWindow | RA-P5 | The hit window's WDEF is guest code | pre (handles of the windows in the list) | Returns | Not in Appendix B, yet can run guest code. A non-zero DeskHook changes the result to inSysWindow but does **not** call the hook (I-288) |
| DragWindow | RA-P9, RA-P17 (paint), RA-P1/P3/P4, RA-P20, RA-P21 | DragHook ≠ 0; desktop exposed after the move (I-282); MoveWindow → SelectWindow unless Command is down (I-289) | Hooks: pre. Exposure and WDEF calls: during | Returns | DragHook [BOTH] |
| SelectWindow | RA-P4, RA-P20, RA-P21 | Unhighlight and highlight [INF wDraw]; newly exposed content of a window with a picture | pre (handles) / during | Returns | Activate events are queued, not run |
| TrackGoAway | RA-P4, RA-P9 (1985), RA-P21 | Toggle via wInGoAway (I-288/300); DragHook | pre | Returns | DragHook here is [DOC85] |
| CloseWindow | RA-P6, RA-P17 (paint), RA-P4, RA-P20, RA-P21 | wDispose always (I-301); desktop exposed (I-282); next window highlighted (I-284) [INF wDraw] | pre (DeskHook, handles) / during (exposure) | Returns | Calls KillPicture on its own windowPic (I-284) |
| DisposeWindow | As CloseWindow | Calls CloseWindow, then releases the record (I-284) | As CloseWindow | Returns | — |
| FrontWindow | None | — | — | Returns | Reads the GhostWindow global (I-287) |
| ExitToShell | RA-P18 | Drivers with dNeedGoodBye, before heap reinitialization | pre (driver flags) | No-return | SPEC-0029's root exit performs no teardown, so RA-P18 is not reached in the current profile |

### Tier 2

| Routine | Paths | Condition | Timing | Completion | Notes |
| --- | --- | --- | --- | --- | --- |
| InitMenus | RA-P21 | Allocates the menu list (I-351) | pre / during | Returns | Initializes MenuHook and MBarHook to 0 (I-356, 1985) |
| TEInit | RA-P21 | Allocates the TextEdit scrap handle (I-383) | pre / during | Returns | Retains TEScrpHandle |
| InitDialogs | None at call time | — | — | Returns | Stores ResumeProc; installs the standard sound procedure (DABeeper); passes empty strings to ParamText (I-411; DL-18/19) |
| NewMenu | RA-P8?, RA-P21 | Standard MDEF read if not in memory (I-351). CalcMenuSize from NewMenu is undocumented | undoc | Returns | An application MDEF can be installed only afterwards (I-362) |
| GetMenu | RA-P8?, RA-P21, RA-P23? | MDEF ID from the MENU resource, read if necessary; NIL if unreadable (I-352) | Identity: pre if the lookup is read-only [OPEN]; CalcMenuSize: undoc | Returns | — |
| AppendMenu | RA-P8, RA-P21 | The menu's menuProc is guest code; CalcMenuSize afterwards [BOTH name AppendMenu] | pre | Returns | Link to mSizeMsg [INF] |
| AddResMenu | RA-P8 (1985 scope), RA-P21 | As AppendMenu; scans every open resource file's names | pre | Returns | Issues SetResLoad(TRUE) (I-353) |
| InsertMenu | RA-P21 | Appendix B | pre / undoc | Returns | Retains the menu handle in the menu list |
| DrawMenuBar | RA-P21 | Appendix B | pre / undoc | Returns | No MDEF use documented for the bar |
| MenuSelect | RA-P7, RA-P10, RA-P11, RA-P21 | Any pulled-down menu's MDEF; MenuHook; MBarHook (1985); an accessory menu chosen; bits behind the menu are saved in the application heap (I-355) | Hooks and menuProcs: pre. Choice: during | Returns; MBarHook can abort | — |
| MenuKey | RA-P11, RA-P21 | The key equivalent belongs to an accessory menu (ID < 0) | pre [INF: computable from the menu list] | Returns | — |
| HiliteMenu | RA-P21 | Appendix B | pre / undoc | Returns | Called by accessories handling accMenu (nested) |
| GetItem | None | — | — | Returns | Not in Appendix B |
| OpenDeskAcc | RA-P14 (open), RA-P1/P4 (the accessory's window), RA-P21, RA-P23? | Always, for the named accessory | pre (the name) | Returns; result undefined on failure (I-440) | May change the current port (I-440 warning) |
| CloseDeskAcc | RA-P14 (close), RA-P6/P17 [INF] | Always | pre | Returns | Not in Appendix B, yet runs accessory code |
| SystemClick | RA-P12, RA-P17 (click), RA-P4 (via SelectWindow), DragWindow chain, TrackGoAway chain, RA-P14 (close request), RA-P21 | The click part; DeskHook ≠ 0 with a desktop click | pre (part, DeskHook, window) | Returns | I-441; DS-8/9 [BOTH] |
| SystemEdit | RA-P13 (accUndo–accClear), RA-P21 | The active window belongs to an accessory | pre (FrontWindow's windowKind < 0 [INF]) | Returns | I-442; DS-9 |
| SystemTask | RA-P13 (accRun, accCursor) | Any open driver with dNeedTime and an elapsed drvrDelay; an active accessory | pre (open drivers) / during (time) | Returns | Not in Appendix B, yet runs driver code |

Counts:
- 9 of the 41 routines have no guest path of their own.
- 7 have only the conditional grow-zone path.
- 1, InitDialogs, runs no guest code but stores the resume procedure.
- 24 have at least one direct or indirect guest-code path, documented,
  inferred or undocumented-possible. ExitToShell is counted here because of
  RA-P18; NewMenu and GetMenu are counted for RA-P8, whose trigger is
  undocumented.

## 4. Corrections and additions to existing records

| Record | Correction or addition |
| --- | --- |
| first-application-dispatch-profiles.md section 4 | Add RA-P11 to MenuSelect and MenuKey. Add RA-P15 and RA-P16 to GetNextEvent. Add RA-P18 to ExitToShell. Add RA-P5 to FindWindow. Give CloseWindow/DisposeWindow RA-P6 and RA-P17, and DragWindow RA-P17. Add AppendMenu (and, under 1985, AddResMenu) for RA-P8. Add RA-P20. Add the RA-P13 accCursor message and other dNeedTime drivers to SystemTask |
| Same | FindWindow does not call DeskHook. SystemClick does, after FindWindow returned inSysWindow (I-288; WM-27) |
| Same | InitWindows' initial paint uses DeskPattern. DeskHook is used "any subsequent time" the desktop needs drawing (I-282; WM-20) |
| Same | OpenDeskAcc and CloseDeskAcc reaching the open and close routines is documented (I-440, I-445/446; DS-7/8, DS-13/14), not an inference |
| Same, section 4 completion wording | The lead review already rejected "any call through an unloaded jump-table entry goes through LoadSeg first" for Toolbox traps. Nothing here reinstates it |
| callback-catalog-draft.md | Add call sites: journaling driver (RA-P15); accMenu through SystemMenu (RA-P11); goodBye from heap reinitialization (RA-P18); CalcMenuSize mSizeMsg (RA-P8); windowPic picture drawing (RA-P20). D4 should name accCursor and accMenu separately from accEvent |
| callback-catalog-draft.md, G2 and C2 rows | Driver open and close routines need not preserve any registers, and synchronous portions may use all registers (II-193). So the Pascal-callback rule G4 does not apply to RA-P11–P15 and RA-P18 |

## 5. Retained pointers and lifetimes

Labels: [DOC] explicitly documented retention or copying; [INF] inferred;
[UNK] lifetime unknown.

| Label | Retained item | Retained by | Documented ownership, locking and release | Application transition |
| --- | --- | --- | --- | --- |
| RA-L1 | QuickDraw globals pointer at (A5); the globals area | InitGraf [DOC I-163] | Application A5 world; no release documented | Gone with the A5 world [INF] |
| RA-L2 | thePort (current GrafPtr) | SetPort [DOC I-165]; OpenDeskAcc may change it (I-440); accessories must restore it (I-447) | No documented reset when the port's window is closed | [UNK]. Whether CloseWindow clears or leaves a dangling thePort is undocumented |
| RA-L3 | Changed visRgn between BeginUpdate and EndUpdate | Window's port [DOC I-292/293] | Must be balanced | Unbalanced state at exit [UNK] |
| RA-L4 | Window record storage (caller wStorage), window list links, titleHandle, windowDefProc, dataHandle, windowPic, refCon | NewWindow / GetNewWindow [DOC I-282/283, I-276/277] | CloseWindow releases associated structures but not the record; DisposeWindow also releases the record (I-283/284). refCon handles are the application's to release; windowPic is killed as a non-resource picture (I-284). Title copying [INF from titleHandle] | Window list in the application heap; reinitialization discards it [INF] |
| RA-L5 | Hook and code globals: DeskHook, DragHook, MenuHook, MBarHook, ResErrProc, JournalFlag / JournalRef, ScrDmpEnb, SEvtEnb, ResumeProc, DABeeper; zone grow-zone function | Application stores them (or InitDialogs / SetGrowZone) | Documented initializers: MenuHook and MBarHook ← 0 by InitMenus (I-356, 1985 only); ResumeProc ← the argument and DABeeper ← standard by InitDialogs (I-411); the application zone's grow-zone ← NIL by InitApplZone (II-28). Others are only "normally 0" (I-282, I-116) | [UNK]. DeskHook, DragHook, ResErrProc and JournalFlag/Ref have no documented reset, so a pointer into a retired application zone could survive (HL-E12) |
| RA-L6 | Activate pointers: CurActivate, CurDeactive | Window Manager [DOC I-280] | The application may clear them | CloseWindow discards update events (I-284); its effect on pending activate pointers is [UNK] |
| RA-L7 | GhostWindow | Application [DOC I-287] | Application-owned | [UNK] after window disposal |
| RA-L8 | WMgrPort (nonrelocatable), GrayRgn, DeskPattern | InitWindows [DOC I-282] | In the application heap; call InitWindows from the main segment | Lost when the heap is reinitialized; the next application calls InitWindows [INF] |
| RA-L9 | Menu list; menu handles; menuProc (MDEF) handles | InitMenus, InsertMenu, NewMenu, GetMenu [DOC I-351–354, I-374] | DeleteMenu and ClearMenuBar don't release menus; GetMenu menus are resources (ReleaseResource); NewMenu menus use DisposeMenu (I-352) | Application heap [INF] |
| RA-L10 | TextEdit scrap handle | TEInit [DOC I-383] | — | Application heap [INF] |
| RA-L11 | Accessory driver, device control entry, unit table entry, accessory window (windowKind = refNum), dCtlStorage | OpenDeskAcc and the open routine [DOC I-440, I-445; II-189] | The device control entry is relocatable in the system heap, locked while open (II-189). The close routine disposes of the window and storage and NILs the window pointer (I-446) | Accessories go away when the application heap is released (I-440). dCtlStorage into the application heap is NILed at reinitialization (II-190). goodBye precedes reinitialization (II-188/189) |
| RA-L12 | WDEF, MDEF and FKEY code handles | Resource Manager / managers [DOC I-298, I-362] | Resource handles; locking during calls is [UNK] | Application-heap resources NILed in the map by RsrcZoneInit (I-114) [INF] |
| RA-L13 | Event records passed to accessories or DeskHook (A0); journaling csParam data pointers | Caller frames [DOC I-288, I-262] | Valid for the call only [INF] | — |

The epoch and raw-address limits from HL-E6 apply: a mapped or numerically
valid address does not prove a live manager object, and an epoch cannot detect
reuse of the same raw address.

## 6. Can unsupported re-entry be refused before effects?

| Path | Condition known before effects | Discovered during | Undocumented | Missing evidence before promising pre-effect refusal |
| --- | --- | --- | --- | --- |
| RA-P1–P6 WDEF | Existing windows' windowDefProc handles; procID for New/GetNewWindow | Which windows get redrawn or hit-tested | The read-only resource resolution of procID, including whether an application WDEF ID 0 overrides the standard one [INF from search order] | A defined resource-chain search contract; a map from a handle to an owned or guest identity |
| RA-P7/P8 MDEF | menuProc handles of the menu or all menus in the list | Which menu is pulled down | CalcMenuSize from GetMenu/NewMenu; 1985 versus PE caller scope | The complete list of CalcMenuSize callers |
| RA-P9/P10/P17 hooks | Global values | Desktop exposure geometry | — | Assurance that no guest code (including interrupt code) can change a hook mid-call |
| RA-P11–P14 accessories | Open drivers and accessories; MBarEnable; menu IDs < 0; FrontWindow kind | The user's menu choice; the next event | Order of dequeue and SystemEvent | A defined read-only next-event evaluation, or a conservative refusal whenever any guest driver is open |
| RA-P15 journaling | JournalFlag | — | Whether internal Toolbox Button/TickCount calls are journaled | — |
| RA-P16 FKEY | ScrDmpEnb; FKEY resources present | The next event | FKEY entry convention | Next-event evaluation; resource-chain contract |
| RA-P18 goodBye | Driver flags | — | Exact notification order (HL-Q7) | Teardown contract (HL-E12) |
| RA-P19/P20 grafProcs | thePort and window ports' grafProcs; windowPic presence | Which windows are redrawn | txMeasProc use by DrawString | The text-measure caller list |
| RA-P21 grow-zone | Each zone's function pointer | Allocation failure | Which of these routines actually allocate | Per-routine allocation inventory |
| RA-P22 resume | ResumeProc value | System error | Every condition that raises a system error | ClasSICK's own fault-to-SysError mapping (none today) |
| RA-P23 ResErrProc | Global value | — | Internal ResError calls | — |
| RA-P24 interrupts | Installed tasks | Always asynchronous | Interrupt points (K-6) | An interrupt contract |

**Conclusion [INF].** Refusal before effects can be promised only in a
closed-world profile. That profile refuses whenever any enabling state is
present, and prevents guest code from running at all inside admitted routines,
so the state cannot change mid-call. A selective profile that admits some guest
paths needs the missing evidence above for each path it admits.

## 7. Edition differences

| Topic | SRC-0071 | SRC-0068 |
| --- | --- | --- |
| DragHook in TrackGoAway | Yes (I-288) | Only DragWindow (WM-29) |
| MBarHook | Yes (I-356) | Absent (MN-22) |
| InitMenus resets the hooks | Yes (I-356) | Not stated |
| CalcMenuSize callers | "After every routine that changes a menu" (I-361) | AppendMenu, SetItem, SetItemIcon, SetItemStyle (MN-26) |
| SEvtEnb = 0 | SystemEvent always returns FALSE (I-443) | GetNextEvent does not call SystemEvent (EM-22) |
| SystemTask | Accessories "or other device driver" (I-442), including any dNeedTime driver (II-189) | "Each open desk accessory" (DS-10); the driver chapter matches 1985 (DV-20) |
| SystemEvent with null events | Null and mouse-down return FALSE (I-442) | Null, abort and mouse-down (DS-10) |
| Journaling refnum note | — | Standard journaling driver refnum −2, jRefNum (EM-27) |
| Grow-zone result | LONGINT; GZSaveHnd (II-43) | Size; GZCritical (MM-45/46) |
| Resume procedure | resumeProc / ResumeProc; SP = CurStackBase (I-411, II-358) | restartProc, a "fail-safe procedure" / RestProc (DL-18/19); SP to "the bottom of the stack" (EH-5) |
| Driver open result | ioResult; D0 zeroed (II-193) | D0 (DV-25) |

## 8. Open questions

| Label | Question |
| --- | --- |
| RA-Q1 | Entry, register-preservation and return conventions for FKEY code, DeskHook and the ResErrProc call; A5 guarantees at every ordinary call site (CQ-7) |
| RA-Q2 | Whether synchronous Desk Manager Control calls can end in JMP IODone, and what the caller sees |
| RA-Q3 | GetNextEvent's internal order (dequeue, SystemEvent, FKEY, journaling) and whether a read-only peek can predict its outcome |
| RA-Q4 | Whether CloseWindow resets thePort, CurActivate or CurDeactive when they name the closed window |
| RA-Q5 | Whether any routine resets DeskHook, DragHook, ResErrProc or JournalFlag at application start |
| RA-Q6 | Whether Toolbox routines call ResError internally, triggering ResErrProc |
| RA-Q7 | Whether GetMenu or NewMenu call CalcMenuSize; which other 1985 "changing" routines do |
| RA-Q8 | Whether DrawString uses txMeasProc |
| RA-Q9 | Which of the Appendix B routines here actually allocate |
| RA-Q10 | Resource search and override rules that would let an application WDEF, MDEF or FKEY replace a standard ID |
| RA-Q11 | Whether definition and FKEY handles are locked or purgeable during their calls |
| RA-Q12 | MBarHook and DeskHook stack and register cleanup (CQ-3) |
| RA-Q13 | Whether internal Toolbox calls to Button, GetMouse or TickCount are journaled |
| RA-Q14 | January 1984 applicability of every path |

## 9. Engineering proposals

These are not finalized and not historically equivalent.

- **RA-E1. A re-entry set in every routine record.** Each admitted routine
  record carries the RA-P set from section 3 and a pre-effect predicate for each
  path. A routine whose re-entry set is unknown or incomplete is refused, which
  extends SPEC-0029's "unknown records refuse".
- **RA-E2. A closed-world initial profile.** Refuse before any effect when any
  of these holds:
  - DeskHook, DragHook, MenuHook, MBarHook, ResErrProc or JournalFlag is
    non-zero;
  - any zone has a guest grow-zone function;
  - thePort's or the WMgrPort's grafProcs, or those of a window with a picture,
    are non-NIL;
  - any window or menu definition handle is not a ClasSICK-owned identity;
  - any guest driver or accessory is open, MBarEnable is non-zero, or a menu ID
    is below 0;
  - ScrDmpEnb is non-zero while a guest FKEY resource is reachable.

  ResumeProc may be stored but is never invoked; ClasSICK faults report through
  SPEC-0028.
- **RA-E3. No asynchronous guest code.** Refuse installation of interrupt-level
  guest code (VBL tasks, completion routines) in this profile, so no state
  changes asynchronously during an admitted routine.
- **RA-E4. Event-dependent paths.** Either refuse GetNextEvent while any
  accessory, journaling or guest FKEY is possible, or define a read-only
  next-event evaluation identical to the dequeue path, and refuse before
  dequeuing. Never claim pre-effect refusal after a dequeue.
- **RA-E5. Launch scrub.** At application start, clear or validate RA-L5's
  globals as a ClasSICK policy. This is an engineering choice, not history.
  Validate every port, window and menu pointer as a live manager-owned record
  (HL-E12), not merely as mapped memory.
- **RA-E6. Later admission order.** Add paths in this order, each with its own
  call-site record (K-1), completion kind and shared budget:
  1. DragHook and MenuHook (no parameters);
  2. the grafProcs Pascal shapes;
  3. WDEF and MDEF from the application's own resources;
  4. the Device Manager and accessory contract (RA-P11–P14, RA-P18);
  5. journaling and FKEY;
  6. grow-zone, which needs nested allocation;
  7. MBarHook and DeskHook, after their cleanup is settled;
  8. resume, which needs a no-return and system-error contract.
- **RA-E7. No-return inside a callback.** A no-return request inside any
  returning callback stays refused (SPEC-0028/0029). For example, an accessory
  calling ExitToShell from accMenu.

## 10. Review scenarios

These are research-only descriptions. No scenario was executed, and none is a
fixture or test.

| Label | Scenario | What a future contract should state |
| --- | --- | --- |
| RA-S1 | DragHook non-zero when DragWindow is entered | Closed-world refusal before effects; later, repeated callbacks under one budget |
| RA-S2 | A guest callback sets DeskHook while CloseWindow is in progress | Why RA-E2 forbids nested guest code until hooks are re-checked at each call point |
| RA-S3 | JournalFlag non-zero, then GetNextEvent | Refusal before dequeue |
| RA-S4 | The next event is Command-Shift-5 and a guest FKEY 5 exists | Refusal before dequeue, or a documented after-dequeue failure |
| RA-S5 | An accessory menu chosen in MenuSelect | Refusal; later, accMenu → nested HiliteMenu(0) → return |
| RA-S6 | AppendMenu on a menu whose menuProc is guest code | Refusal before the item is appended |
| RA-S7 | NewWindow whose procID resolves to an application WDEF, including ID 0 | Refusal before allocation |
| RA-S8 | CloseWindow while thePort names that window | Retained-pointer retirement or refusal |
| RA-S9 | A window is closed while CurActivate still names it | Stale-global policy |
| RA-S10 | EraseRect with a guest rectProc that faults | Retained effects, caller restoration, no rollback |
| RA-S11 | A NewWindow allocation reaches a guest grow-zone function, which calls EmptyHandle | Nested allocation and budget rules |
| RA-S12 | A returning callback requests ExitToShell | Refusal (SPEC-0029) |
| RA-S13 | A callback exhausts the shared instruction budget | Fault reporting; retained effects |
| RA-S14 | SystemTask with a guest dNeedTime driver | Refusal; later, accRun |
| RA-S15 | ExitToShell with a dNeedGoodBye driver | The current root exit sends no goodBye (an engineering divergence); a future teardown decides |
| RA-S16 | ResumeProc set and a ClasSICK fault occurs | No transfer to resume (engineering) |
| RA-S17 | Hook globals left by a previous application | RA-E5 scrub or launch refusal |
| RA-S18 | A stale hook points into a retired zone whose address was reused | An owned-identity check, not an epoch |
| RA-S19 | Guest VBL task installation | Refusal under RA-E3 |
| RA-S20 | A definition handle has been purged between calls | Reload or refusal ([UNK], RA-Q11) |
| RA-S21 | MenuKey for a key equivalent owned by an accessory menu | Pre-effect refusal from the menu list |
| RA-S22 | SystemClick on the desktop with DeskHook set | D0 = −1, with A0 pointing to the caller's event record; refused under RA-E2 |

## 11. What the next dispatch contract can safely use

**Usable now (under RA-E2's checks):**
- routine records for the nine routines with no guest path of their own;
- the seven grow-zone-only routines, if no guest grow-zone function is
  installed;
- the readable enabling conditions in section 6, as refusal predicates.

SPEC-0029's pure handlers cannot allocate or run guest code, so most of these
routines still need manager contracts.

**Remains unsupported:**
- every guest path RA-P1–P25;
- event-dependent refusal without a defined peek;
- register and mixed hooks (MBarHook, DeskHook);
- any resume transfer;
- interrupt-level guest code;
- any claim of historical equivalence.

## 12. Citation register

**SRC-0071 (PDF page):**
- I-116 (126), I-163 (173), I-165 (175), I-197/198 (207/208)
- I-258 (268), I-261/262 (271/272), I-276/277 (286/287)
- I-280–284 (290–294), I-287–289 (297–299), I-292/293 (302/303)
- I-298–302 (308–312), I-351–353 (361–363), I-355–357 (365–367)
- I-361–364 (371–374), I-383 (393), I-411 (421)
- I-440–447 (450–457)
- II-28 (596), II-42/43 (610/611), II-59 (627)
- II-188–190 (756–758), II-193 (761), II-358 (926)

**SRC-0068 (PDF page):**
- RM-19 (137), QD-70/71 (324/325)
- EM-22 (397), EM-25–27 (400–402)
- WM-20 (428), WM-27 (435), WM-29 (437), WM-38/39 (446/447), WM-41 (449)
- MN-21/22 (517/518), MN-26 (522), MN-28/29 (524/525)
- DL-18/19 (582/583)
- DS-7–11 (615–619), DS-13–15 (621–623)
- MM-45/46 (759/760)
- DV-20 (950), DV-22 (952), DV-25 (955)
- System Error Handler p. 5 (1147)

Prepared by Claude (session configured as `claude-opus-5-5`). Attributed research;
human provenance review pending.
