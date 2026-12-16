# Application heap reset and memory lifetime across launch and exit — research draft, 2026-10-13

Untracked research draft for lead review. Research only: this file is not a
specification, an implementation plan, a fixture or a test record. The labels
used here (HL-I, HL-D, HL-Q, HL-E) are local to this draft, like the LK/LQ labels
of earlier drafts. They are not stable source, specification, test or
implementation IDs. The companion case list is
[heap-lifecycle-test-plan.md](heap-lifecycle-test-plan.md).

Checkout: HEAD `bf978462a2baf1919adee0e45b393f4eda83b114` ("Review application
startup and segment research separately [skip ci]"). The working tree also
contained the lead's concurrent uncommitted work: the bounded-session files around
SPEC-0028, a modified `CMakeLists.txt`, workflow and catalog edits, and the eight
earlier untracked research drafts. This draft neither edits nor duplicates that
work. Section 8 records where heap lifecycle depends on it.

## Contents

1. Findings in short
2. Sources, identity, exposure and labels
3. Verified facts (SRC-0071)
4. Internal inconsistencies and edition disagreements
5. Where documentation stops: open questions
6. Proposed engineering decisions
7. Launch-space constraints and the inputs needed for BufPtr and a minimum zone
8. Dependencies on current contracts
9. Citation register

## 1. Findings in short

1. **InitApplZone is the documented reset primitive.** It initializes the
   application zone and makes it current. All blocks that existed in that zone
   are discarded, and its grow-zone function is set to NIL. Its only listed
   result is noErr. The Segment Loader calls it when starting an application, and
   the calling code must not be in the application zone. It is in the list of
   routines that may move memory, so it can't be called at interrupt time
   (II-28, III-212). The manual does not say which low-memory globals it writes
   beyond making the zone current. [OPEN HL-Q1]
2. **SetApplBase moves the zone start and then resets the zone; SetApplLimit
   only bounds growth.** SetApplBase can enlarge the system zone but never shrink
   it: a start below the current end of the system zone is ignored (II-28).
   SetApplLimit never cuts the zone back. It may return memFullErr, but the
   condition is not stated, and it is absent from Appendix B (II-30, III-211–213).
   **InitZone is a different service:** it builds a caller-described zone from a
   parameter block and is not needed for the application-zone lifecycle (II-29).
3. **Launch discards the application heap but keeps the desk scrap.** Chain
   leaves the heap alone. ExitToShell releases the whole application heap and
   starts the application named in FinderName (II-57, II-59, II-60; I-454).
   System-heap blocks survive application changes (II-10). The scrap's survival
   is documented in two partial descriptions. Neither says whether the scrap's
   handle value survives. [HL-I2, HL-Q3]
4. **References from the system into the application heap are documented only
   in a few places.**
   - Resource-map entries for system resources loaded into the application heap
     are set to NIL (I-114).
   - RAM drivers in the application heap are lost, with an optional good-bye
     call first (II-188/189).
   - A driver's dCtlStorage handle into the application heap is set to NIL
     (II-190).
   - Desk accessories go away (I-440).
   - AppleTalk code loaded into a 128K application heap is lost (II-289, II-322).

   Nothing documents what an old handle into a discarded zone refers to
   afterward. [HL-Q6, HL-Q14]
5. **Segment flags.**
   - A loaded segment is locked. UnloadSeg makes it movable and purgeable but
     leaves it in memory until the space is needed (II-55, II-57, II-59).
   - Purging empties a handle and keeps its master pointer (II-14, II-40).
     Disposal is a separate operation.
   - Discarding a zone removes its blocks. Master-pointer blocks also live in a
     zone (II-31). [INF]
   - II-55's "neither relocatable nor purgeable" conflicts with II-10's statement
     that relocatability is a permanent property. [HL-I1]
6. **Failure behavior is largely undocumented.**
   - The reset routines list only noErr.
   - Launch, Chain and ExitToShell list no result codes.
   - System errors 15, 25, 26, 28 and 41 name failures but not recovery
     (II-364/365).
   - No rollback is described anywhere. [HL-Q8]

   HL-E1 to HL-E5 propose a lifecycle of preflight, staging, commit and
   population. Refusals before commit have no effect, a failure after commit
   leaves retained fault state, and successful teardown is a separate operation.
7. **Launch space.**
   - The heap limit is initialized at each application start to allow 8K for the
     stack. DefltStack and MinStack hold the default and minimum allotments
     (II-17, II-51).
   - The heap is kept at least 1K from the current end of the stack (II-18).
   - The initial application zone is 6K (II-10).
   - Figure 9 and the hardware chapter fix the top-of-RAM areas (II-19; III-19,
     III-21).

   Section 7 lists the inputs needed to select BufPtr and a minimum
   application-zone size. It selects no values and makes no 128K feasibility
   claim.

## 2. Sources, identity, exposure and labels

### 2.1 SRC-0071, verified in this session

- **Copy.** The owner supplied this copy in this conversation as one combined
  PDF.
- **Identity.**
  - 19,245,372 bytes; 1,284 pages.
  - SHA-256 `b65fe8efe782799a333a0b59b225e2bbaf9e2e150dc949dd555571971b331d97`.
  - PDF producer ABBYY FineReader 9.0; creator Adobe Acrobat 8.1 Combine Files;
    created 2008-11-18.

  Size, hash, page count and the ABBYY/2008-11-18 metadata match the SRC-0071
  entry in `provenance/sources.md`.
- **Extraction.** Text was extracted with poppler `pdftotext -layout`. The
  whole-file extract's SHA-256,
  `381d4d79034f00c04e88d1b92155153543b1895605c21946d643a9d965bb10d9`, is identical
  to the extraction hash in the catalog entry. The PDF, its text and the page
  renders are kept in a session scratch area outside Git. Nothing was committed,
  uploaded or republished.
- **Page mapping.** Each cited page was checked against its printed running
  footer:
  - Volume I page n = PDF n + 10
  - Volume II page n = PDF n + 568
  - Volume III page n = PDF n + 1003
- **Dates and applicability.**
  - Copyright 1985 (PDF 2). The running footers carry chapter and section
    names, not chapter dates, so this book has no per-chapter dates to cite.
  - The catalog records the printing lines of Volumes II and III: ninth printing,
    December 1988, and twelfth printing, November 1990. Later printings may
    carry corrections.
  - I-4 (PDF 14) says the book describes ROM version 105 in the Macintosh 128K
    and 512K. The catalog also records the System file of May 2, 1984.
  - Nothing in SRC-0071 establishes January 1984 behavior.
- **Page images.** These pages were rendered and inspected because their facts
  come from figures, tables or entry/exit blocks:
  - I-454 (PDF 464, Figure 1)
  - II-19 (587, Figure 9)
  - II-28 (596)
  - II-30 (598)
  - II-42 (610)
  - II-59 (627)
  - II-60 (628)
  - III-217 (1220)
  - III-219 (1222)
  - III-227–229 (1230–1232)

  These are marked ◉ in section 9. Every other citation comes from text
  extraction with the printed footer checked.

### 2.2 SRC-0068, not available in this session

Only SRC-0071 was supplied for this assignment, so no Promotional Edition page
was read and no Promotional Edition fact is asserted on my own authority.

The catalog and the tracked lead review record the published copy:

- 53,888,388 bytes; 1,326 pages.
- SHA-256 `924902074a9798457949c46f83ac016c98b10f50258ef36c277dcd0f8278b237`.
- Memory Manager pages MM-n = PDF n + 714, in the chapter dated 10/9/84.
- Segment Loader pages SL-n = PDF n + 776, in the chapter dated 8/24/84.

Section 4.2 labels Promotional Edition statements [PE-attr] and attributes each
one to an existing repository document. Each must be rechecked against SRC-0068
before a contract relies on it. An earlier chapter date is not evidence of
January 1984 behavior.

### 2.3 Not used

- No SRC-0070 material was opened or used.
- No web source was used.
- No Apple or Microsoft code, ROM, binary, extracted resource, disk image,
  disassembly or emulator source was used.
- No emulator, VM or reference-system run was made.
- The native-application gate is untouched.

### 2.4 Exposure statement

While locating the relevant prose I read or saw the following. None of it was
adopted.

- The allocation-order narrative on II-12–14 (PDF 580–582). Only the
  purge-effect and dangling-copy sentences on II-14 are cited.
- A text-search hit on II-23 and the heading of Figure 11 on II-21. These belong
  to the internal heap data-structure section. II-21–24 were not otherwise read.
- InitZone's stated private zone-overhead sizes and its available-space formula
  on II-29.
- Sample code on II-14, II-16 and II-30, seen while reading the surrounding prose.

No private heap structure, overhead constant, allocation or purging algorithm, or
sample code is recorded here, transcribed or used for the proposals below.

### 2.5 Labels used in this draft

| Label | Meaning |
| --- | --- |
| [DOC85] | Stated in SRC-0071 on the cited page and checked in this session |
| [PE-attr] | Promotional Edition statement attributed to an existing repository document; not rechecked here |
| [INT] | SRC-0071 statements that conflict or leave a gap between them (HL-I) |
| [INF] | My inference from documented facts; not itself documented |
| [OPEN] | Documentation stops here (HL-Q) |
| [ENG] | Proposed ClasSICK engineering choice; not historical behavior (HL-E) |

Citations read: printed page (PDF page).

## 3. Verified facts (SRC-0071) [DOC85]

### 3.1 Calling conventions shared by these routines

- **Register preservation.** All Toolbox and Operating System routines preserve
  every register except A0, A1, D0–D2 and A7 (I-94, PDF 104).
  - For register-based routines, the dispatcher also saves A1, D1 and D2 and
    restores them before returning.
  - D0 and A7 are never restored.
- **A0.** The dispatcher saves and restores A0 when bit 8 of the trap word is 0.
  When bit 8 is 1, the routine's A0 is passed back (I-95, PDF 105).
- **Stack-based traps** preserve only A2–A6 and D3–D7 (I-95).
- **Results and condition codes.** A Memory Manager routine that returns a
  result code leaves it as a word in the low word of D0. Just before returning,
  the dispatcher tests that word with TST.W, so the condition codes reflect the
  result. Some routines leave something else in D0 (II-27, PDF 595).
- **Trap flags.** Bit 10 selects the system zone (SYS) and bit 9 requests
  clearing (CLEAR) (II-27).
- **A5.** At application startup, A5 is set to the boundary between the
  application globals and the application parameters, and CurrentA5 always holds
  the correct value. Code called as a result of a Toolbox or OS call should rely
  on no register except A5 (I-95).
- [INF] **Visible register effects.** InitApplZone, SetApplBase, SetApplLimit,
  InitZone, HLock, HUnlock, HPurge, HNoPurge and EmptyHandle all have bit 8 clear
  in their trap words (table 3.2). For these register-based routines, the
  documented effects visible to the caller are therefore D0 and the condition
  codes. EmptyHandle's entry/exit block also lists A0 = h on exit (II-40), which
  is consistent with that.

### 3.2 Trap words (Appendix C)

Alphabetical listing III-215–221 (PDF 1218–1224); numeric listing III-221–226
(PDF 1224–1229). ◉ marks pages whose images I inspected. The lead review
inspected III-226 visually.

| Routine (trap macro) | Word | Interface | Alphabetical page |
| --- | --- | --- | --- |
| InitApplZone | A02C | register | III-217 ◉ |
| SetApplBase (`_SetAppBase`) | A057 | register (A0 = startPtr) | III-219 ◉ |
| SetApplLimit | A02D | register (A0 = zoneLimit) | III-219 ◉ |
| InitZone | A019 | register (A0 = parameter block) | III-217 ◉ |
| HLock / HUnlock | A029 / A02A | register (A0 = h) | III-217 ◉ |
| HPurge / HNoPurge | A049 / A04A | register (A0 = h) | III-217 ◉ |
| EmptyHandle | A02B | register (A0 = h) | III-216 |
| MoreMasters | A036 | register | III-218 |
| ReallocHandle | A027 | register | III-219 ◉ |
| InitResources / RsrcZoneInit | A995 / A996 | stack | III-217 ◉ / III-219 ◉ |
| LoadSeg / UnloadSeg | A9F0 / A9F1 | stack (II-60; II-59) | III-218 / III-220 |
| Launch / Chain | A9F2 / A9F3 | A0-addressed block (II-59/60) | III-218 / III-215 |
| ExitToShell / GetAppParms | A9F4 / A9F5 | stack | III-216 |
| InfoScrap / UnlodeScrap / LodeScrap / ZeroScrap | A9F9 / A9FA / A9FB / A9FC | stack | III-217 ◉ / III-220 / III-218 / III-221 |

All A9F0–A9F5 and A9F9–A9FA words also appear in the numeric listing on III-226
(PDF 1229).

### 3.3 InitApplZone (II-28 ◉, PDF 596)

- **Interface.** Trap `_InitApplZone`; no inputs; on exit D0 holds the result
  code (word).
- **Effect.** It initializes the application heap zone and makes it the current
  zone. "The contents of any previous application zone are lost"; all blocks
  previously in that zone are discarded. The zone's grow-zone function is set to
  NIL.
- **Caller.** The Segment Loader calls it when starting an application; normally
  no one else needs to.
- **Warning.** Reinitializing from a running program is tricky because the
  program's code normally lives in the application zone. To do it safely, the
  code that makes the call must not be in the application zone.
- **Result.** noErr only.
- **Memory movement and interrupts.** It is in Appendix B (III-212). II-11 says
  that only Appendix B routines move blocks and that those routines can never be
  called from an interrupt.
- **Related.** II-25 says the system heap zone is initialized each time the
  system starts, and the application heap zone each time an application starts.
  A running program may call InitApplZone to reinitialize its zone.

### 3.4 SetApplBase (II-28 ◉)

- **Interface.** Trap `_SetAppBase`; A0 = startPtr; on exit D0 holds the result
  code (word).
- **Effect.** It changes the starting address of the application heap zone, then
  calls InitApplZone. Normally only the system calls it.
- **Size of the system zone.** The application zone begins immediately after the
  end of the system zone, so moving its start changes the system zone's size. The
  system zone can grow but never shrink. If startPtr is below the current end of
  the system zone, the call is ignored and the application zone's start is left
  unchanged.
- **Warning and result.** The same warning as InitApplZone applies. The only
  result is noErr. It is in Appendix B (III-213).

### 3.5 SetApplLimit, GetApplLimit, MaxApplZone and the ApplLimit global (II-29/30)

- **SetApplLimit (II-30 ◉, PDF 598).**
  - Trap `_SetApplLimit`; A0 = zoneLimit; D0 holds the result (word).
  - It sets the limit beyond which the application heap can't be expanded. The
    Memory Manager performs expansion automatically when an allocation needs it.
  - "Only the original application zone can be expanded."
  - The zone may grow to include the byte just before zoneLimit, but no
    farther.
  - If the zone already extends beyond the limit, it is not cut back; it just
    can't grow any more.
  - zoneLimit is an address, not a byte count.
  - Assembly programs may instead store the new limit directly in the ApplLimit
    global.
  - Results: noErr, or memFullErr ("Not enough room in heap zone"). The page does
    not say when memFullErr occurs.
  - SetApplLimit is **not** in Appendix B (III-211–213).
- **GetApplLimit (II-29, PDF 597)** is marked [Not in ROM]. Assembly programs
  read the ApplLimit global.
- **MaxApplZone (II-30)** is marked [Not in ROM]. It expands the application
  zone to the limit without purging; if the zone already reaches the limit,
  nothing changes. Result: noErr. II-26 (PDF 594) advises the main segment to
  call MaxApplZone and then MoreMasters. MaxApplZone is not in Appendix B. Under
  SPEC-0023's fixed zone it has nothing to do.
- **Stack allotment (II-17, PDF 585).** The application heap limit separates the
  space available to the application heap from the space reserved exclusively
  for the stack. "At the start of each application program, the limit is
  initialized to allow 8K bytes for the stack." DefltStack and MinStack hold the
  default and minimum sizes of the stack.
- **What the limit restrains (II-18, PDF 586).**
  - The limit restrains heap expansion only. The stack can cross it.
  - Whatever the limit, the application zone never grows to within 1K of the
    current end of the stack.
  - A "stack sniffer" runs 60 times a second during the vertical retrace interrupt
    and calls the System Error Handler when it detects a collision. It can miss
    collisions.

### 3.6 InitZone, only as needed to distinguish it (II-29, PDF 597)

| Aspect | InitApplZone | InitZone |
| --- | --- | --- |
| Target | The original application zone, starting after the system zone (II-28) | A new zone the caller describes |
| Inputs | None | A0 → block: start pointer, limit pointer, a word count of master pointers to allocate in each new block, grow-zone pointer |
| Becomes current | Yes | Yes |
| Grow-zone function | Set to NIL | Taken from the parameter block |
| Prior contents | Explicitly discarded | Not discussed; the memory is reused [INF] |
| Can expand later | Yes, up to ApplLimit (II-13, II-30) | No: only the original application zone can expand (II-30) [INF] |
| Normal caller | The Segment Loader at application start | Programs that subdivide memory |
| Appendix B | Yes | Yes |
| Results | noErr | noErr |

InitZone's page also states private zone-overhead sizes and a size formula. They
are deliberately not recorded (section 2.4). SPEC-0023 defers InitZone, and
nothing in this lifecycle requires it.

### 3.7 Globals involved

Locations come from Appendix D, III-227–231 (PDF 1230–1234; III-227–229 ◉).
Descriptions come from II-51 (PDF 619) and the Appendix D lines.

| Global | Location | Documented meaning | Lifecycle relevance |
| --- | --- | --- | --- |
| MemTop | $108 | End of RAM | Top of the memory map |
| BufPtr | $10C | Address of end of jump table | Upper boundary of the application space (Figure 9) |
| HeapEnd | $114 | End of application heap zone | Fixed in SPEC-0023 |
| TheZone | $118 | Current heap zone | InitApplZone makes the application zone current |
| ApplLimit | $130 | Application heap limit | Reinitialized at each application start (II-17) |
| ApplZone | $2AA | Address of application heap zone | Start of the application zone |
| SysZone | $2A6 | Address of system heap zone | Survives application changes |
| FinderName | $2E0 | Name of the Finder | ExitToShell launches this application (II-59) |
| Lo3Bytes | $31A | $00FFFFFF mask | Master-pointer address mask (II-25) |
| MinStack | $31E | Minimum space allotment for stack (long) | Launch-space input; enforcement undocumented |
| DefltStack | $322 | Default space allotment for stack (long) | Launch-space input |
| GZRootHnd | $328 | Handle to a block not to be moved by the grow-zone function | Grow-zone state; no grow-zone in SPEC-0023 |
| CurApRefNum | $900 | Reference number of the application's resource file | Application identity |
| CurrentA5 | $904 | Boundary between application globals and parameters | A5 world |
| CurStackBase | $908 | Base of stack; start of application globals | Reference point for the stack allotment [INF] |
| CurApName | $910 | Name of the current application | Application identity |
| CurJTOffset | $934 | Offset from A5 to the jump table (word) | A5 world |
| CurPageOption | $936 | Buffer configuration passed to Chain or Launch | Selects the reserved buffers |
| ScrapSize | $960 | Size of desk scrap (long) | Scrap state |
| ScrapHandle | $964 | Handle to desk scrap in memory | Preserved object (II-60; I-454) |
| ScrapCount | $968 | Count changed by ZeroScrap (word) | Scrap state |
| ScrapState | $96A | Where the desk scrap is (word) | Scrap state |
| ScrapName | $96C | Pointer to scrap file name | Scrap state |
| AppParmHandle | $AEC | Handle to Finder information | Recreated per launch (LK-7) |

### 3.8 Lifetime across application transitions

**System versus application heap (II-10, PDF 578).**
- Objects in the system heap zone stay allocated when one application ends and
  another starts.
- The application heap zone is reinitialized automatically at the start of each
  new application, and the contents of the previous application zone are lost.
- An assembly-language note says this reinitialization can be prevented by
  starting the next application with Chain.
- The initial application zone is 6K and can grow. The Segment Loader keeps an
  application's code in the application zone. The Resource Manager and Toolbox
  routines also allocate there.

**Launch (II-60 ◉, PDF 628).**
- Launch is "the same as the Chain procedure ... except that it frees the storage
  occupied by the application heap and restores the heap to its original size".
- Note: "Launch preserves a special handle in the application heap which is used
  for preserving the desk scrap between applications" (cross-reference to
  chapter 15 of Volume I).
- The Finder calls Launch (II-57, PDF 625).
- Inputs: (A0) points to the file name, preceded by its length byte; 4(A0) is
  the buffer-configuration word.

**Chain (II-59 ◉, II-60 ◉).**
- Chain starts an application "without doing anything to the application heap",
  so the current application's data stays in the heap.
- It configures the sound and screen buffers: 0 gives the main buffers and the
  most memory; a positive value gives the alternate sound buffer and the main
  screen buffer; a negative value gives both alternate buffers.
- CurPageOption keeps the most recent 4(A0) value.
- Chain closes the previous application's resource file and opens the new
  application's file. Call DetachResource for any resources you still want to
  access.
- A warning says the alternate buffers are unsupported on the Macintosh XL and
  may not be supported in future models.

**ExitToShell (II-59 ◉).**
- It exits "by starting up the Finder (after releasing the entire application
  heap)".
- The assembly-language note says it actually launches the application named in
  FinderName.

**Desk scrap at startup (I-454 ◉, PDF 464, Figure 1).**
- The desk scrap starts out in the application heap, and a handle to it is kept
  in low memory.
- When starting an application, the Segment Loader temporarily moves the scrap
  out of the heap into the stack, reinitializes the heap, and puts the scrap back
  in the heap.
- For a short time two copies exist in the memory allocated for the stack and the
  heap. The scrap therefore can't be larger than half that memory.
- Figure 1 shows three stages, with the handle staying in low memory throughout.
- I-453 (PDF 463): the scrap is usually in memory but may be on disk. It "must be
  read back into memory when the application terminates", because the user may
  then switch disks.
- I-457 (PDF 467): InfoScrap describes scrapSize, scrapHandle (NIL when the scrap
  is not in memory), scrapCount, scrapState (positive in memory, zero on disk,
  negative before ZeroScrap) and scrapName. A note says scrapState can be zero
  while the scrap is really in memory.
- I-458 (PDF 468): UnloadScrap writes the scrap to the scrap file and releases its
  memory. LoadScrap reads it back. Each does nothing if the scrap is already
  where it would put it.

**Resource Manager.**
- I-114 (PDF 124): RsrcZoneInit "is called automatically when your application
  starts up". It closes every open resource file except the system resource file.
  Then, for each system resource that was read into the application heap
  (resSysHeap = 0), it replaces that resource's handle in the resource map with
  NIL, because the previous application heap no longer exists.
- I-115 (PDF 125): CloseResFile releases the memory of each of the file's
  resources and of its map. A CloseResFile of every open resource file except the
  system file happens automatically when the application terminates.
- I-120 (PDF 130): ReleaseResource frees a resource's data and sets its map entry
  to NIL. DetachResource sets the map entry to NIL but leaves the data, so the
  handle stops being a resource handle.

**Drivers, desk accessories and other application-heap code.**
- II-188/189 (PDF 756/757): unlocked RAM drivers in the application heap are lost
  whenever the heap is reinitialized, for example at application startup. If
  dNeedGoodBye (bit 4) is set, the driver's control routine is called first with
  csCode goodBye (−1).
- II-190 (PDF 758): if a driver keeps a handle in dCtlStorage to a block in the
  application heap, "its handle will be set to NIL when the heap is
  reinitialized".
- I-446 (PDF 456): a desk accessory's private storage shouldn't be in the system
  heap, because the application heap is reinitialized when an application
  terminates and the driver is lost before it can dispose of that storage.
- I-440 (PDF 450): because the application heap is released when the application
  terminates, every desk accessory goes away at that time.
- II-289 (PDF 857) and II-322 (PDF 890): on a Macintosh 128K, ATP and NBP code
  loaded into the application heap is lost when another application starts and
  must be reloaded. II-289 also says the ATP driver installs a vertical-retrace
  task.
- I-484 (PDF 494): InitAllPacks has already been called when an application
  starts.

**Finder information.**
- II-57 (PDF 625): assembly programs reach the Finder information through
  AppParmHandle.
- II-58 (PDF 626): GetAppParms returns CurApName, CurApRefNum and AppParmHandle.

**System error recovery.**
- II-358 (PDF 926): on Resume, the System Error Handler restores A5, sets the
  stack pointer to CurStackBase (discarding the stack), and jumps to the resume
  procedure.

### 3.9 Master pointers, flags and segment state

- **Flags (II-25, PDF 593).** The high byte of a master pointer holds the flags:
  bit 7 lock, bit 6 purge, bit 5 resource. The bits have numeric consequences;
  for example, the lock bit is also the sign bit. Lo3Bytes holds the mask for the
  address part.
- **Block properties (II-10/11, PDF 578/579).**
  - Relocatable and nonrelocatable are permanent properties of a block.
  - A relocatable block may be locked or unlocked, and when unlocked it may be
    purgeable or unpurgeable; these attributes can change.
  - A new relocatable block starts unlocked and unpurgeable.
  - Only Appendix B routines move blocks, and they can never be called from an
    interrupt.
- **Purging (II-14, PDF 582; II-40, PDF 608).**
  - Only relocatable blocks explicitly marked unlocked and purgeable can be
    purged.
  - Purging removes the block and frees its space. The master pointer stays
    allocated but is set to NIL, so handles to it become empty.
  - Reallocation recovers the space, not the contents.
  - A copy of a master pointer made by dereferencing a handle is "left dangling"
    if the block moves or is purged (II-14).
  - EmptyHandle purges a specific block. The block must be unlocked but need not
    be purgeable; a locked block yields memPurErr. Handles stay valid but empty.
- **HLock and HUnlock (II-41, PDF 609).** HLock prevents a relocatable block from
  moving; HUnlock lets it move. Each does nothing if the block is already in that
  state. Results: noErr, nilHandleErr (NIL master pointer), memWZErr (free block).
- **HPurge and HNoPurge (II-41/42; II-42 ◉, PDF 610).** HPurge marks a block
  purgeable and HNoPurge marks it unpurgeable; each is idempotent. A note says
  HPurge on a locked block doesn't unlock it but does mark it purgeable; a later
  HUnlock makes it subject to purging. Results: noErr, nilHandleErr, memWZErr.
- **Warning (II-26, PDF 594).** Before accessing a purgeable block, check whether
  its handle is empty. II-27 adds that interrupt code must make no Memory Manager
  calls, directly or indirectly, and can't depend on handles to unlocked blocks
  being valid.
- **MoreMasters (II-31, PDF 599)** allocates another block of master pointers in
  the current zone (noErr or memFullErr). [INF] So master pointers belong to a
  zone and are discarded with that zone.
- **Segments (II-55, PDF 623).** A segment is at most 32K. A "loaded" segment has
  been read in by the Resource Manager and locked "(so that it's neither
  relocatable nor purgeable)". When unloaded, a segment is "made relocatable and
  purgeable".
- **Unloading (II-57, PDF 625).**
  - Calling UnloadSeg for every segment at the end of the main loop is harmless
    "since the segments aren't purged unless necessary".
  - The main segment is always loaded and locked.
  - A segment must never unload its caller, because return addresses on the stack
    would refer to code that may be moved or purged.
- **UnloadSeg (II-59 ◉).** It makes the segment relocatable and purgeable. The
  segment is not actually purged until its memory is needed. If it is purged, the
  Segment Loader reloads it on the next call into it. UnloadSeg works only when
  called from outside the segment being unloaded.
- **LoadSeg (II-60 ◉).** If the segment isn't in memory, LoadSeg calls the
  Resource Manager to read it in. It changes all of the segment's jump-table
  entries to the loaded state and invokes the called routine. II-61 (PDF 629):
  UnloadSeg restores the entries to the unloaded state.

### 3.10 Interrupt-time restrictions

Appendix B (III-211–213, PDF 1214–1216) lists the routines that may move or purge
memory and says none of them may be called from within an interrupt, such as a
completion routine or a VBL task.

| In Appendix B | Not in Appendix B |
| --- | --- |
| InitApplZone, SetApplBase, InitZone, MoreMasters, EmptyHandle, ReallocHandle, PurgeMem, Launch, Chain, ExitToShell, LoadSeg, UnloadSeg, InitResources, RsrcZoneInit, CloseResFile, ReleaseResource, LoadScrap, UnloadScrap, ZeroScrap, InitAllPacks | SetApplLimit, MaxApplZone, HLock, HUnlock, HPurge, HNoPurge, GetAppParms, SetGrowZone, InfoScrap |

II-27's warning is broader: interrupt code must make no Memory Manager calls at
all. So the routines in the right-hand column are still barred from interrupt
code [DOC85]. A routine's absence from Appendix B is not a statement that it is
safe at interrupt time (see LK-14).

### 3.11 Documented results and failure signals

| Routine | Documented results |
| --- | --- |
| InitApplZone, SetApplBase, InitZone | noErr only (II-28/29) |
| SetApplLimit | noErr, memFullErr; condition unstated (II-30) |
| MaxApplZone | noErr (II-30) |
| MoreMasters | noErr, memFullErr (II-31) |
| HLock, HUnlock, HPurge, HNoPurge | noErr, nilHandleErr, memWZErr (II-41/42) |
| EmptyHandle | noErr, memWZErr, memPurErr (II-40) |
| Launch, Chain, ExitToShell, LoadSeg, UnloadSeg | No result codes listed (II-59/60) |

System errors (II-364/365, PDF 932/933):

| ID | Meaning |
| --- | --- |
| 15 | A GetResource call to read a segment failed |
| 25 | Can't allocate the requested block in the heap |
| 26 | A GetResource call to read 'CODE' resource 0 failed |
| 28 | The stack has expanded into the heap |
| 41 | The file named "Finder" can't be found |

None of these pages describes rollback, partial completion, or the state left
behind after a failed application start.

### 3.12 Memory organization and launch space

**Figure 9 (II-19 ◉, PDF 587), from the top of RAM down:**
1. 28 bytes, with MemTop at the very top
2. Main sound buffer, 740 bytes
3. 128 bytes for the System Error Handler
4. Main screen buffer, 21,888 bytes, with ScrnBase at its start
5. A gap of 796 bytes
6. Alternate sound buffer, 740 bytes
7. A gap of 9,344 bytes
8. Alternate screen buffer, 21,888 bytes
9. BufPtr
10. Jump table
11. Application parameters, 32 bytes, with A5 = CurrentA5 at their base
12. Application globals
13. QuickDraw globals, 206 bytes
14. CurStackBase
15. Stack (SP)
16. ApplLimit
17. HeapEnd
18. Application heap, with ApplZone at its base
19. System heap, with SysZone at its base
20. System globals, 2,816 bytes

"Application space" spans from the application heap to the jump table.

**II-20 (PDF 588).**
- The lowest 2,816 bytes hold the system globals, followed by the system heap and
  then the application space.
- The first application parameter points to the QuickDraw globals.
- Using the alternate buffers reduces the memory available to the application,
  and the Segment Loader provides the means to request them.

**128K buffer addresses (III-19, PDF 1022; III-21, PDF 1024).**
- Main screen $1A700; alternate screen $12700.
- Main sound $1FD00; alternate sound $1A100.
- On a 512K, add $60000 to each.
- The Segment Loader must be told when the alternate buffers are wanted.

[INF] Figure 9's sizes and gaps agree with these 128K addresses. The alternate
screen buffer ($12700, 21,888 bytes) ends 9,344 bytes below the alternate sound
buffer ($1A100). That buffer ends 796 bytes below the main screen ($1A700). The
main screen ends 128 bytes below the main sound buffer ($1FD00), and the main
sound buffer ends 28 bytes below $20000. Figure 9 shows BufPtr at the bottom of
the alternate screen buffer in the configuration it depicts. No page gives
BufPtr for the other two configurations, so LQ-8 stays open.

**Other launch-space facts.**
- II-9 (PDF 577): the system heap is typically 16.75K on a 128K and 48K on a 512K
  or XL. Its initial size comes from the volume's system startup information
  (II-120, PDF 688). These are historical observations, not ClasSICK values.
- II-61/62 (PDF 629/630): CODE 0 gives
  - the above-A5 size, measured from A5 "to upper end of application space";
  - the below-A5 size (application and QuickDraw globals);
  - the jump table's length;
  - the jump table's offset from A5, which is 32 for all applications.
- I-106 (PDF 116) gives Apple's own resource-map overhead per resource. That is an
  Apple implementation cost, not a ClasSICK budget figure.

## 4. Internal inconsistencies and edition disagreements

### 4.1 Inside SRC-0071 [INT]

| Label | Statements | Reading carried forward |
| --- | --- | --- |
| HL-I1 | II-10: "relocatable" is a permanent property, and locking prevents movement. II-55: a loaded segment is locked "(so that it's neither relocatable nor purgeable)"; an unloaded one is "made relocatable and purgeable" (also II-59). | [INF] II-55/59 use "relocatable" to mean currently movable. The segment stays a relocatable (handle) block; loading sets the lock and clears purgeability, and unloading does the reverse. Section 6, HL-E9. |
| HL-I2 | II-60: Launch preserves "a special handle in the application heap". I-454: a handle to the scrap is in low memory, and the scrap is moved out of the heap and back. | [INF] Both hold if the low-memory global ScrapHandle holds a handle whose block is in the application heap. Neither page says whether the handle value (the master pointer's address) after the reset equals the old one, or where the new master pointer lives. HL-Q3. |
| HL-I3 | II-10: reinitialized "at the start of each new application". I-446 and I-440: reinitialized or released "when an application terminates". II-59: ExitToShell releases the heap before starting the Finder. | The two directions of a transition are documented from different viewpoints. Exact timing relative to goodBye, CloseResFile and RsrcZoneInit is HL-Q7. |
| HL-I4 | II-59: ExitToShell runs "after releasing the entire application heap"; its assembly note says it launches FinderName. II-60: Launch preserves the scrap. | [INF] If ExitToShell works through Launch, the scrap survives. II-59's wording does not say so. HL-Q3. |
| HL-I5 | II-57 and II-59: Chain does nothing to the application heap. II-60: Chain closes the previous application's resource file. I-115: closing a resource file releases its resources' memory. | [INF] Resources loaded from the closed file are released, unless detached first, which is why II-60 recommends DetachResource. So "nothing to the heap" is not literal for resource handles. Whether RsrcZoneInit runs at a Chain is undocumented (HL-Q5). |
| HL-I6 | SetApplLimit can return memFullErr (II-30), is absent from Appendix B, and II-27 forbids any Memory Manager call at interrupt time. MaxApplZone grows the zone and is absent from Appendix B. | Absence from Appendix B means "does not move or purge", not "callable at interrupt time". Section 3.10. |

### 4.2 SRC-0071 versus the Promotional Edition [PE-attr]

None of these statements were rechecked in this session (section 2.2).

| Label | Topic | SRC-0071 | Promotional Edition, as attributed | Attribution |
| --- | --- | --- | --- | --- |
| HL-D1 | Typical system heap on a 128K | 16.75K (II-9) | 16.5K (MM-4) | `memory-manager-draft.md`, earlier Claude draft |
| HL-D2 | ExitToShell | Launches FinderName after releasing the heap (II-59) | Starts the Finder "with the Launch procedure" (SL-11) | `launch-segment-contract-draft.md`, untracked earlier Claude draft |
| HL-D3 | Why a segment must not unload its caller | Code "may be moved or purged" (II-57) | Code "no longer in memory" (SL-7) | Same draft; the lead review rechecked SL-7 for the unload warnings |
| HL-D4 | UnloadSeg only from outside the segment | Stated (II-59) | Not stated | Same draft |
| HL-D5 | DetachResource advice at Chain | Stated (II-60) | Not stated | Same draft |
| HL-D6 | Default 8K stack allotment | II-17 | Same (MM-13) | `launch-segment-lead-review.md`: the lead confirmed MM-13 |
| HL-D7 | Initial application zone of 6K, and reinitialization at each launch | II-10, II-25 | Same. The 6K figure is marked as in both editions with no Promotional Edition page given; reinitialization is cited to MM-23 | `memory-manager-draft.md`; `launch-segment-contract-draft.md` |
| HL-D8 | Disposal register effects (teardown-adjacent) | DisposPtr/DisposHandle: D0 only | Also "A0: 0" on exit (MM-33, MM-37) | `memory-manager-draft.md` (DEC-9) |

HL-D2 and HL-D3 matter for lifetime.
- HL-D2 makes ExitToShell's scrap preservation explicit through Launch, if
  confirmed.
- HL-D3 describes an unloaded segment as gone. The 1985 text says it stays in
  memory until the space is needed.

ClasSICK's no-purge profile (LK-10) matches the 1985 reading.

The Promotional Edition comparison has **not** been done for any of these:
- InitApplZone's warning and result list;
- SetApplBase's ignore rule;
- SetApplLimit's memFullErr;
- the HPurge-on-locked note;
- Launch's desk-scrap note;
- RsrcZoneInit's NIL replacement;
- the dCtlStorage and goodBye text;
- the I-454 scrap move.

Each is HL-Q18.

### 4.3 January 1984

Neither edition describes January 1984 behavior. SRC-0071 describes ROM version
105 and a May 1984 System file in a 1985 book with later printings. The
Promotional Edition chapters are dated 8/24/84 and 10/9/84. Every fact in
section 3 still needs confirmation for the January 1984 profile before a
specification adopts it (HL-Q19).

## 5. Where documentation stops: open questions [OPEN]

| Label | Question | Where the documentation stops |
| --- | --- | --- |
| HL-Q1 | Which globals InitApplZone writes. TheZone follows from "makes it the current zone". It is not stated for ApplZone, HeapEnd, ApplLimit or GZRootHnd. | II-28 lists effects, not globals |
| HL-Q2 | Who sets ApplLimit at application start (Segment Loader, InitApplZone or other), and from which reference point the 8K is measured (CurStackBase, SP at entry, or BufPtr). Whether the allotment always equals DefltStack, and what, if anything, enforces MinStack. | II-17 says the limit "is initialized to allow 8K"; II-51 only names DefltStack/MinStack |
| HL-Q3 | Whether the scrap handle value survives a Launch (same master-pointer address or a new one); whether ScrapHandle is rewritten; the new block's lock/purge state; what happens when the scrap exceeds the half-memory bound or is on disk; whether ExitToShell preserves it (HL-I4). | II-60 and I-454 describe the move, not the identity |
| HL-Q4 | Where the Finder-information block lives (application or system heap), and when it is created relative to the reset. | II-57/58 give only AppParmHandle and GetAppParms. LK-7 covers our own placement |
| HL-Q5 | What Chain does to system resources in the retained heap (whether RsrcZoneInit runs), to the old application's code segments, and to the A5 world, jump table and stack, which the new application's CODE 0 sizes must change. | II-59/60 say only that the heap is untouched and the resource file is closed |
| HL-Q6 | What happens to every other system-side reference into a discarded application heap: queue entries (for example the 128K ATP vertical-retrace task, II-289), window and port lists, and event-queue or driver state other than dCtlStorage. | Documented only for the resource map (I-114), dCtlStorage (II-190), goodBye (II-188/189) and desk accessories (I-440) |
| HL-Q7 | The order of operations during a transition. | Only partial orders are documented: goodBye comes before reinitialization (II-188/189); the scrap leaves before reinitialization and returns after it (I-454); RsrcZoneInit runs "when your application starts up" (I-114); resource files close at termination (I-115) |
| HL-Q8 | Failure after the heap is released: a missing or unexecutable file (LQ-12), an unreadable CODE 0 (ID 26), a failed segment read (ID 15), allocation failure (ID 25), a missing Finder (ID 41). Whether any recovery, resume or rollback exists. | II-364/365 name the errors; nothing describes recovery from a failed launch |
| HL-Q9 | When SetApplLimit returns memFullErr; whether it checks odd, low or above-stack limits; whether a direct store to ApplLimit skips any such check. | II-30 lists the code only |
| HL-Q10 | SetApplBase with startPtr above the current zone start: which globals change, how the system zone is extended, and what happens when startPtr reaches the limit or the stack. | II-28 describes intent only |
| HL-Q11 | The flag byte of a purged handle (whether lock, purge and resource bits survive in a NIL master pointer) and after ReallocHandle. Whether LoadSeg of a still-resident segment clears the purge bit as well as setting the lock bit (II-55 suggests both [INF]). | II-14, II-35, II-40 and II-60 are silent |
| HL-Q12 | Whether LoadSeg or UnloadSeg touches the resource bit (bit 5) of a segment handle. | Not stated; presumably unchanged [INF] |
| HL-Q13 | Whether InitApplZone is safe while the stack or registers hold pointers into the zone (for example a staged scrap on the stack), beyond the rule that the calling code itself must be outside it. | II-28 warning only |
| HL-Q14 | Every behavior of a stale handle or pointer into a discarded application zone. Nothing promises NIL, a fault, reuse detection or preserved contents. Only the resource-map and dCtlStorage cases are cleaned up by the system. | No page addresses stale handles across a reset; II-14 calls dereferenced copies "dangling" after movement or purging |
| HL-Q15 | What "restores the heap to its original size" means for Launch: the 6K initial size (II-10) or a profile value, and whether the zone start is unchanged. | II-60 |
| HL-Q16 | Whether payload bytes of the discarded zone are cleared. | Not stated anywhere read |
| HL-Q17 | How the 1K heap-to-stack margin interacts with the limit and the current SP during growth. This matters only if a profile admits zone growth, which SPEC-0023 does not. | II-18 |
| HL-Q18 | All Promotional Edition comparisons listed at the end of section 4.2. | SRC-0068 not available here |
| HL-Q19 | January 1984 applicability of every fact above. | Section 4.3 |

These existing questions remain open and interact with the above: LQ-5 and AL-4
(entry state), LQ-6 (zeroing of globals and parameters), LQ-7 (main program
return), LQ-8 (BufPtr per buffer configuration), LQ-12 (Launch/Chain failure),
LQ-15 (unloading the caller).

## 6. Proposed engineering decisions [ENG]

None of these is documented behavior. Each is offered for lead review as a
ClasSICK choice consistent with the facts above and the existing contracts. They
apply to a host-driven, CODE-only profile (LK-11) in which guest Launch and Chain
are unsupported.

### HL-E1: An application-zone lifecycle with five phases

Define a host-only operation, separate from SPEC-0028 sessions, that resets the
application zone in five phases:

1. **Preflight (no writes).** Validate, using checked arithmetic only:
   - the profile values: zone bounds, B, stack allotment S, minimum zone H_min,
     ApplLimit, HeapEnd;
   - that no session or callback is active (HL-E11);
   - that the call is not in an interrupt context, known or unknown (HL-E10);
   - the scrap's state and size (HL-E5);
   - the Finder-information size;
   - the metadata capacity: SPEC-0023 cells and records;
   - the total required post-reset allocations against the zone (section 7).

   A failed preflight writes nothing except the report.
2. **Staging.** Copy each preserved object (the scrap, under HL-E5) into an owned
   staging area outside the application zone. Its capacity is fixed by the
   profile and charged to the RAM budget. Staging writes only to that area.
3. **Commit.** In one step:
   - retire every application-zone record by advancing the zone epoch (HL-E6);
   - clear the zone's side records and cell band;
   - apply the system-side scrubs (HL-E12);
   - write TheZone, ApplLimit and the other globals the profile defines;
   - recreate preserved objects from staging.

   Preflight and staging must reserve everything the commit needs, so the commit
   has no ordinary failure path.
4. **Population.** Create the Finder information (HL-E14) and the A5 world, jump
   table and CODE 1 under the launch contracts (LK-1/2/5/6/7/20).
5. **Ready.** The operation reports success, and a SPEC-0028 session may then be
   started.

Basis: II-28, II-60 and I-454 show that reset discards everything except
deliberately preserved state. The phases are original.

### HL-E2: Refusal before commit has no effect

Every refusal during preflight or staging leaves unchanged:
- guest RAM outside the staging area;
- low-memory globals;
- the manager's records;
- the gateway.

Only the report changes. This matches SPEC-0023's contract-failure rule and
SPEC-0028's pre-entry refusal rule. The staging area's contents after a refusal
are unspecified and charged, never relied on.

### HL-E3: Failure after commit leaves retained fault state, with no rollback

Once committed, the previous application zone is gone, as II-10 and II-28
document. A failure during population leaves:
- the new epoch, with the preserved scrap recreated;
- whatever population objects were created;
- a report naming the phase reached and the cause.

No rollback to the previous heap is claimed. No session is started. The state
stays inspectable until the host requests teardown (HL-E4) or a fresh reset.
Cleanup is not rollback (lead review, test-plan corrections).

### HL-E4: Successful teardown reuses the reset without population

When a SPEC-0028 session ends by explicit exit (the future ExitToShell binding)
or by a valid main return, the host may request teardown. Teardown runs:
1. preflight;
2. staging;
3. commit, including HL-E12's scrubs, the future goodBye notification and
   resource-file closing.

It does **not** run population.

Result: an empty application zone in a new epoch, still holding the preserved
scrap, with the system zone untouched. This mirrors II-59's ExitToShell
(release the heap) followed by the next Launch (preserve the scrap). It does not
start a Finder (LK-8).

A session that ends in a fault is not torn down automatically. SPEC-0028 already
keeps fault snapshots distinct from application-lifetime teardown. A second
teardown of an empty zone is allowed, and its only effect is another epoch.

### HL-E5: Preserve the scrap by staging it and recreating it

- **Preserve** when ScrapHandle is a live, non-empty application-zone handle whose
  logical size equals ScrapSize. Decide this independently of ScrapState, since
  I-457 notes that state zero can occur while the scrap is in memory.
- **Refuse in preflight** when ScrapHandle is non-NIL but forged, foreign, freed,
  a system-zone object, or of the wrong size.
- **When ScrapHandle is NIL, or empty (its master pointer NIL):** nothing is
  staged, and after the commit ScrapHandle is NIL.
- **After the commit:**
  - allocate a new relocatable block of the same logical size (zero sizes
    included);
  - copy the staged bytes into it;
  - write ScrapHandle;
  - leave ScrapSize, ScrapCount, ScrapState and ScrapName unchanged;
  - give the new block the documented defaults for a new relocatable block:
    unlocked and unpurgeable (II-11).
- **No handle-identity promise.** The new handle value may differ from the old
  one. Guest code must re-read ScrapHandle or call InfoScrap (HL-Q3).
- **Capacity.** If staging capacity or zone room is short, refuse in preflight.
  Never drop the scrap silently.
- **I-454's bound.** Its "half of stack and heap memory" is a historical bound,
  not a ClasSICK requirement. A profile may stage in a dedicated area instead of
  the stack, as long as the area is charged.
- Rejected alternative: discard the scrap and mark it uninitialized. This
  conflicts with II-60.

### HL-E6: A zone epoch and an honest stale-reference policy

- Each application-zone record carries the zone's epoch, which every commit
  advances.
- The commit clears the cell band, so a guest that reads through a
  previous-epoch handle whose cell has not been reused finds a NIL master
  pointer.
- Manager calls with such a handle are treated as calls on an unallocated cell
  under SPEC-0023. Under its current invalid-object rule, that is memWZErr.
  Labeled alternative: nilHandleErr, because the master pointer reads NIL. Not
  proposed, because no live record backs the cell.
- Once a cell or address is reused, a stale handle or pointer is
  indistinguishable from the new object. SPEC-0023 already states this limit.
- The only guarantees are:
  - no native undefined behavior;
  - no manager-mediated corruption of objects that the call does not name.
- Direct guest dereferences of stale values read whatever RAM holds, with no
  promise (HL-Q14).
- The counter's width and its saturation policy must be defined. Proposal:
  refuse the reset at saturation rather than wrap.

### HL-E7: Guest reset routines in the first profile

- **Unsupported in the first profile** (LK-11), with an explicit status: guest
  InitApplZone (A02C), SetApplBase (A057), Launch (A9F2) and Chain (A9F3).
- **If InitApplZone is admitted later:**
  - refuse when the calling PC or any active session return token lies in the
    application zone (II-28 warning);
  - refuse in interrupt context;
  - run HL-E1's preflight, staging and commit, with no population;
  - return noErr in D0, with condition codes from D0's low word. A0, A1, D1 and
    D2 are preserved (I-94/95).
- **If SetApplBase is admitted later:**
  - a startPtr below the system zone's end is a documented no-op: noErr, and
    InitApplZone is not invoked (II-28);
  - in a fixed-zone profile, any other value is refused, because ClasSICK's
    system zone cannot grow.

### HL-E8: The application limit

Keep SPEC-0023's rules: ApplLimit must be even and within the application zone's
payload area and configured end, and lowering it never cuts existing objects.

**At commit,** set ApplLimit to the profile's value. Proposed reading:
CurStackBase − S, with S defaulting to 8K (II-17) and taken from DefltStack where
the profile provides one. HL-Q2 records the reference-point question. Refuse in
preflight unless all of these hold:
- ApplZone + H_min ≤ ApplLimit ≤ configured zone end;
- ApplLimit is even;
- the stack span [ApplLimit, CurStackBase) does not overlap the zone's
  reserved metadata (LK-15).

**If SetApplLimit is admitted to the register adapter:**
- noErr for an accepted value;
- memFullErr, as the documented code under an engineering condition, for a
  value outside that envelope;
- A0 preserved (bit 8 clear);
- refused in interrupt context (II-27).

A direct guest store to ApplLimit keeps SPEC-0023's validation at call
boundaries.

A 1K margin from the current SP (II-18) is unnecessary while the zone cannot
grow. A future growth profile must decide it.

### HL-E9: Segment and handle flag transitions, kept apart

The lifecycle distinguishes these states:

| State | Master-pointer flags | Block resident | Handle | Who changes it |
| --- | --- | --- | --- | --- |
| Loaded segment | lock = 1, purge = 0 | Yes, fixed | Valid | LoadSeg, or launch for CODE 1 |
| Unloaded segment | lock = 0, purge = 1 | Yes, movable by SPEC-0023 compaction | Valid, non-empty | UnloadSeg |
| Purge-eligible block | lock = 0, purge = 1 | Yes until purged | Valid | HUnlock/HPurge |
| Purged (empty) handle | Master pointer NIL | No | Valid but empty | Future purge contract only; none exists (LK-10) |
| Disposed handle | Cell freed | No | Invalid | DisposHandle |
| Reset-discarded handle | Cell cleared, epoch retired | No | Stale (HL-E6) | Reset or teardown commit |

- **UnloadSeg** (non-main segment, under LK-17's safety rules):
  - clear bit 7 and set bit 6;
  - leave bit 5 and the address bits alone;
  - restore the unloaded entries (LK-5);
  - never dispose of or empty the block.
- **LoadSeg** of a resident unloaded segment:
  - set bit 7 and clear bit 6, following II-55's "neither relocatable nor
    purgeable" as read under HL-I1;
  - recompute entry targets from the master pointer's current address, since
    compaction may have moved the block (LK-10's revalidation).
- **LoadSeg** of a segment that is absent belongs to a future Resource Manager or
  purge contract.
- **The main segment** stays locked and unpurgeable. UnloadSeg on it is a no-op
  with a diagnostic (LK-9).
- **HPurge and HNoPurge, if admitted,** change only bit 6 and are idempotent.
  HPurge on a locked block sets bit 6 and leaves bit 7 set (II-42). Results follow
  SPEC-0023's conventions: nilHandleErr for a NIL handle or NIL master pointer,
  memWZErr for a freed or forged object.
- **Purge eligibility** creates no purging. Flags are read at call boundaries,
  because guests may write the flag byte directly (SPEC-0023).

### HL-E10: Interrupt context

Refuse reset, teardown, SetApplLimit and every flag routine before any effect in
a known interrupt context, and in unknown contexts. Basis: II-27, III-211, LK-14
and SPEC-0023's existing refusal of every call in interrupt context.

### HL-E11: Interplay with sessions

Reset and teardown run only when no SPEC-0028 session (root or callback) is
active on the guest. They never run from a guest callback in the first profile.
The session's fault snapshot is taken before any teardown and is never altered by
it. This draft adds no session behavior.

### HL-E12: Scrubbing system-side references

Each ClasSICK service that stores a reference into the application zone
registers a scrub step that runs during commit, before preserved objects are
recreated.

- **Documented cases, once their services exist:**
  - resource-map entries for application-heap resources become NIL (I-114);
  - application-file maps are closed (I-115);
  - driver dCtlStorage pointing into the application zone becomes NIL (II-190);
  - dNeedGoodBye drivers receive goodBye before commit (II-188/189). This waits
    for a callback contract under SPEC-0026/0027.
- **Until then,** preflight refuses a reset if any registered guest RAM driver,
  desk accessory or queue entry refers into the application zone. None is
  admitted today.
- **Undocumented cases** (HL-Q6) are defined by each service's own contract,
  never by assumed Apple behavior.

### HL-E13: No payload clearing promised

Discarded payload bytes are left unspecified. A test may assert nothing about
them except where preserved or newly created objects overwrite them. The cell
band is cleared (HL-E6).

Labeled alternative: a deterministic fill for reproducibility, charged to time
rather than RAM. Not proposed as the default.

### HL-E14: Finder information is created after commit

- Create the Finder information as a new application-zone handle during
  population (HL-E1, phase 4).
- Write AppParmHandle and the +16 parameter slot under LK-7.
- Never carry an old AppParmHandle value across a reset.
- Its size is part of H_min.
- Placement in the application zone is an engineering choice; the historical
  placement is HL-Q4.

### HL-E15: Chain stays out of scope

Chain is unsupported (LK-11). Admitting it later needs its own contract covering:
- retained-heap objects;
- release of the closed resource file's resources (HL-I5);
- the new A5 world;
- treatment of the old application's segments (HL-Q5).

### HL-E16: Report contents

A reset or teardown report records:
- the operation (reset or teardown);
- the phase reached (preflight, staging, commit or population);
- the refusal or fault cause;
- the epoch before and after;
- the preserved scrap's size and its old and new handle values;
- the resulting ApplZone, TheZone, ApplLimit and HeapEnd values;
- whether retained fault state exists.

The report never reuses historical system-error IDs for ClasSICK refusals unless
a future contract maps them explicitly.

## 7. Launch-space constraints and the inputs needed for BufPtr and a minimum zone

Documented evidence: section 3.12, II-17/18 and II-61/62. No numeric BufPtr (B)
or minimum application-zone size (H_min) is selected here, and no 128K
feasibility is claimed. LK-15 already keeps B, S and H_min as explicit
parameters.

### 7.1 Inputs a profile must supply or measure

1. **Target RAM top (MemTop)** for the machine profile.
2. **Buffer configuration** (CurPageOption sign) and the fixed areas above B for
   that configuration. Figure 9 gives the sizes and gaps (28; 740; 128; 21,888;
   796; 740; 9,344; 21,888 bytes), and III-19/21 give the 128K addresses. The
   exact B for each configuration remains LQ-8.
3. **ClasSICK-owned reservations** at the top of RAM or below B, such as
   diagnostic or ROM-support areas, each with its owner.
4. **CODE 0 sizes:** above-A5 (A5 to the top of the application space) and
   below-A5 (application and QuickDraw globals). The jump-table offset is 32
   and its length is checked under LK-1/2.
5. **Stack allotment S.** The documented default is 8K (II-17). The profile also
   needs:
   - a MinStack policy;
   - the measured stack use of ClasSICK's own dispatcher, gateway and exception
     paths;
   - SPEC-0026/0028 token pushes;
   - any scrap staging placed on the stack.
6. **System side:** system globals (2,816 bytes, II-20); the system zone's
   configured end; SysZone. The historical 16.75K typical size (II-9) is not a
   ClasSICK value.
7. **Application-zone metadata:** SPEC-0023's fixed cell band and records, even
   rounding, and the two-byte reservation for zero-size objects. Every metadata
   byte is charged to the RAM budget.
8. **Required allocations after reset:**
   - the preserved scrap, up to the profile's scrap ceiling;
   - the Finder information;
   - CODE 1, up to 32K (II-55);
   - the immutable jump-table mirror and per-segment state (LK-5);
   - any later resource-map storage, measured from ClasSICK's own
     implementation and never from I-106's Apple figure;
   - package and Toolbox initial allocations as those services arrive (I-484).
9. **Workload headroom:** the application allocations the profile promises to
   support, stated per target workload.
10. **Margins:** whether to adopt II-18's 1K margin, and the staging-area
    capacity.

### 7.2 Symbolic relations (no values)

- A5 = B − aboveA5 [INF from II-51's "end of jump table" and II-62's above-A5
  definition]
- CurStackBase = A5 − belowA5 [INF from Figure 9]
- ApplLimit = CurStackBase − S (HL-E8 proposal; HL-Q2)
- ApplZone = the end of the system zone (II-28)
- Required: ApplZone + H_min ≤ ApplLimit (LK-15), with overflow and overlap
  guards
- H_min ≥ metadata + preserved scrap + Finder information + CODE 1 + loader state
  + promised headroom
- Staging capacity ≥ the profile's scrap ceiling

These relations show which values must be measured. They do not show that any
choice fits in 128K.

## 8. Dependencies on current contracts

| Contract | Relevance | What heap lifecycle needs from it |
| --- | --- | --- |
| SPEC-0023 | Fixed zones; 32 cells in a 128-byte band per zone; fixed HeapEnd; validated ApplLimit; no growth, purging or EmptyHandle; interrupt refusal; stale-alias limit | A zone-reset operation with preflight and a single commit; epoch tagging; a cell-band clear; flag-only routines (HPurge/HNoPurge) if admitted; SetApplLimit admission rules (HL-E8) |
| SPEC-0024 | Resource reader | CODE extraction for population; no Resource Manager map exists to scrub yet |
| SPEC-0026/0027 | Returning calls and patches | A future goodBye callback and system-side scrub hooks (HL-E12) |
| SPEC-0028 (lead's work, untracked at this revision) | Bounded sessions with exit status, caller restoration, and fault snapshots distinct from teardown | Reset and teardown run only between sessions (HL-E11). A session's end status selects teardown or retained fault inspection (HL-E3/E4). Not duplicated here |
| SPEC-0022 | Owned guest map | Staging-area ownership and checked spans |
| LK-5/6/7/8/9 | Jump-table mirror, entry state, parameters, zeroing and exit, main segment | Population phase content; teardown versus fault (LK-8) |
| LK-10 | Purging deferred | HL-E9 flags without purging |
| LK-11 | Guest Launch/Chain unsupported | HL-E7, HL-E15 |
| LK-14 | Interrupt context | HL-E10 |
| LK-15 | B, S and H_min parameters | Section 7 |
| LK-17 | No undetected unloading of the caller | Precondition for HL-E9's UnloadSeg |
| Runtime plan, prerequisite 3 | "Heap reset and launch-space lifecycle" | This draft is research input for that step only |
| Open: LQ-5/6/7/8/12/15, AL-4 | Startup and exit questions | Unchanged by this draft |

## 9. Citation register

◉ = page image inspected in this session. Every listed footer was checked.

| Printed page | PDF | Topic |
| --- | ---: | --- |
| I-4 | 14 | Book describes ROM version 105 in the 128K and 512K |
| I-94 | 104 | Register-saving conventions |
| I-95 | 105 | A0 and bit 8; stack-based preservation; A5 warning |
| I-106 | 116 | Resource-map overhead (Apple figure; not adopted) |
| I-114 | 124 | InitResources; RsrcZoneInit |
| I-115 | 125 | CloseResFile at termination |
| I-120 | 130 | ReleaseResource, DetachResource |
| I-440 | 450 | Desk accessories go away |
| I-446 | 456 | Desk-accessory storage; goodBye note |
| I-453 | 463 | Scrap in memory or on disk; read back at termination |
| I-454 ◉ | 464 | Scrap moved through the stack; Figure 1 |
| I-457/458 | 467/468 | InfoScrap, UnloadScrap, LoadScrap |
| I-484 | 494 | InitAllPacks already called |
| II-9 | 577 | Typical system heap sizes |
| II-10 | 578 | System versus application zone lifetime; 6K; Chain note; block properties |
| II-11 | 579 | New relocatable block defaults; movement only by Appendix B routines |
| II-14 | 582 | Purge effect; dangling copies (allocation order not adopted) |
| II-17 | 585 | Heap limit; 8K stack allotment; DefltStack, MinStack |
| II-18 | 586 | Limit restrains the heap only; 1K margin; stack sniffer |
| II-19 ◉ | 587 | Figure 9 |
| II-20 | 588 | System globals; parameters; alternate buffers |
| II-25 | 593 | Flag bits; InitApplZone usage note |
| II-26 | 594 | MaxApplZone/MoreMasters advice; purgeable-handle warning |
| II-27 | 595 | Result word and TST.W; interrupt warning; SYS and CLEAR |
| II-28 ◉ | 596 | InitApplZone; SetApplBase |
| II-29 | 597 | InitZone; GetApplLimit |
| II-30 ◉ | 598 | SetApplLimit; MaxApplZone |
| II-31 | 599 | MoreMasters |
| II-35 | 603 | ReallocHandle |
| II-40 | 608 | EmptyHandle; PurgeMem |
| II-41 | 609 | HLock, HUnlock, HPurge |
| II-42 ◉ | 610 | HPurge on a locked block; HNoPurge |
| II-51 | 619 | Memory Manager globals |
| II-55 | 623 | Segment size; loaded and unloaded state |
| II-57 | 625 | UnloadSeg advice; main segment; Chain and Launch; AppParmHandle |
| II-58 | 626 | GetAppParms |
| II-59 ◉ | 627 | UnloadSeg; ExitToShell; Chain |
| II-60 ◉ | 628 | Chain resource file; Launch; scrap note; LoadSeg |
| II-61/62 | 629/630 | Jump-table states; CODE 0 fields |
| II-120 | 688 | Startup information includes the initial system heap size |
| II-188/189 | 756/757 | dNeedGoodBye; goodBye |
| II-190 | 758 | dCtlStorage set to NIL |
| II-289 | 857 | 128K ATP code lost; vertical-retrace task |
| II-322 | 890 | 128K NBP code lost |
| II-358 | 926 | Resume procedure |
| II-364/365 | 932/933 | System errors 15, 25, 26, 28, 41 |
| III-19 | 1022 | Screen buffer addresses |
| III-21 | 1024 | Sound buffer addresses |
| III-211–213 | 1214–1216 | Appendix B |
| III-215–221 | 1218–1224 | Appendix C, alphabetical (III-217 ◉, III-219 ◉) |
| III-221–226 | 1224–1229 | Appendix C, numeric |
| III-227–231 | 1230–1234 | Appendix D globals (III-227–229 ◉) |

End of draft. Nothing here has been executed, adopted or assigned a stable ID.
