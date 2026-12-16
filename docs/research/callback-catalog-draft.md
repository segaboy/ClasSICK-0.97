# Calls from the system into application code — research draft, 2026-10-13

Research draft prepared by Claude. It is not a specification, assigns no stable
identifiers, changes no code and is not committed. It catalogs every place in
the published 1985 *Inside Macintosh* where the Toolbox or Operating System
calls code that an application, desk accessory or resource supplies, with each
call's documented shape and rules, cross-checked against the March 1985
Promotional Edition.

It serves steps 1, 3 and 4 of the
[68000 application runtime plan](../development/m68k-runtime-plan.md): the
interface registry's code-class parameters and signatures, the call-into-guest
service, and typed dispatch. The companion
[callback-catalog-draft.json](callback-catalog-draft.json) holds the same
catalog in machine-readable form.

## Sources, identity checks and labels

| Source | Identity verified 2026-10-13 | Page mapping and check |
| --- | --- | --- |
| **SRC-0071**, *Inside Macintosh* I–III (1985), owner's PDF | 19,245,372 bytes; SHA-256 `b65fe8ef…1d97`; 1,284 pages; matches the record | I = PDF − 10, II = PDF − 568, III = PDF − 1003. The printed footer of every cited page was checked (section 12). |
| **SRC-0068**, Promotional Edition (March 1985), local scan | 53,888,388 bytes; SHA-1 `4ed5b3c2…f13c5`; SHA-256 `92490207…b237`; 1,326 pages; matches | Each chapter is paged separately. Citations use the edition's own index codes (for example **DL-24** is Dialog Manager page 24), with the chapter's date. The printed header of every cited page was checked (section 12). |

Text came from poppler `pdftotext -layout` 24.02.0, regenerated from both
verified PDFs for this draft. The Promotional Edition page header on PDF 116 was
checked by image because its text extraction misreads it.

Labels:

- **[BOTH]** documented in both editions with the same meaning.
- **[DOC85]** documented in SRC-0071 only.
- **[DIFF]** the editions disagree; both readings are kept.
- **[INF]** inferred from documented facts.
- **[ENG]** original ClasSICK proposal.
- **[OPEN]** undocumented or unresolved.

Neither edition is evidence of January 1984 behavior. Every Promotional Edition
chapter cited here is dated between 3/2/83 and 1/31/85.

No manual sample code, equate file, Apple resource, application, disk image,
ROM, emulator source or third-party implementation is an input. Signatures
below are interface facts (parameter names, Pascal types, order and results),
cited, not copied as code.

## 1. Main findings

1. **There are about forty distinct call sites** (section 6), in six convention
   classes (section 3). A single "Pascal procedure pointer" model covers fewer
   than half of them.
2. **The signature belongs to the call site, not the pointer.** A TrackControl
   action procedure takes no parameters when the mouse went down in an
   indicator, and two parameters otherwise. The same pointer can be stored as a
   control's default (I-324). DeskHook's meaning depends on D0 (I-282, I-288).
3. **Many hooks are register-based even inside the Toolbox.** Examples:
   - TextEdit's word-break routine returns its answer in the Z flag (I-380).
   - The click-loop routine returns D0 = 1 and must preserve D2 (I-380).
   - MBarHook takes a stack parameter but returns in D0, and nothing says who
     removes the parameter (I-356).
4. **Four rules govern every callback** [BOTH]:
   - a routine passed to the system must be stack-based (I-93; AL-12);
   - it may rely on no register except A5 (I-95; AL-14);
   - Pascal-callable code preserves A2–A6 and D3–D7 and removes its own
     parameters (I-97; AL-18);
   - parameters and results take the forms in I-91 (AL-10).
5. **Interrupt-level code has its own register sets and no A5 guarantee.**
   Completion routines may change only A0, A1 and D0–D2; VBL tasks only A0–A3
   and D0–D3. Neither may use the Memory Manager (II-99, II-181–182,
   II-231, II-349–351; III-211). The 1985 edition tells such code to set A5
   itself with SetUpA5 (II-386); the Promotional Edition has no SetUpA5.
6. **One entry is never returned from.** The resume procedure is jumped to with
   A5 restored and the stack discarded (II-358).
7. **Several low-memory globals hold system routines that applications may
   call or replace:** DABeeper, TEDoText, TERecal, JFetch, JStash, JIODone and
   the interrupt vector tables (III-227–231). ClasSICK's own versions need guest
   identities, as trap routines do (SPEC-0020).
8. **The editions disagree in ways that matter.** MBarHook, SetUpA5 and the
   completion-routine register rules are absent from the Promotional Edition.
   The Pascal installation of TextEdit hooks differs. The resume procedure was
   called a "restart" or "fail-safe" procedure in 7/6/84. SetResPurge installs a
   purge-warning procedure in 1985 but a grow zone function in 10/9/84
   (section 8).

## 2. General rules

| ID | Rule | 1985 | Promotional Edition |
| --- | --- | --- | --- |
| G1 | A routine of yours that the system calls must be stack-based | I-93 | AL-12 (1/22/85) [BOTH] |
| G2 | Such a routine may rely on no register except A5, which shouldn't change | I-95 | AL-14 [BOTH] |
| G3 | `CurrentA5` always holds the correct A5; some system code relies on A5 | I-95 | Global listed at MM-59 (10/9/84); the warning paragraph was not found [DIFF] |
| G4 | Pascal-callable routines preserve A2–A6 and D3–D7 and remove their own parameters; a routine reached through the trap mechanism (a patch) follows the same conventions | I-97 | AL-18 [BOTH] |
| G5 | Representation of parameters and function results: INTEGER 2 bytes; LONGINT 4; BOOLEAN 2 with the value in bit 0 of the high-order byte; Ptr, Handle and VAR parameters 4 (an address); records of 4 bytes or less by value, otherwise by address; the caller reserves result space before pushing the parameters | I-91 | AL-10 [BOTH] |
| G6 | Interrupt-level code must not call the Memory Manager, directly or indirectly, or rely on unlocked handles; Appendix B lists routines that may move memory | II-99, II-349, III-211 | VR-4 says only that memory is "neither allocated nor released" [DIFF] |
| G7 | Interrupt-level code that uses application globals must set A5 itself; SetUpA5 and RestoreA5 are "Not in ROM" | II-99, II-182, II-349, II-386 | Not found [DIFF] |
| G8 | Applications run in supervisor mode on one stack; the stack pointer must stay even | I-92 (SPEC-0017) | AL-12 [BOTH] |

## 3. What the system passes and expects, by convention class

| Class | Entry | Exit | Preserved by the callee | Return |
| --- | --- | --- | --- | --- |
| **C1 Pascal stack** | Result space, then parameters in declaration order (G5); return address on top | Result in the reserved space | A2–A6, D3–D7 (G4) | RTS after removing its parameters |
| **C2 Register** | Per call site (section 7) | Registers or condition codes per call site | Per call site; often stated as "may destroy" or "must preserve" lists | RTS |
| **C3 Mixed** | Stack parameter | Register result | Not stated | Not stated [OPEN] |
| **C4 Interrupt** | Per call site; often undocumented | Per call site | All but a documented scratch set | RTS, or JMP IODone where the work completes an I/O request |
| **C5 Dispatched code resource** | Message or selector, then a routine-specific shape | As defined by the resource type | As C1 or C2 | As C1 or C2 |
| **C6 Jump entry** | A5 restored, stack pointer reset, stack discarded | Never returns | — | — |

## 4. Edition-independent caution

Several Pascal-facing installers are "Not in ROM": SetWordBreak, SetClikLoop
(I-390), SetUpA5 (II-386), StartSound (II-231), GZSaveHnd (II-43). **[INF]** Such
routines live in the application's own linked library code. The system itself
only ever calls the register-convention routine stored in the field, so
ClasSICK must implement the register convention, not the glue. The application
brings its own glue.

## 5. How the catalog is organized

Entries are grouped by how the code reaches the system:

- A: passed as a call parameter;
- B: stored in a low-memory global;
- C: stored in a record field;
- D: code resources;
- E: interrupt and I/O handlers.

Every entry is also in the JSON file with fields for the registry.

## 6. The catalog (summary)

| ID | Call site | How installed | Class | Shape | 1985 | Promotional Edition |
| --- | --- | --- | --- | --- | --- | --- |
| A1 | DragGrayRgn action procedure | `actionProc` parameter | C1 | No parameters; called repeatedly while the button is down; NIL means none | I-294–295 | WM-35 (5/30/84) [BOTH] |
| A2 | TrackControl action procedure, indicator part | `actionProc` parameter or control default | C1 | No parameters; the mouse may be outside the part | I-324 | CM-20 (5/30/84) [BOTH] |
| A3 | TrackControl action procedure, other parts | Same pointer slot as A2 | C1 | `(theControl: ControlHandle; partCode: INTEGER)`; partCode 0 when outside the part | I-324 | CM-20 [BOTH] |
| A4 | ModalDialog filter function; also Alert, StopAlert, NoteAlert, CautionAlert, SFPPutFile and SFPGetFile | `filterProc` parameter | C1 | `(theDialog: DialogPtr; VAR theEvent: EventRecord; VAR itemHit: INTEGER) : BOOLEAN`; TRUE means return now with itemHit | I-415–416, I-418–419, I-523, I-526 | DL-24, DL-28, DL-41 (7/6/84) [BOTH] |
| A5 | Standard File dialog hook | `dlgHook` parameter | C1 | `(item: INTEGER; theDialog: DialogPtr) : INTEGER` | I-522, I-526 | PK-29, PK-33 (5/7/84); the meaning of fake item 100 differs [DIFF] |
| A6 | Standard File file filter | `fileFilter` parameter | C1 | `(paramBlock: ParmBlkPtr) : BOOLEAN`; FALSE means show the file | I-524 | PK-31 [BOTH] |
| A7 | Alert sound procedure | ErrorSound | C1 | `(soundNo: INTEGER)`; NIL means no sound or blinking | I-409, I-411 | DL-16, DL-19, DL-40 [BOTH] |
| A8 | Grow zone function | SetGrowZone (register trap, A0 = pointer), InitZone | C1 | `(cbNeeded: Size)` returning LONGINT (1985) or Size (10/9/84); nonzero means compact and retry, 0 means give up; it must honor GZSaveHnd | II-42–43 | MM-45–46 [DIFF]: 10/9/84 also has GZCritical and "critical" cases |
| A9 | Resume procedure | InitDialogs parameter; global ResumeProc | C6 | Jumped to after the Resume button; A5 restored; the stack pointer is set to CurStackBase and the stack thrown away | I-411; II-358–359 | DL-18–19 (7/6/84) call it a restart "fail-safe procedure" with global RestProc; EH-5 (9/26/84) calls it a resume procedure [DIFF] |
| A10 | Printing background procedure | `pIdleProc` field of the print record's job subrecord | C1 | No parameters, no result; must restore the printing port; the Printing Manager is not reentrant | II-151–154 | PR-16–18 (6/11/84) [BOTH] |
| A11 | StartSound completion routine | `completionRtn` parameter; −1 means synchronous, NIL none | C4 | Interrupt level; may change only A0, A1 and D0–D2 (1985); entry registers not stated | II-231 | SN-13 (11/15/84) gives interrupt level and no Memory Manager, but no register rule [DIFF] |
| B1 | DeskHook | Global, $A6C | C2 | D0 = 0: paint the desktop (`thePort^.clipRgn` with DeskPattern). D0 = −1: mouse-down on the desktop, A0 = event record; FindWindow then returns inSysWindow and SystemClick calls the hook | I-282, I-288; III-228 | WM-20, WM-27 (5/30/84) [BOTH] |
| B2 | DragHook | Global, $9F6 | C1 | No parameters; called repeatedly while the button is down | I-288–290, I-295, I-324; III-228 | WM-29: only DragWindow, which passes it as DragGrayRgn's actionProc. 1985 adds TrackGoAway, GrowWindow and TrackControl, and calls it after any actionProc [DIFF] |
| B3 | MenuHook | Global, $A30 | C1 | No parameters; called repeatedly during MenuSelect; InitMenus sets 0 | I-356; III-229 | MN-22 (9/24/84) [BOTH] |
| B4 | MBarHook | Global, $A2C | C3 | Called after the title is highlighted and the menu rectangle computed, before drawing. Gets a pointer to the menu rectangle on the stack; returns D0 = 0 normally, 1 to abort MenuSelect | I-356; III-229 | Not found [DIFF] |
| B5 | ResErrProc | Global, $AF2 | C2 | Before the ResError function returns a result other than noErr, it puts that code in D0 and calls the procedure | I-116; III-229 | RM-19 (11/28/84) [BOTH] |
| B6 | DABeeper | Global, $A9C; set by ErrorSound | — | Address of the current sound procedure (A7) | I-411; III-227 | DL-19, DL-42 [BOTH] |
| B7 | TEDoText | Global, $A70 | C2 | A system routine applications may call. Entry: A3 = locked edit record, D3/D4 = first/last character, D7 = operation (0 hit-test, 1 highlight, −1 display, −2 position the pen for the caret). Exit: A0 = current port, D0 = position or −1 when hit-testing | I-391; III-230 | TE-26, TE-31 (1/14/85) [BOTH] |
| B8 | TERecal | Global, $A74 | C2 | Called by TECalText. Entry: A3 = locked edit record, D7 = change in length. Exit: D2 = line start; D3/D4 = first/last character to redraw | I-391; III-231 | TE-25, TE-31 ("dereferenced handle") [BOTH] |
| C1 | TextEdit word-break routine | `wordBreak` field; SetWordBreak from Pascal | C2 | Entry: A0 = text, D0 = position (word). Exit: Z clear means break here, Z set means don't. Pascal shape `(text: Ptr; charPos: INTEGER) : BOOLEAN` | I-380, I-390 | TE-12–13, TE-29–30: same registers; the Pascal routine must be named PasWordBreak, behind AsmWordBreak glue [DIFF in glue only] |
| C2 | TextEdit click-loop routine | `clikLoop` field; SetClikLoop from Pascal | C2 | Exit D0 = 1 to continue; 0 aborts TEClick. Must preserve D2. Pascal shape `: BOOLEAN`, TRUE to continue | I-380, I-390 | TE-13, TE-30: PasClikLoop / AsmClikLoop [DIFF in glue only] |
| C3 | TextEdit highlight hook | `highHook` (teHiHook) | C2 | Used instead of InvertRect. A3 = locked edit record; the stack holds the rectangle. May destroy A0, A1 and D0–D2. Stack cleanup is not stated in prose [OPEN] | I-379 | TE-11–12 [BOTH] |
| C4 | TextEdit caret hook | `caretHook` (teCarHook) | C2 | As C3, for the caret's rectangle | I-379 | TE-11–12 [BOTH] |
| C5 | Control default action procedure | `contrlAction` via SetCtlAction; −1 means the CDEF handles it (autoTrack) | C1 | As A2 or A3 | I-324, I-328, I-332 | CM-20 [BOTH] |
| C6 | Dialog userItem procedure | Item list entry via SetDItem | C1 | `(theWindow: WindowPtr; itemNo: INTEGER)`; draws the item | I-405, I-421–422 | DL-11, DL-40 [BOTH] |
| C7 | QuickDraw bottleneck routines (13) | `grafProcs` → QDProcs; SetStdProcs | C1 | Same calling sequences as StdText, StdLine, StdRect, StdRRect, StdOval, StdArc, StdPoly, StdRgn, StdBits, StdComment, StdTxMeas, StdGetPic and StdPutPic | I-197–200 | QD-70–71, QD-86 (3/2/83) [BOTH] |
| C8 | Purge-warning procedure | Zone header `purgeProc` | ? | Called before the Memory Manager purges a block from the zone; shape not given in I–III [OPEN] | II-23 | MM-20 [BOTH, shape also absent] |
| C9 | File Manager completion routine | `ioCompletion` in the parameter block | C4 | Entry: A0 = parameter block, D0 = result code. Interrupt level; may change only A0, A1 and D0–D2; no Memory Manager | II-99 | FL-24 (5/21/84) mentions it only [DIFF] |
| C10 | Device Manager completion routine | `ioCompletion` | C4 | As C9. KillIO calls each pending request's routine with ioResult = abortErr (II-187) | II-181–182, II-187 | DV-9, DV-18 (6/15/84): mentions only, plus the KillIO rule [DIFF on registers] |
| C11 | VBL task | `vblAddr` in a VBLTask record, installed by VInstall | C4 | May use A0–A3 and D0–D3 and must save the rest; RTS; must reset vblCount or be removed; entry registers not stated in I–III [OPEN] | II-349–351 | VR-4–5 (6/15/84): same registers; "memory neither allocated nor released" [BOTH registers, DIFF wording] |
| D1 | Window definition function (`'WDEF'`) | Resource; handle in `windowDefProc` with the variation in the high byte | C5/C1 | `(varCode: INTEGER; theWindow: WindowPtr; message: INTEGER; param: LONGINT) : LONGINT`; per-message meaning of param and the result | I-298–302 | WM-38 (5/30/84; header unreadable, page by sequence) [BOTH] |
| D2 | Control definition function (`'CDEF'`) | Resource; handle in `contrlDefProc` with the variation | C5/C1 | `(varCode: INTEGER; theControl: ControlHandle; message: INTEGER; param: LONGINT) : LONGINT`; nine messages, including autoTrack | I-328–332 | CM-26 [BOTH] |
| D3 | Menu definition procedure (`'MDEF'`) | Resource ID in the menu; handle stored by GetMenu | C5/C1 | `(message: INTEGER; theMenu: MenuHandle; VAR menuRect: Rect; hitPt: Point; VAR whichItem: INTEGER)`; three messages | I-362–364 | MN-28 (9/24/84) [BOTH] |
| D4 | Device drivers and desk accessories (`'DRVR'`) | Resource or RAM driver; header offsets to open, prime, control, status and close routines | C5/C2 | Entry: A0 = parameter block, A1 = device control entry. Open and close are synchronous and RTS; close returns D0. Prime, control and status return D0 and exit by RTS or JMP IODone. Asynchronous parts may change only A0–A3 and D0–D3. DA control messages arrive in csCode (64 accEvent onward) | II-187–195; I-444–447 | DV-25–26 (6/15/84): open and close return D0, with an unfinished note; DS-14–15 (8/22/84) [DIFF on open result] |
| D5 | Packages (`'PACK'`) | Resource N via `_PackN` | C5 | A routine-selector word on the stack identifies the routine. The floating-point packages work differently; their manual is not among our sources [OPEN] | I-483–484 | PK-4 (5/7/84) [BOTH] |
| D6 | Command-Shift-number routines (`'FKEY'`) | Resource ID = the digit; 1 and 2 cannot be changed | C1 | No parameters | I-258 | EM-22 (11/19/84) [BOTH] |
| D7 | `'INIT'`, `'PDEF'`, `'SERD'` | Resources listed as code (I-107–108) | ? | Calling conventions not in I–III [OPEN] | I-107–108 | RM-8 [BOTH, also unstated] |
| D8 | Trap patches | SetTrapAddress | Trap's own | The routine follows the trap's convention (G4); a saved original is called under the direct-call rules | I-97; II-383–384 | AL-18 [BOTH] |
| E1 | Level-1 and level-2 secondary interrupt handlers; external/status handlers | Vectors in Lvl1DT ($192), Lvl2DT ($1B2), ExtStsDT ($2BE) | C4 | Level-2 entry: D0 = SCC read-register-0 address (external/status only), D1 = changed bits, A0/A1 = channel control read/write addresses. The dispatchers preserve A0–A3 and D0–D3, so a handler saves anything else. It clears its interrupt source (except external/status) and exits by RTS, or JMP IODone when completing an asynchronous call | II-197–200; III-228–229 | DV-31–34 (6/15/84): JMP IODone "if the interrupt is handled immediately" [DIFF wording] |
| E2 | Driver support vectors | JFetch ($8F4), JStash ($8F8), JIODone ($8FC) | C2 | System routines that drivers jump to. Entry A1 = device control entry. Fetch returns D0; Stash takes D0; IODone takes the result in D0 | II-194–195; III-228 | DV-27–28 [BOTH] |
| E3 | AppleTalk protocol handlers, socket listeners, AppleTalk completion routines | Driver registration calls | C2/C4 | Assembly only, with parameters in registers | II-324–330 | AM chapter (1/31/85) [INF: a 1985 subsystem] |

## 7. Notes per group

**Dialog and Standard File hooks (A4–A7, C6).** The standard filter function
makes Return and Enter equal to item 1 (I-415). An application's filter that
wants the same behavior must do it itself (I-416, I-419). Standard File calls
ModalDialog with its own filter so it can see disk-inserted events (I-520). Its
dlgHook sees fake item numbers:
- 1985: 100 for a null event, including disk insertion; 1000 + character for a
  key-down event (I-522, I-526);
- 5/7/84: 100 for a disk-inserted event (PK-29, PK-33).

The two editions describe different events for the same number [DIFF].

**Grow zone function (A8).**
- It runs inside allocation, when compaction, growth and purging have failed
  (II-42). It may call memory routines such as EmptyHandle (II-43), so the
  call-into-guest service must allow a nested trap during an allocation.
- 10/9/84 lists the callers: NewHandle, NewPtr, SetHandleSize, SetPtrSize,
  ReallocHandle and ResrvMem (MM-45). It splits calls into critical and
  noncritical, adding GZCritical (MM-45–46). 1985 keeps only GZSaveHnd.
- The two editions also differ on what SetResPurge(TRUE) installs: a purge
  warning procedure (1985, II-23) or a grow zone function (10/9/84, MM-45).

**Resume procedure (A9).** Under the 1985 text the System Error Handler
restores A5, sets the stack pointer to `CurStackBase` and jumps to the procedure
(II-358). The Resume button is dimmed when there is none (II-359). With one
present, the handler uses the second button definition of a pair (II-361–363).
The 9/26/84 text says the stack pointer goes "at the bottom of the stack"
(EH-5).

**TextEdit (B7, B8, C1–C4).** The 1985 manual says the hooks pass parameters in
registers and "the application must save and restore the registers" (I-379).
Each hook's own list (I-379–380, I-391) is the contract for what may change.

**Drivers and desk accessories (D4).**
- Desk accessories need only open, close and control routines (I-445).
- SystemTask calls the control routine for periodic work when dNeedTime is set
  (I-444–445). That call is not at interrupt level (I-445).
- OpenDeskAcc reads the accessory into the application heap (I-440).

## 8. Edition differences, collected

| Topic | 1985 (SRC-0071) | Promotional Edition (SRC-0068) |
| --- | --- | --- |
| MBarHook | Exists (I-356; III-229) | Not found (Menu Manager 9/24/84) |
| DragHook callers | DragGrayRgn (after any actionProc), TrackGoAway, GrowWindow, TrackControl | DragWindow passes it as DragGrayRgn's actionProc (WM-29) |
| A5 for interrupt code | SetUpA5 / RestoreA5 (II-386) | Not found |
| CurrentA5 warning | I-95 | Not found; the global is listed (MM-59) |
| Completion-routine registers | A0, A1, D0–D2 may change (II-99, II-181, II-231) | Not stated (FL, DV); Sound Driver says interrupt level only (SN-13) |
| VBL restrictions | No Memory Manager calls; no unlocked handles (II-349) | "Memory neither allocated nor released" (VR-4) |
| Resume procedure | resumeProc; global ResumeProc (I-411) | restartProc, a "fail-safe procedure"; global RestProc (DL-18–19); resume procedure in EH-5 |
| Grow zone function | Returns LONGINT; GZSaveHnd only (II-43) | Returns Size; GZCritical and critical cases (MM-45–46) |
| SetResPurge(TRUE) | Installs a purge-warning procedure (II-23) | Installs a grow zone function (MM-45) |
| TextEdit Pascal hooks | SetWordBreak / SetClikLoop, Not in ROM (I-390) | Fixed names PasWordBreak / PasClikLoop with Asm glue (TE-13, TE-29) |
| Standard File fake item 100 | Null event, including disk insertion (I-522, I-526) | Disk-inserted event (PK-29, PK-33) |
| Driver open result | Device Manager sets D0 to 0; put the result in ioResult (II-193) | Put the result in D0, with an unfinished note that D0 is currently zeroed (DV-25) |

## 9. Implications for the call-into-guest service and typed dispatch [ENG]

1. **Describe a callback by its call site.** A signature record needs:
   - the class (C1–C6);
   - Pascal parameters and result, with G5 sizes;
   - entry registers and their meaning;
   - exit registers or condition codes;
   - the registers the callee may change;
   - the A5 policy: "application A5 guaranteed" for C1 calls made during a
     Toolbox call (G2), "not guaranteed" for C4;
   - whether it runs in interrupt context and whether it may move memory;
   - the return mechanism: RTS, RTS-or-IODone, or none.

   The registry's `code` parameters point to call-site signature IDs. A2/A3 and
   B1 need a selector rule (part code; D0 value) that picks among signatures.
2. **Built-in defaults need guest identities.** Defaults and vectors that
   applications can read, save and call need addresses of the same kind SPEC-0020
   gives trap routines: the standard filter function, sound procedure,
   word-break and click-loop routines, the standard WDEF, CDEF and MDEF,
   TEDoText, TERecal, JFetch, JStash, JIODone, and the interrupt dispatch
   entries. Examples: DABeeper (III-227); a definition-procedure handle stored
   in a window or control record (I-298, I-328).
3. **Nesting is normal.** Filter functions call GetNextEvent (I-416). Grow zone
   functions call EmptyHandle during an allocation (II-43). Definition
   procedures draw with QuickDraw. The service must allow traps inside
   callbacks, and callbacks inside those traps, within its bounded depth.
4. **Interrupt-class callbacks need an interrupt model first.** C9–C11, A11 and
   E1 should wait until ClasSICK defines where its emulated interrupt points are
   on each edition. In debug builds an Appendix B call from them can be
   stopped (III-211).
5. **Debug checks, not historical behavior.** A real Macintosh did not check
   callee-saved registers or stack balance after a callback. Optional debug
   checks of G4, and of class C2 "may change" sets, help find faults in
   original test programs. In the normal profile they should report, not alter,
   behavior. Lead decision K-3.
6. **Suggested first tranche** (independent of interrupts and resources):
   - A1, A2, B2, B3, D6: no parameters;
   - then A3, A4, A5, A6, A7, C6: Pascal shapes with results;
   - then C1–C4: register hooks;
   - then D1–D3: custom definition procedures from an application's own
     resources.

## 10. Decisions for the implementation lead

| ID | Decision | Recommendation |
| --- | --- | --- |
| K-1 | Signature granularity: per pointer type, or per call site with selector rules | Per call site |
| K-2 | Which built-in defaults and low-memory code vectors get guest identities first | DABeeper's default, the standard filter function, and the word-break and click-loop defaults first; drivers and interrupt vectors later |
| K-3 | Callee-saved register and stack-balance checks | Debug and test builds only; report, don't stop, in the normal profile |
| K-4 | Edition choice where the editions differ (section 8) | Record both; implement the 1985 reading only after January 1984 confirmation, or as an explicit profile choice |
| K-5 | MBar stack-parameter cleanup (B4) and highlight/caret-hook cleanup (C3/C4) | Leave unsupported until a source or observation settles it |
| K-6 | Interrupt-class callbacks | Defer until an interrupt contract exists |
| K-7 | Whether the catalog JSON feeds the registry directly | Use it as review input only; registry records stay lead-reviewed |

## 11. Open questions

| ID | Question |
| --- | --- |
| CQ-1 | Entry registers for VBL tasks and StartSound completion routines (not in I–III) |
| CQ-2 | Purge-warning procedure shape (II-23 gives none) |
| CQ-3 | Who removes MBarHook's stack parameter; the same for the highlight and caret hooks' rectangle |
| CQ-4 | Calling conventions of `'INIT'`, `'PDEF'` and `'SERD'` code, and of the floating-point packages |
| CQ-5 | Which hooks existed in January 1984. MBarHook and SetUpA5 are absent from the Promotional Edition chapters that would hold them (Menu Manager 9/24/84; Operating System Utilities 1/11/85) |
| CQ-6 | A Pascal completion routine's shape; only the register form is documented |
| CQ-7 | Whether the application's A5 is guaranteed when the system calls a definition procedure or a desk accessory routine outside a Toolbox call the application made |
| CQ-8 | Exact behavior when a filter function returns TRUE with an out-of-range itemHit |

## 12. Citation verification

Each printed page below was read from the verified PDF, and its footer (SRC-0071)
or header (SRC-0068) matched the stated number.

**SRC-0071** (PDF page in parentheses):

- I-91 (101), I-92 (102), I-93 (103), I-95 (105), I-97 (107)
- I-107–108 (117–118), I-116 (126)
- I-197–200 (207–210), I-258 (268)
- I-282 (292), I-288–290 (298–300), I-294–295 (304–305), I-298–302 (308–312)
- I-323–324 (333–334), I-328–332 (338–342)
- I-356 (366), I-362–364 (372–374)
- I-379–380 (389–390), I-390–391 (400–401)
- I-405 (415), I-409 (419), I-411 (421), I-415–416 (425–426), I-418–419
  (428–429), I-421–422 (431–432)
- I-440 (450), I-444–447 (454–457), I-483–484 (493–494)
- I-519–526 (529–536)
- II-23 (591), II-42–43 (610–611), II-99 (667)
- II-151–154 (719–722), II-181–182 (749–750), II-187–195 (755–763),
  II-197–200 (765–768)
- II-231 (799), II-324–330 (892–898), II-349–351 (917–919)
- II-358–363 (926–931), II-383–384 (951–952), II-386 (954)
- III-211 (1214), III-227–231 (1230–1234)

**SRC-0068** (PDF page in parentheses):

- AL-10 (108), AL-12 (110), AL-14 (112), AL-18 (116, by image)
- QD-70–71 (324–325), QD-86 (340)
- RM-8 (126), RM-19 (137), EM-22 (397)
- WM-20 (428), WM-27 (435), WM-29 (437), WM-35 (443), WM-38 (446, by
  sequence)
- CM-20 (479), CM-26 (485), MN-22 (518), MN-28 (524)
- TE-11–13 (543–545), TE-25–26 (557–558), TE-29–31 (561–563)
- DL-11 (575), DL-16 (580), DL-18–19 (582–583), DL-24 (588), DL-28 (592),
  DL-40–42 (604–606)
- DS-14–15 (622–623)
- PK-4 (666), PK-29 (691), PK-31 (693), PK-33 (695)
- MM-20 (734), MM-45–46 (759–760), MM-59 (773)
- FL-24 (830)
- PR-16–18 (903–905)
- DV-9 (939), DV-18 (948), DV-25–28 (955–958), DV-31–34 (961–964)
- SN-13 (999), VR-4–5 (1136–1137), EH-5 (1147)

Claude (Anthropic; session configured as `claude-opus-5-5`) prepared this draft;
human provenance review pending.
