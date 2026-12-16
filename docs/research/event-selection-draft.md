# Event selection for GetNextEvent and EventAvail — research note, 2026-10-13

This is an untracked research note for lead review. It is research input for
two items in `application-reentry-audit-draft.md`:

- **RA-Q3**: GetNextEvent's internal order, and whether a read-only peek can
  predict its outcome.
- **RA-E4**: "define a read-only next-event evaluation identical to the dequeue
  path, and refuse before dequeuing."

It also bears on the Event Manager row of `docs/architecture/system1.md`
("Event queue, masks, tick/modifier translation, cooperative application
service"). Nothing here was implemented or executed. The labels (ES-…) are
local; this note assigns no stable IDs.

Checkout: HEAD `e6248a5f277f4acb914d23b9ae97827825bee774`. Sources are the copies
verified earlier:

- SRC-0071, 1985 edition, SHA-256 `b65fe8ef…1d97`. Page mapping: I-n = PDF n + 10;
  II-n = PDF n + 568; III-n = PDF n + 1003.
- SRC-0068, Promotional Edition, SHA-256 `92490207…b237`. Page mapping (PDF =
  page + offset), with each chapter's footer date:

  | Chapter | Offset | Date |
  | --- | ---: | --- |
  | Toolbox Event Manager (EM) | 375 | 11/19/84 |
  | Window Manager (WM) | 408 | 5/30/84 |
  | Menu Manager (MN) | 496 | 9/24/84 |
  | Dialog Manager (DL) | 564 | 7/6/84 |
  | Desk Manager (DS) | 608 | 8/22/84 |
  | Operating System Event Manager (OSEM) | 792 | 11/19/84 |

◉ marks a page whose image I inspected. Other citations come from text
extraction, with the printed page headers and footers checked. Nothing here
describes January 1984 behavior.

## 1. Results in short

1. **The selection rule is documented, and it is the same in both editions.**
   There are five tiers: activate, then queued events in FIFO order, then
   auto-key, then update (windows front to back), then null. Each call considers
   only the types in its mask. I-245 ◉; EM-6/7. [BOTH]
2. **No documented routine peeks at the full Toolbox event stream without side
   effects.**
   - EventAvail "works exactly the same as GetNextEvent except that if the event
     is in the event queue, it's left there" (I-259 ◉; EM-22). Both editions
     list EventAvail as making the journaling Control call (I-262; EM-27).
   - Read literally, that sentence also gives EventAvail GetNextEvent's
     SystemEvent call, alarm, Command-Shift-number processing and volume
     mounting.
   - It also leaves undefined what happens to a pending activate event, which
     is never "in the event queue".
   - Against the literal reading, I-442 ◉ and DS-10 ◉ say SystemEvent "is
     called only by the Toolbox Event Manager function GetNextEvent".
   - [OPEN] The editions do not reconcile these statements.
3. **OSEventAvail (A030) is the documented peek that removes nothing, and it
   covers the queue only.**
   - It "works exactly the same as GetOSEvent … except that it doesn't remove
     the event" (II-70; OSEM-7).
   - The 1985 book says GetOSEvent does not call the Desk Manager and does not
     process the alarm or Command-Shift-number combinations (II-69 ◉). The
     Promotional Edition has no such note. [1985 only]
   - Neither routine is in the journaling list.
   - Neither reports activate or update events. These are "Toolbox only" in both
     summaries (II-72; OSEM-9).
   - [OPEN] Whether either routine reports auto-key events.
4. **The update check is not read-only.**
   - CheckUpdate is "called by the Toolbox Event Manager". It scans visible
     windows from front to back. When a window that needs updating has a
     picture handle, it draws the picture and moves on (I-296 ◉; WM-35).
     [BOTH]
   - So selecting an update event can draw. That reaches RA-P20, the QuickDraw
     bottleneck routines through windowPic drawing, from GetNextEvent, and from
     EventAvail under the literal reading.
   - This is the documented caller that RA-P20's "caller missing" note lacked.
     The audit's GetNextEvent row does not list RA-P20.
5. **Auto-key and the alarm depend on time.**
   - An auto-key event needs a held character key and an elapsed interval:
     KeyThresh (default 16 ticks) since the key was pressed, then KeyRepThresh
     (default 4 ticks) "since the last such event" (I-246; EM-7/8).
   - [OPEN] Whether an auto-key returned by EventAvail counts as "the last such
     event". So peek-then-remove identity for auto-key is not documented.
6. **Command-Shift-number events.**
   - The Menu Manager says these combinations are "detected and handled by …
     GetNextEvent, and are never returned to your program" (I-343 ◉; MN-6).
   - The Event Manager limits the special handling to "a numeric key that has a
     special effect" (I-258; EM-22).
   - [OPEN] Whether a digit with no FKEY resource is returned.
7. **The ClasSICK input and clock specifications do not provide historical
   queue semantics.** This is a design consequence [INF], not a defect.
   - The historical queue discards its oldest event when full (I-245/246). It
     timestamps events in ticks and records the mouse location and modifier
     state at posting time (I-249; II-68).
   - SPEC-0004's queue instead rejects with FULL ("No … overwrite, silent drop").
     It has "no timestamps in v1", and it carries host repeat rather than
     synthesizing auto-key.
   - SPEC-0005 states "No historical TickCount".
   - So the guest-visible event queue needs its own contract layered over
     those specifications.

## 2. The documented selection rule

"The Event Manager always returns the highest-priority event available of the
requested types" (I-245 ◉; EM-6). "The following discussion is limited to the
event types you've specifically requested in your Event Manager call." [BOTH]

| Tier | Events | Where they come from | Order within the tier | Source |
| --- | --- | --- | --- | --- |
| 1 | Activate | Not queued. They are "detected in a special way", and the Event Manager "checks for pending activate events before looking in the event queue". At most two are pending: a deactivate, then an activate | Deactivate before activate | I-245 ◉, I-279/280; EM-6, WM-18 [BOTH] |
| 2 | Mouse-down, mouse-up, key-down, key-up, disk-inserted, network, device driver, application-defined | The event queue | FIFO, by posting order; a mask can pass over earlier events of other types | I-245 ◉; EM-6 [BOTH] |
| 3 | Auto-key | Reported "if the appropriate conditions hold" when tiers 1 and 2 have nothing | — | I-245/246; EM-6/7 [BOTH] |
| 4 | Update | Not queued. The Event Manager "checks for windows whose contents need to be drawn" through CheckUpdate | Front to back; only visible windows; windows with a picture are drawn and skipped | I-245, I-278, I-296 ◉; EM-6, WM-35 [BOTH] |
| 5 | Null | Always available; it cannot be masked out | — | I-245, I-254; EM-7, EM-16 [BOTH] |

Supporting rules:

- **Mask bits match event codes.** Codes run 0–8 and 10–15; code 9 and mask
  bit 9 are unassigned ("reserved" in Figure 5), and bit 0 is "not used".
  everyEvent = −1. (I-249 ◉, I-253/254; EM-12, EM-15/16.)
- **Events outside the mask stay in the queue** (I-258; EM-21).
- **The system event mask (SysEvtMask, a word) filters posting, not
  retrieval.**
  - Only event types whose bits are set are posted. At startup it is
    everyEvent − keyUpMask (I-254; EM-17; II-70; OSEM-7).
  - PostEvent returns evtNotEnb = 1 for a type that isn't enabled (II-68).
  - The Window Manager's activate and update events are never posted (II-70).
- **Queue capacity.**
  - The queue "normally has a capacity of 20 events", set by the system startup
    information on a volume (I-245/246; II-120).
  - When the queue is full, "the Operating System Event Manager will begin
    discarding old events to make room for new ones as they're posted. The
    events discarded are always the oldest ones."
  - The Promotional Edition's wording differs; see section 6.
- **Event record contents.**
  - The `when` (ticks), `where` (global coordinates) and `modifiers` fields are
    recorded "at the time the event was posted" (I-249/252; EM-11/14).
  - PostEvent takes the current time, mouse location and modifier state
    (II-68; OSEM-4/5).
  - "Every event has an event record containing this information — even null
    events" (I-249).

## 3. How each event class arises

| Class | Producer | Timing and conditions | Source |
| --- | --- | --- | --- |
| Mouse-down, mouse-up | Vertical retrace task | Posted "if the state of the mouse button changed … and then remained unchanged for four interrupts (every other interrupt)" | II-349 |
| Key-down, key-up | Keyboard, through the OS Event Manager | Key-up is not posted under the default system event mask. At most two character keys plus modifiers can be down at once | I-246, I-254, I-260; II-67 |
| Auto-key | Reported by the Event Manager | All four conditions on I-246: not disabled; no higher-priority event; a character key held down; the interval elapsed since "the last key-down or auto-key event". The interval is KeyThresh for the first repeat and KeyRepThresh after that | I-246; EM-7/8 [BOTH] |
| Disk-inserted | Vertical retrace task | Checked every 30 interrupts. MountVol runs through SystemEvent before the application sees the event; the result code is in the message's high-order word | II-349, II-86; I-252, I-443 |
| Network, device driver | AppleTalk Manager / drivers; serial drivers on request | Per driver | I-244; II-247 (serial driver events) |
| Application-defined | PostEvent | Codes 12–15 | II-68; OSEM-4 |
| Activate | Window Manager | Generated by NewWindow (behind = −1), CloseWindow/DisposeWindow (frontmost closed), SelectWindow, HideWindow (frontmost hidden), ShowWindow (an invisible frontmost window) and SendBehind (active window moved). ShowHide never generates them. CurActivate/CurDeactive hold the pending pair, and clearing either "may" suppress that event | I-279/280, I-283–286; WM-18 [BOTH] |
| Update | Window Manager state | A visible window with a non-empty update region and no picture. BeginUpdate empties the region, which "clears" the event. CloseWindow discards the window's updates | I-278, I-284, I-296 ◉ |
| Null | Event Manager | Whenever no enabled event exists. The message is "undefined" (1985) or "meaningless" (PE) | I-245, I-252; EM-14 |

GhostWindow names a window that is "not to be considered frontmost even if it
is"; FrontWindow then returns the next visible window (I-287; WM-26). [INF] The documents do not say whether this
affects activate generation.

## 4. What GetNextEvent does besides selecting

Documented in both editions (I-258; EM-21/22) unless marked otherwise. **No
order among these steps is documented.**

| Step | Documented behavior | Guest code it can reach |
| --- | --- | --- |
| SystemEvent | Called "before reporting an event". The Desk Manager takes activate and update events for accessory windows, and keyboard events when the active window belongs to an accessory, if that accessory's drvrEMask handles the type. The 1985 text adds mouse-up events (I-258, I-443); see section 6 for the PE. SystemEvent returns TRUE for intercepted events, and GetNextEvent then returns FALSE. Null and mouse-down events always pass through (I-442 ◉) | RA-P12 accEvent |
| Disk-inserted | SystemEvent calls MountVol, but GetNextEvent still returns TRUE (I-258, I-443; II-86) | None documented |
| Alarm | "If the 'alarm' is set and the current time is the alarm time, the alarm goes off" | None documented |
| Command-Shift-number | The effect occurs; 1 and 2 eject disks; others run the FKEY resource with that ID; ScrDmpEnb = 0 disables it. The event is "never returned" (I-343 ◉; MN-6) | RA-P16 FKEY |
| Journaling | When JournalFlag ≠ 0, a Control call to JournalRef with csCode 16 (play) or 17 (record), csParam pointing to the event record and csParam+4 = jcEvent (4). This applies to EventAvail too (I-261/262; EM-25–27) | RA-P15 |
| Update selection | CheckUpdate draws pictures of windows that need updating (I-296 ◉; WM-35) | RA-P20 |

Other documented callers of GetNextEvent:

- **ModalDialog and Alert** call GetNextEvent to get each event (I-415, I-419;
  DL-23, DL-27). ModalDialog's mask excludes
  disk-inserted events (I-416; DL-24). So every effect in the table above can
  also happen inside a modal dialog.
- **IsDialogEvent's warning** says a modeless dialog with editText items must
  see null events for its caret to blink (I-416).

**GetNextEvent's result is not "an event exists".** It returns FALSE for null
events and for events the system intercepted. TRUE "means that your application
should handle the event itself" (I-255, I-258). The documents do not say what
the event record holds after an interception.

## 5. Routines that look at pending events

| Routine (trap) | Removes the event | Activate / update | Auto-key | Desk Manager, alarm, Command-Shift | Journaled | Can draw | Source |
| --- | --- | --- | --- | --- | --- | --- | --- |
| GetNextEvent (A970) | Yes, if queued | Yes | Yes | Yes | Yes (jcEvent) | Yes (CheckUpdate) | I-257/258; EM-21/22 |
| EventAvail (A971) | No, if queued; not stated for activate | Yes | Yes | [OPEN]: literal reading yes, I-442 says SystemEvent no | Yes (jcEvent) | [INF] Yes, by the literal reading | I-259 ◉; EM-22 |
| GetOSEvent (A031), register-based | Yes | No | [OPEN] | No (1985 note only) | Not listed | No | II-69 ◉; OSEM-6 |
| OSEventAvail (A030), register-based | No | No | [OPEN] | No, by reference to GetOSEvent (1985) | Not listed | No | II-70; OSEM-6/7 |
| StillDown (A973) | No | — | — | — | Not listed | No | "TRUE if the button is currently down and there are no more mouse events pending in the event queue" (I-259 ◉; EM-23) |
| WaitMouseUp (A977) | Removes "the preceding mouse-up event" before returning FALSE | — | — | — | Not listed | No | I-259 ◉; EM-23 |
| CheckUpdate (A911) | — | Update only | — | — | — | Yes | I-296 ◉; WM-35 |

Notes on the table:

- **Register-based trap results.** GetOSEvent and OSEventAvail return D0 = 0
  for a non-null event and −1 for a null event, as a byte (II-69/70, II-75;
  OSEM-6/12). The Pascal result is TRUE for a non-null event. So register glue
  must invert the sense.
- **Trap words** come from Appendix C (III-215–221, PDF 1218–1224).
- **Not in ROM.** SetEventMask and GetEvQHdr are marked [Not in ROM] in 1985
  and [No trap macro] in the PE. GetEvQHdr points at the EventQueue header, a
  10-byte global (II-71, II-75).
- **Queue entries.** "Begin with four bytes of flags followed by a pointer to
  the next queue entry" (II-373). The Pascal EvQEl starts at the link (II-71).

## 6. Edition differences relevant to selection

| Topic | SRC-0071 (1985) | SRC-0068 (PE) | Image |
| --- | --- | --- | --- |
| What GetNextEvent's Desk Manager interception covers | Activate/update for accessories; "mouse-up and keyboard events, if the currently active window belongs to a desk accessory" (I-258) | Activate/update; "keyboard events if the currently active window belongs to a desk accessory" — no mouse-up (EM-21). The PE Desk Manager chapter does include mouse-up (DS-10/11) | EM-21 ◉, DS-10 ◉ |
| Events SystemEvent always passes through | "a null or mouse-down event" (I-442) | "a null, abort, or mouse-down event" (DS-10). No abort event code is defined in either edition's event chapters | I-442 ◉, DS-10 ◉ |
| SEvtEnb = 0 | SystemEvent always returns FALSE (I-443) | GetNextEvent does not call SystemEvent (EM-22) | Already recorded in the audit |
| GetOSEvent skips Desk Manager, alarm and Command-Shift-number | Stated (II-69) | Not stated (OSEM-6) | II-69 ◉ |
| Queue capacity | "normally has a capacity of 20 events"; set by the startup information (I-245/246) | "has a capacity of 20 events. Advanced programmers can configure the capacity …" (EM-7) | I-245 ◉ |
| Update wording | "it returns an update event" | "it generates and returns an update event" (EM-6) | — |
| Alarm | "blinking the apple symbol in the menu bar" | "blinking the title of the Apple menu" (EM-22) | — |
| Message for mouse and null events | "Undefined" | "Meaningless" | — |
| EvQEl Pascal field names | evtQWhat … evtQModifiers (II-71) | evQWhat … evQModifiers (OSEM-8); the assembly names stay evtQ… | OSEM-8 ◉ |
| SetEventMask, GetEvQHdr | [Not in ROM] | [No trap macro] | — |
| Journaling driver reference number | Not given | Standard driver jRefNum = −2 (EM-27) | Recorded in the audit |

The rest of the selection rule is unchanged between editions:

- priority tiers and the auto-key conditions and defaults;
- masks and the system event mask default;
- EventAvail's definition and StillDown/WaitMouseUp;
- CheckUpdate;
- ModalDialog's mask;
- the never-returned Command-Shift-number rule.

## 7. Undocumented or conflicting points

| Label | Gap | Why it matters for RA-E4 |
| --- | --- | --- |
| ES-G1 | The order of dequeue, SystemEvent, alarm, Command-Shift-number processing and the journaling Control call inside GetNextEvent (RA-Q3) | Decides whether a refusal can come before every effect, or only before some |
| ES-G2 | Whether EventAvail calls SystemEvent, runs the alarm or FKEY, or mounts a volume. I-259's literal reading and I-442 disagree | A peek that runs accessory or FKEY code is not a peek. If it does, a later GetNextEvent would repeat the effect for a queued event |
| ES-G3 | Whether EventAvail consumes a pending activate. Activate events are not "in the event queue", so "it's left there" does not literally cover them | An evaluator must choose either "left pending" or "consumed" |
| ES-G4 | Auto-key bookkeeping: whether a peeked auto-key resets the repeat interval; whether a masked-out auto-key advances it; which layer synthesizes it; which key repeats when two character keys are down. I-246 says an auto-key event "is posted", while I-245 says the Event Manager "reports" one | The core obstacle to "identical to the dequeue path" for auto-key |
| ES-G5 | What happens to CurActivate/CurDeactive when a second window change happens before the first pair is reported (for example SelectWindow A, then B). Whether BringToFront generates activate events (I-286 says only that HiliteWindow must be called) | Defines what the activate tier holds |
| ES-G6 | Whether CheckUpdate runs (and draws pictures) when updateMask is clear, or when a higher tier returns an event | Whether picture drawing happens on calls that do not select an update |
| ES-G7 | The `when`, `where` and `modifiers` of events that are never posted (activate, update, auto-key, null) | Needed for a deterministic event record |
| ES-G8 | Whether Command-Shift-digit without an FKEY resource is returned to the program (I-343 versus I-258) | Decides whether the event is consumed |
| ES-G9 | In journal playback mode, whether GetNextEvent still reads or removes queue entries, and whether SystemEvent sees played-back events. StillDown and WaitMouseUp are not journaled but depend on the button and the queue | Determinism of playback |
| ES-G10 | The assembly equates for modifier flags are activeFlag 0, btnState 2, cmdKey 3, shiftKey 4, alphaLock 5, optionKey 6. They are the same in both editions (I-265 ◉; OSEM-11 ◉), but the Pascal masks and Figure 4 put those flags at bits 0, 7, 8, 9, 10 and 11 (I-252/253). No unit for the assembly numbers is given. evtMeta and evtMBut are bytes, but no offsets are given | A modifiers encoding must follow the Pascal masks and Figure 4 until this is explained |
| ES-G11 | The record GetNextEvent fills in when SystemEvent intercepts an event | Determines the output contract when GetNextEvent returns FALSE |

## 8. What a read-only next-event evaluation needs [INF]

This applies RA-E4 to the rules above. It describes what an internal ClasSICK
function would need. It is not a guest-visible trap, and not historical
behavior.

**Inputs**, as one snapshot:

- the call mask;
- the pending deactivate/activate pair;
- the queue entries in order, with code, message, when, where and modifiers;
- SysEvtMask;
- keyboard state;
- the key-down/auto-key timing state, KeyThresh and KeyRepThresh;
- Ticks;
- the visible windows, front to back, each with its update-region emptiness and
  picture handle;
- the front window's owner, and the open accessories' drvrEMask values;
- SEvtEnb, JournalFlag and JournalRef;
- ScrDmpEnb and the FKEY resources reachable through the resource chain;
- the alarm setting.

**Outputs:**

- the selected tier and event;
- the boolean result GetNextEvent would return;
- the classes of effect that would occur:
  - accessory code (RA-P12);
  - journaling (RA-P15);
  - FKEY (RA-P16);
  - alarm;
  - volume mount;
  - picture drawing (RA-P20);
  - removal from the queue;
  - clearing a pending activate.

**Conditions for the evaluation to equal the dequeue path:**

1. Ticks is held constant from evaluation to commit, because the auto-key and
   alarm results depend on it.
2. Nothing is posted between evaluation and commit. That covers ClasSICK's own
   input adapter as well as guest interrupt code (RA-E3).
3. Evaluation and commit form one step, so no guest code runs between them.
4. Every [OPEN] point in section 7 that the selected event touches is either
   refused or resolved by a stated ClasSICK choice.

## 9. Engineering options (ClasSICK choices, not history)

- **ES-O1. Closed-world refusal (the smallest profile).** Refuse GetNextEvent
  and EventAvail before any effect when any of these holds:
  - JournalFlag ≠ 0;
  - any accessory is open and SEvtEnb ≠ 0;
  - ScrDmpEnb ≠ 0 and the next event would be Command-Shift-digit with a guest
    FKEY reachable;
  - the update scan would draw a picture through a port with grafProcs ≠ NIL;
  - an alarm is set.

  Otherwise selection touches only ClasSICK-owned state. The remaining effects
  are the dequeue, clearing the activate pair, and volume mounting (an internal
  File Manager call).
- **ES-O2. Evaluate and commit together.** Run the section 8 evaluation and the
  commit as one indivisible operation. Do not claim pre-effect refusal after a
  dequeue (RA-E4).
- **ES-O3. EventAvail profile.** Pick one and record it as a choice:
  - (a) EventAvail runs no SystemEvent, alarm, FKEY or mount, and leaves
    activate events pending; or
  - (b) EventAvail is refused under the same conditions as GetNextEvent.

  Either resolves ES-G2 and ES-G3 for ClasSICK only. Journaling stays
  documented for EventAvail.
- **ES-O4. Auto-key.** Either:
  - synthesize auto-key from KeyThresh and KeyRepThresh, with the repeat time
    advanced only when GetNextEvent removes the event, so that a peek is stable
    (resolves ES-G4 for ClasSICK); or
  - map host repeat (SPEC-0004 `repeat` = 1).

  Host repeat follows the host's own repeat timing, not KeyThresh and
  KeyRepThresh.
- **ES-O5. A guest event-queue contract over SPEC-0004.** It should specify:
  - capacity (default 20) and discard-oldest when full;
  - Ticks, global mouse location and modifiers captured at posting;
  - SysEvtMask filtering with evtNotEnb;
  - FlushEvents' stop-mask result in D0.

  If EventQueue (II-75) is exposed in the low-memory view, entries need the
  four flag bytes and the EvQEl layout (II-71, II-373). Otherwise, state that
  direct queue walks are unsupported.
- **ES-O6. Modifiers.** Encode the modifiers field from the Pascal masks and
  Figure 4 (bits 0, 7, 8, 9, 10, 11). Treat the assembly equates as unresolved
  (ES-G10).

## 10. Suggested follow-ups to existing drafts

These are suggestions for the lead; none of them was applied.

- **application-reentry-audit-draft:**
  - add RA-P20 to the GetNextEvent row through CheckUpdate (I-296);
  - add EventAvail and ModalDialog/Alert rows (RA-P12, RA-P15, RA-P16, RA-P20
    under the literal I-259 reading);
  - update RA-P20's "caller missing" note;
  - split RA-Q3 into the documented part (section 2) and ES-G1.
- **first-application-dispatch-profiles section 4:** note that GetNextEvent's
  update tier can draw window pictures. Also note that its FALSE result covers
  both null and intercepted events.

## 11. Exposure

I read Event Manager, Window Manager, Desk Manager, Menu Manager, Dialog
Manager, Vertical Retrace Manager, Operating System Utilities and Appendix C
prose, routine headings, summaries and listings in SRC-0071 and SRC-0068. I
read SPEC-0004, SPEC-0005 and `docs/architecture/system1.md` in the checkout,
read-only. I used no sample code, Apple implementation, ROM, binary, disassembly
or SRC-0070 material, and made no emulator or reference run.
