# First application: stack-dispatch profiles — research note, 2026-10-13

This untracked research note supplements the tracked
[first-application-interfaces.md](first-application-interfaces.md). That
record already gives, for the 41 tier-1 and tier-2 routines, their trap words,
conventions, Pascal signatures, total stack bytes and memory-movement flags.
This note does not repeat those. It adds the three things the runtime plan's
"typed Toolbox stack dispatch" step needs on top:

- each parameter's exact location at routine entry;
- every guest memory span a routine reads or writes through a pointer
  parameter;
- every documented way a routine can run guest code before it returns.

Nothing here was implemented or executed. The labels are local; this note
assigns no stable IDs. Checkout: HEAD `d9c0f55` ("Implement bounded guest
sessions and explicit exit boundary").

## Sources and labels

- **SRC-0071** (1985), SHA-256 `b65fe8ef…1d97`. Page mapping: I-n = PDF n + 10;
  II-n = PDF n + 568; III-n = PDF n + 1003.
- **SRC-0068** (Promotional Edition), SHA-256 `92490207…b237`. Chapters are
  paged separately and cited with the edition's index codes: WM (5/30/84), MN
  (9/24/84), DS (8/22/84), QD (3/2/83).
- **Labels:**
  - [BOTH] both editions agree;
  - [DOC85] 1985 only;
  - [INF] derived from documented facts;
  - [ENG] ClasSICK proposal;
  - [OPEN] unresolved.
- **Excluded:** SRC-0070, sample code, Apple implementation, ROM, binary and
  emulator. The manual's GrowWindow example on I-91 is not used.

## 1. The frame rule

I-90/91 (PDF 100/101) [BOTH]; the Promotional Edition's assembly chapter p. 9
(PDF 107) gives the same rule.

**Sizes.** Every parameter and every function result occupies 2 or 4 bytes on
the stack:
- 2 bytes: INTEGER; BOOLEAN (value in bit 0 of the high-order byte); CHAR (value
  in the low-order byte).
- 4 bytes: LONGINT; Ptr and Handle; any VAR parameter (the variable's address);
  STRING[n] (a pointer to its length byte); a record or array of 4 bytes or
  fewer (its contents); a larger record or array (a pointer to it).

**Calling and returning.**
1. The caller reserves result space for a function.
2. It pushes the parameters in Pascal declaration order.
3. It executes the trap. The trap dispatcher removes the extra status word.
4. On entry, 0(SP) holds the return address and the last parameter is nearest
   it.
5. The routine removes its own parameters. A function leaves its result on top
   of the stack.

[INF] So the return address and the parameters, 4 + n bytes in all, are gone
when control returns to the caller. SP then points at the result slot, or at
whatever lay beneath the frame for a procedure.

## 2. Entry frames [INF]

Generated mechanically from the signatures in first-application-interfaces.md,
section 2, using the sizes above. Offsets are from SP at routine entry, with the
return address at 0(SP).

"Removed" counts the return address plus the parameters. FlushEvents is omitted
because it is register-based (II-69).

| Routine | Word | Tier | Parameters at entry | Result slot | Removed |
| --- | --- | --- | --- | --- | --- |
| InitGraf | A86E | 1 | 4(SP) globalPtr | — | 8 |
| InitFonts | A8FE | 1 | — | — | 4 |
| InitWindows | A912 | 1 | — | — | 4 |
| InitCursor | A850 | 1 | — | — | 4 |
| GetNewWindow | A9BD | 1 | 12(SP) windowID; 8(SP) wStorage; 4(SP) behind | 14(SP), 4 bytes | 14 |
| NewWindow | A913 | 1 | 26(SP) wStorage; 22(SP) boundsRect [ptr→8-byte Rect]; 18(SP) title [ptr→string]; 16(SP) visible [bit 0 of high byte]; 14(SP) procID; 10(SP) behind; 8(SP) goAwayFlag [bit 0 of high byte]; 4(SP) refCon | 30(SP), 4 bytes | 30 |
| SetPort | A873 | 1 | 4(SP) port | — | 8 |
| BeginUpdate | A922 | 1 | 4(SP) theWindow | — | 8 |
| EndUpdate | A923 | 1 | 4(SP) theWindow | — | 8 |
| EraseRect | A8A3 | 1 | 4(SP) r [ptr→8-byte Rect] | — | 8 |
| MoveTo | A893 | 1 | 6(SP) h; 4(SP) v | — | 8 |
| DrawString | A884 | 1 | 4(SP) s [ptr→string] | — | 8 |
| FrameRect | A8A1 | 1 | 4(SP) r [ptr→8-byte Rect] | — | 8 |
| GetNextEvent | A970 | 1 | 8(SP) eventMask; 4(SP) theEvent [VAR addr] | 10(SP), 2 bytes (bit 0 of high byte) | 10 |
| FindWindow | A92C | 1 | 8(SP) thePt [contents]; 4(SP) whichWindow [VAR addr] | 12(SP), 2 bytes | 12 |
| DragWindow | A925 | 1 | 12(SP) theWindow; 8(SP) startPt [contents]; 4(SP) boundsRect [ptr→8-byte Rect] | — | 16 |
| SelectWindow | A91F | 1 | 4(SP) theWindow | — | 8 |
| TrackGoAway | A91E | 1 | 8(SP) theWindow; 4(SP) thePt [contents] | 12(SP), 2 bytes (bit 0 of high byte) | 12 |
| CloseWindow | A92D | 1 | 4(SP) theWindow | — | 8 |
| DisposeWindow | A914 | 1 | 4(SP) theWindow | — | 8 |
| FrontWindow | A924 | 1 | — | 4(SP), 4 bytes | 4 |
| ExitToShell | A9F4 | 1 | — | — | none: does not return (II-59) |
| InitMenus | A930 | 2 | — | — | 4 |
| TEInit | A9CC | 2 | — | — | 4 |
| InitDialogs | A97B | 2 | 4(SP) resumeProc | — | 8 |
| NewMenu | A931 | 2 | 8(SP) menuID; 4(SP) menuTitle [ptr→string] | 10(SP), 4 bytes | 10 |
| GetMenu | A9BF | 2 | 4(SP) resourceID | 6(SP), 4 bytes | 6 |
| AppendMenu | A933 | 2 | 8(SP) theMenu; 4(SP) data [ptr→string] | — | 12 |
| AddResMenu | A94D | 2 | 8(SP) theMenu; 4(SP) theType [contents] | — | 12 |
| InsertMenu | A935 | 2 | 6(SP) theMenu; 4(SP) beforeID | — | 10 |
| DrawMenuBar | A937 | 2 | — | — | 4 |
| MenuSelect | A93D | 2 | 4(SP) startPt [contents] | 8(SP), 4 bytes | 8 |
| MenuKey | A93E | 2 | 4(SP) ch [low byte] | 6(SP), 4 bytes | 6 |
| HiliteMenu | A938 | 2 | 4(SP) menuID | — | 6 |
| GetItem | A946 | 2 | 10(SP) theMenu; 8(SP) item; 4(SP) itemString [VAR addr] | — | 14 |
| OpenDeskAcc | A9B6 | 2 | 4(SP) theAcc [ptr→string] | 8(SP), 2 bytes | 8 |
| CloseDeskAcc | A9B7 | 2 | 4(SP) refNum | — | 6 |
| SystemClick | A9B3 | 2 | 8(SP) theEvent [ptr→16-byte record]; 4(SP) theWindow | — | 12 |
| SystemEdit | A9C2 | 2 | 4(SP) editCmd | 6(SP), 2 bytes (bit 0 of high byte) | 6 |
| SystemTask | A9B4 | 2 | — | — | 4 |

Checks against the existing record: every "Stack bytes" total there equals
"Removed − 4" here, and every result size matches.

## 3. Guest memory reached through pointer parameters

All sizes are guest bytes. A Str255 is read as its length byte plus that many
characters, at most 256 bytes [INF from I-91 and the type]. "Kept" means the
routine stores the pointer for later use, so it must stay valid after the call
returns.

| Routine | Parameter | Access | Span | Kept | Basis |
| --- | --- | --- | --- | --- | --- |
| InitGraf | globalPtr | Writes the QuickDraw globals in reverse order, from the address of thePort downward; also writes the address into (A5) | The 206-byte `grafSize` area ending 4 bytes above globalPtr [INF]; its private layout is undocumented | Yes | I-162, I-163, I-209 [DOC85]; QD-34 |
| GetNewWindow | wStorage | If non-NIL, the window record is stored there; NIL allocates it | One WindowRecord. The 1985 summary names its size `windowSize` (I-308) but prints no value [OPEN]; it can be derived from the field list (I-276) [INF] | Yes, in the window list | I-283 |
| NewWindow | wStorage | Same as GetNewWindow | One WindowRecord | Yes | I-282 (PDF 292) [BOTH: WM-21] |
| NewWindow | boundsRect | Read | 8 bytes | No | I-282; I-91 |
| NewWindow | title | Read | Up to 256 bytes | Copied, not kept [INF] | I-282 |
| SetPort | port | Becomes thePort | Writes 4 bytes into the QuickDraw globals | Yes | I-165 |
| EraseRect, FrameRect | r | Read | 8 bytes | No | I-176, I-177 |
| DrawString | s | Read | Up to 256 bytes | No | I-172 |
| GetNextEvent | theEvent | Written | 16 bytes (EventRecord, I-249) | No | I-257 (PDF 267): "The event is returned in the parameter theEvent" |
| FindWindow | whichWindow | Written | 4 bytes | No | I-287 (PDF 297) |
| DragWindow | boundsRect | Read | 8 bytes | No | I-289 |
| NewMenu | menuTitle | Read | Up to 256 bytes | Copied [INF] | I-351 |
| AppendMenu | data | Read | Up to 256 bytes | No | I-352 |
| GetItem | itemString | Written | 1 + length, up to 256 bytes; the caller's variable is a full Str255 [INF] | No | I-358 (PDF 368) |
| OpenDeskAcc | theAcc | Read | Up to 256 bytes | No | I-440 |
| SystemClick | theEvent | Read; a by-value record of more than 4 bytes is passed by address | 16 bytes | No | I-441; I-91 |
| InitDialogs | resumeProc | Stored and not dereferenced during the call [INF]; used later by the System Error Handler's Resume | None at call time | Yes | I-411; II-358 |

Point, ResType, INTEGER, CHAR and BOOLEAN parameters are passed by contents and
reach no memory. WindowPtr and MenuHandle parameters name system-owned records
that the routine itself reads and writes. Validating them is the manager's job,
not the dispatcher's span check [ENG].

## 4. Documented ways these routines can run guest code

These paths matter because a typed dispatcher must allow nested guest execution
inside a call. SPEC-0028 sessions and returning callbacks are the existing
mechanism; the lead review's prerequisite 2 calls for completion kinds.

| Routine | What it can run | Condition | Basis |
| --- | --- | --- | --- |
| GetNextEvent | A desk accessory's control routine (accEvent), through SystemEvent | The event is for a desk accessory (activate, update, keyboard, mouse-up) | I-258 (PDF 268), I-446 [BOTH: DS-14] |
| SystemClick | A desk accessory's control routine (accEvent) | Mouse-down in a system window | I-446 (PDF 456) [BOTH: DS-14] |
| SystemEdit | The active accessory, which handles the editing command (accUndo to accClear) | The active window belongs to a desk accessory | I-442 (PDF 452), I-446 |
| SystemTask | Control routine with accRun; with accCursor while an accessory is active | An open driver has dNeedTime and its period has passed | I-447 (PDF 457) [BOTH: DS-15] |
| OpenDeskAcc, CloseDeskAcc | The accessory's open or close routine [INF: opening or closing a driver] | Always, for the named or referenced accessory | I-440 (PDF 450) |
| DragWindow | DragHook, via DragGrayRgn | DragHook non-zero | I-289 (PDF 299) [BOTH: WM-29] |
| TrackGoAway | DragHook | DragHook non-zero | I-288 (PDF 298) [DOC85: not in the Promotional Edition] |
| MenuSelect | MenuHook while the button is down; MBarHook before a menu is drawn; the menu's definition procedure | Hook non-zero; a menu whose definition procedure was supplied by the application | I-356 (PDF 366), I-362 (PDF 372) [MenuHook BOTH: MN-22; MBarHook DOC85] |
| NewWindow, GetNewWindow and the window routines that draw, hit-test or compute regions (SelectWindow, DragWindow, TrackGoAway, FindWindow, CloseWindow, DisposeWindow, BeginUpdate) | The window definition function | The window's definition ID names an application-supplied resource | I-298 (PDF 308). NewWindow "asks the window definition function to calculate those regions" (I-282). Which routine calls it for which message is in the callback catalog draft, not repeated here |
| EraseRect, FrameRect, DrawString, and Window Manager drawing | The port's grafProcs bottleneck routines | thePort's grafProcs is non-NIL | I-197 (PDF 207) [BOTH: QD-70 (3/2/83)] |
| Every routine marked "moves memory" | The application zone's grow-zone function | One is installed and an allocation fails otherwise | II-42 |

Also documented, but not guest code:
- GetNextEvent mounts the volume itself on disk-inserted events, by calling
  MountVol (I-258).
- OpenDeskAcc may leave a different current port; I-440 tells applications to
  save and restore it around the call.

**Completion kinds** [INF]:
- Every routine in the set returns normally except ExitToShell, which never
  returns (II-59).
- None is a continuation. But any call through an unloaded jump-table entry
  goes through LoadSeg first (II-60), so the dispatcher sees a continuation
  before many of these calls.

## 5. Proposed dispatcher record and checks [ENG]

For each stack-based routine, a typed record could hold:
- the trap word;
- an ordered list of parameters, each with a class (int16, int32, bool16,
  char16, ptr, VAR ptr, by-value record of 4 bytes or less, by-address record),
  its entry offset from section 2, and an access tuple for pointer classes from
  section 3 (read or write, span rule, kept or not);
- the result size and encoding;
- the removed-byte count;
- a completion kind (returns, no-return, continuation);
- a re-entry set from section 4.

**Checks before any effect.**
1. Validate the whole frame span from SP up to the result slot.
2. Validate each pointer span. For a Str255 read, check the length byte first,
   then 1 + length.
3. Validate written spans, such as the 16-byte EventRecord, before the routine
   runs.

Kept pointers need a lifetime rule tied to the heap lifecycle draft. A kept
pointer into the application zone becomes stale at reset (HL-E6, HL-E12).

**Re-entry.** A routine with a non-empty re-entry set can run nested guest
code, so it must be dispatched in a mode that allows nested returning calls
under the same budget tree (SPEC-0028). For a first profile with no desk
accessories, no hooks and no custom definition resources, each re-entry
condition can be detected and refused explicitly instead of silently ignored.

## 6. Open questions

1. **Condition codes** after a stack-based call are unspecified (SPEC-0017 Q10).
   A dispatcher should not promise them.
2. **WindowRecord size.** No numeric size is printed in either edition's text I
   checked. A profile must derive it from the field list (I-276) and record that
   as an inference, or fix its own value.
3. **What InitGraf writes exactly.** Its private globals are undocumented, so
   only the whole 206-byte area can be span-checked (AL-5).
4. **Whether the result slot's contents are defined** before a function writes
   it. The book says only that the caller reserves space. [INF] Callers should
   not rely on it.
5. **January 1984.** Unknown, as for all of these records.
