# CODE-only launch and Segment Loader — contract research draft, 2026-10-13

Research draft prepared by Claude at the owner's request. It is not a
specification, assigns no stable identifiers, changes no code and is not
committed. The implementation lead decides what to adopt. Temporary labels:
LQ-n for open questions and LK-n for proposed decisions.

It proposes the inputs for a future CODE-only application launch and Segment
Loader contract (runtime plan step 5), concentrating on application-loading
questions AL-2 to AL-5 and on the calling conventions a safe loader needs. It
builds on [application loading](application-loading.md), the
[callback/application lead review](callback-application-lead-review.md)
(FA-1 to FA-5, K-1 to K-7), [SPEC-0023](../specifications/SPEC-0023-bounded-memory-manager.md),
[SPEC-0024](../specifications/SPEC-0024-resource-fork-reader.md),
[SPEC-0026](../specifications/SPEC-0026-bounded-guest-calls.md) and
[SPEC-0027](../specifications/SPEC-0027-guest-patches.md). Every locator in
application-loading.md that this draft relies on was re-verified rather than
reused (section 9). The companion [test plan](launch-segment-test-plan.md)
describes cases only.

Checked repository state: `C:\Repos\ClasSICK-0.97` at HEAD
`190263b5b814b449b9b6edb2e5522d83cbca7721` (the reference evidence revision;
implementation revision `5c40c6d` is its parent).

- When this assignment started, the working tree had only six untracked
  research drafts: callback catalog ×2, QuickDraw ×2 and resource fork ×2.
- When these two files were added, HEAD was unchanged. The lead's uncommitted
  resource-fork reader work was in progress in the same tree (modified tracked
  files plus new untracked implementation, test-script and provenance files;
  the set grew while this draft was delivered). None of it was touched.
- Specification references are to HEAD. Of the uncommitted work, only the
  SPEC-0024 addition was read, to confirm nothing here contradicts it.

## Sources, identity checks and labels

| Source | Identity verified 2026-10-13 | Page mapping and check |
| --- | --- | --- |
| **SRC-0071**, *Inside Macintosh* I–III (1985), owner's PDF | 19,245,372 bytes; SHA-256 `b65fe8ef…1d97`; 1,284 pages; matches the repository record | I = PDF − 10, II = PDF − 568, III = PDF − 1003. Printed footers checked for every cited page (section 9). |
| **SRC-0068**, Promotional Edition (March 1985), local scan | 53,888,388 bytes; SHA-256 `92490207…b237`; 1,326 pages; matches | Chapter pages used: Segment Loader SL-n = PDF n + 776 (dated 8/24/84, "Second Draft (ROM 7)"); Memory Manager MM-n = PDF n + 714 (10/9/84); Structure of a Macintosh Application ST-n = PDF n + 1202 (2/8/84, "First Draft (ROM 7)"); "Programming in Assembly Language" page 18, cited PA-18 to avoid confusion with the AL-n questions, = PDF 116 (1/22/85); Desk Manager DS-16 = PDF 624 (8/22/84); System Error Handler EH-n = PDF n + 1142 (9/26/84). Printed headers checked (section 9). |

Labels:

- **[BOTH]** the 1985 book and a Promotional Edition chapter agree.
- **[DOC85]** only the 1985 book says it.
- **[DOCPE]** only a Promotional Edition chapter says it (its date is given).
- **[DIFF]** the sources disagree; all readings are kept.
- **[INF]** inferred from documented facts; the reasoning is stated.
- **[ENG]** ClasSICK proposal for lead review.
- **[OPEN]** undocumented or unresolved.

Neither source is evidence of January 1984 behavior. The Segment Loader chapter
is dated 8/24/84 and calls itself the second draft for ROM 7; the 1985 book
describes ROM version 105 and the May 2, 1984 System file (I-4). An earlier
chapter date does not establish what shipped.

No Apple or Microsoft code, ROM, System or Finder file, application, disk image,
extracted resource, jump table, disassembly, emulator source or excluded draft
(SRC-0070) was used. The manuals' sample instructions (I-92, I-93, I-96–97 and
PA-18) were read only for the prose around them; none is reproduced or used as a
contract. The manuals give sizes and roles for jump-table instructions, not
encodings; this draft does not supply encodings.

## 1. Findings in short

1. **CODE 0 is fully described as four 4-byte fields plus the jump table**
   [BOTH] (II-62; SL-13). The fields are byte counts: above-A5 size, below-A5
   size, jump-table length and jump-table offset from A5. Byte order is the
   68000's (most significant byte first, as SPEC-0024 already decodes resource
   files). Signedness is not documented (LQ-1).
2. **The A5 world is fully determined by BufPtr and the two CODE 0 sizes**
   **[INF]**:
   - A5 = BufPtr − above;
   - the jump table starts at A5 + offset;
   - CurStackBase = A5 − below.

   BufPtr is "address of end of jump table" (II-51, III-227) and the above-A5
   size runs from A5 "to upper end of application space" (II-62). The 10/9/84
   summary instead calls BufPtr the end of the application parameters (MM-59),
   contradicting its own figure (MM-16) (**[DIFF]**).
3. **AL-5 is an edition difference, not a gap** **[DIFF]**:
   - "Below A5" means application globals plus QuickDraw globals in 1985 (II-62)
     and application globals only on 8/24/84 (SL-13).
   - The offset of 32 holds "for all applications" in 1985 and "for most
     applications" on 8/24/84.
   - Both editions keep CurJTOffset as a variable (II-62; SL-13), and it is a
     word (II-64; SL-15) while the CODE 0 field is 4 bytes.
4. **AL-2 is not settled.** Both editions describe the unloaded entry's first
   word as the "offset of this routine from beginning of segment" (II-61
   Figure 2; SL-12 Figure 3). Both also call the 4-byte segment header "four
   bytes at the beginning of the segment".
   - The literal reading counts the header, so code offsets start at 4.
   - Neither text says so explicitly, and no eligible source rules out the
     other reading.

   This is the highest-risk choice for running real applications (LQ-2, LK-3).
5. **AL-3: LoadSeg is a continuation transfer, not an ordinary returning call.**
   - LoadSeg "changes the jump table entries ... and then invokes the routine
     that was called", by executing the last six bytes of the entry (II-60–61;
     SL-11–12).
   - The only information documented to reach it is the segment-number word on
     the stack and, by the stack-based trap convention, its return address
     (I-91–92).
   - **[INF]** That return address lies just past the entry's LoadSeg trap word,
     which identifies the entry. LoadSeg must consume 6 bytes (its return
     address and the segment word) and transfer to the entry's last six bytes,
     so the routine sees exactly the stack a direct call would have produced.
   - How Apple's LoadSeg finds the entry is not stated (LQ-3). The 8/24/84
     chapter places the segment number at 24(SP) "on entry" (SL-11, SL-15); the
     1985 book says only "stack" (II-60, II-63) (**[DIFF]**).
6. **AL-4 is mostly undocumented.**
   - Documented:
     - A5 at the globals/parameters boundary (I-95; PA-18);
     - supervisor mode (I-92);
     - the application heap reinitialized at each launch (II-25, II-28; MM-23);
     - the heap limit set to leave 8K for the stack (II-17; MM-13);
     - the desk scrap carried across (II-60; I-454);
     - the Finder information reachable through AppParmHandle (II-57).
   - Not documented:
     - other registers;
     - the initial A7 and stack contents;
     - whether globals are cleared;
     - what happens if the main program returns.

   Deterministic engineering choices are proposed in LK-6 to LK-8.
7. **The application parameters differ by edition** **[DIFF]**:
   - 1985 documents only the first long (the QuickDraw globals pointer) and
     reserves the rest "for use by the system" (II-20).
   - 8/24/84 also places a handle to the Finder information at A5 + 16 (SL-4
     Figure 1).
   - 2/8/84 refers to the "Finder information handle" in the application
     parameter area (ST-9).
8. **All six routines are Toolbox-format A-line words**, A9F0–A9F5 (III-215–220,
   III-226), but they use three calling shapes:
   - LoadSeg, UnloadSeg and GetAppParms are stack-based (SL-9 notes this is
     unusual for the Operating System);
   - Launch and Chain take A0 pointing at a 6-byte block;
   - ExitToShell, Launch and Chain do not return.

   None of these shapes is served by the current runtime (section 7).
9. **The documented failures are system errors, not result codes** [BOTH]:
   - ID 15: a segment could not be read (II-364; EH-12);
   - ID 26: CODE 0 could not be read, "usually indicates a nonexecutable file"
     (II-364/366; EH-12/14);
   - ID 25: out of memory;
   - ID 28: stack/heap collision.

   Every other refusal in this draft is a ClasSICK choice (section 8).

## 2. Verified formats and calling conventions

### 2.1 'CODE' 0 [BOTH unless marked]

| Bytes | Field | Documented meaning | Source |
| --- | --- | --- | --- |
| 0–3 | above-A5 size | Bytes from the location A5 points to up to the upper end of application space | II-62; SL-13 |
| 4–7 | below-A5 size | **[DIFF]** 1985: application globals plus QuickDraw globals. 8/24/84: application globals. | II-62; SL-13 |
| 8–11 | jump-table length | Length in bytes | II-62; SL-13 |
| 12–15 | jump-table offset | From the location A5 points to; stored in CurJTOffset (a word) | II-62, II-64; SL-13, SL-15 |
| 16… | jump table | n bytes; read into memory at launch | II-61–62; SL-12–13 |

Further facts and inferences:

- 'CODE' 0 is "a special segment created by the Linker for every executable
  file" (II-61; SL-12). It has no segment header.
- **[DIFF]** 1985: "For all applications" the offset is 32 and above-A5 is 32
  plus the table length (II-62). 8/24/84: "For most applications" (SL-13).
- **[INF]** Widths are documented; units are bytes. Byte order is the 68000's
  (most significant byte first), an ISA fact rather than an OS convention. This
  draft relies on SPEC-0024's existing decoding rule for it and did not
  re-check a Motorola page (SRC-0069). Signedness is not documented (LQ-1).
- **[INF]** Addresses derived from the fields must be even: a word or long
  reference to an odd address is an address error (system error 2, II-364),
  and instructions always fall on word boundaries (I-87).
- **[INF]** The table length is a multiple of 8, because every entry is
  8 bytes (II-61). It is at least 8, because the Segment Loader executes the
  first entry (II-62).
- **[INF]** An offset below 32 would overlap the 32 bytes of application
  parameters starting at A5 (II-20; SL-4). For the table to end at BufPtr,
  above-A5 ≥ offset + length.

### 2.2 Segment header ('CODE' n, n ≥ 1) [BOTH]

| Bytes | Field | Meaning | Source |
| --- | --- | --- | --- |
| 0–1 | first-entry offset | "Offset of the first routine's entry from the beginning of the jump table" | II-61; SL-12 |
| 2–3 | entry count | "Number of entries for this segment" | II-61; SL-12 |
| 4… | code | Segment contents | II-61 (by position) |

Further facts and inferences:

- A segment's entries are stored contiguously (II-61; SL-11), so its range is
  [offset, offset + 8·count) within the table **[INF]**.
- A segment is at most 32K bytes, "the maximum size of a single segment"
  (II-55; SL-3).
- 'CODE' is the resource type and the segment number is used as the resource ID.
  The main segment is 'CODE' 1 (II-55, II-60, II-62).
- **[INF]** A segment must be at least 4 bytes, since its header is "four bytes
  at the beginning".

### 2.3 Jump-table entries (8 bytes) [BOTH]

| State | Bytes 0–1 | Bytes 2–5 | Bytes 6–7 |
| --- | --- | --- | --- |
| Unloaded | Routine offset "from beginning of segment" | Instruction that moves the segment number onto the stack for LoadSeg (4 bytes) | LoadSeg trap (2 bytes) |
| Loaded | Segment number | Instruction that jumps to the address of this routine (6 bytes, bytes 2–7) | (part of the jump) |

Source: II-61 Figure 2; SL-12 Figure 3 (both checked as page images).

- Callers always execute the last six bytes. In the unloaded state they call
  LoadSeg; in the loaded state they jump to the routine (II-61; SL-12).
- The unloaded form is written by the Linker into 'CODE' 0 (II-61). The loaded
  form is written by the Segment Loader, so its 6-byte jump is ClasSICK's own
  choice **[INF]**. SPEC-0026 already supplies a 6-byte absolute-long JMP.
- **[INF]** The loaded form keeps the segment number, so UnloadSeg can find a
  loaded entry's segment without parsing an instruction.
- **[INF]** Restoring the unloaded form needs the routine offset, which the
  loaded form does not hold. It can be recomputed from the segment's current
  address, or restored from a retained copy of the original entry (LK-5).
- The jump table's first entry starts the application (II-62); see 3.1.

### 2.4 The A5 world and its globals

Documented layout, high to low (II-19 Figure 9; II-20; MM-16 Figure 9):

- jump table, ending at BufPtr;
- 32 bytes of application parameters starting at A5 (= CurrentA5);
- application globals;
- QuickDraw globals (206 bytes in 1985; **[DIFF]** 40 in the 10/9/84 figure);
- CurStackBase;
- the stack, growing down;
- ApplLimit and HeapEnd;
- the application heap from ApplZone.

| Global | Address | Meaning (1985) | Source |
| --- | --- | --- | --- |
| BufPtr | $10C | Address of end of jump table. **[DIFF]** 10/9/84: "pointer to end of application parameters" (MM-59), contradicting MM-16 | III-227; II-51 |
| CurrentA5 | $904 | Boundary between application globals and parameters; "the correct setting of A5 is always available" here (I-95) | III-227; I-95 |
| CurStackBase | $908 | Base of stack; start of application globals | III-227; MM-59 |
| CurJTOffset | $934 | Offset to jump table from A5 (word) | III-227; II-64; SL-15 |
| CurPageOption | $936 | Buffer configuration passed to Chain or Launch (word) | III-227; II-60 |
| CurApName | $910 | Application name: length byte plus up to 31 characters (32 bytes) | III-227; II-64; SL-15 |
| CurApRefNum | $900 | Application's resource file reference number (word) | III-227; II-64; SL-15 |
| AppParmHandle | $AEC | Handle to the Finder information | III-227; II-57; SL-15 |
| FinderName | $2E0 | Name launched by ExitToShell (length byte plus up to 15 characters) | III-228; II-59, II-64 |
| ApplLimit | $130 | Application heap limit; at each start it allows 8K for the stack | III-227; II-17; MM-13 |
| DefltStack, MinStack | $322, $31E | Default and minimum stack allotments | III-228/229; II-17 |

Derived arithmetic, all **[INF]** from II-19–20, II-51, II-62 and III-227:

| Quantity | Formula |
| --- | --- |
| A5 | BufPtr − above |
| Jump table | [A5 + offset, A5 + offset + length), ending at BufPtr when above = offset + length |
| Entry k's executable part | A5 + offset + 8k + 2 |
| Application parameters | [A5, A5 + 32) |
| Globals, both kinds | [CurStackBase, A5) with CurStackBase = A5 − below |
| Initial ApplLimit | CurStackBase − DefltStack (8K by default; II-17) |
| Space left for the heap | ApplLimit − ApplZone, subject to the 1K margin (II-18) |

Worked example with invented values: BufPtr $01A000, above 56, below 256,
length 24, offset 32.

- A5 = $019FC8.
- The table occupies [$019FE8, $01A000).
- The entries' executable parts are at $019FEA, $019FF2 and $019FFA.
- CurStackBase = $019EC8.
- The initial ApplLimit is $017EC8.

### 2.5 Application parameters and Finder information

- **[BOTH]** At launch A5 points at the boundary between the globals and the
  32 bytes of application parameters (I-95; PA-18; SL-4; II-20). "Certain parts
  of the system (notably QuickDraw and the File Manager) rely on finding A5 set
  up properly" (PA-18).
- **[DOC85]** The first parameter is the QuickDraw globals pointer. It is
  stored by InitGraf (I-163; II-20); the rest are "reserved for use by the
  system" (II-20).
- **[DOCPE]** 8/24/84 places a handle to the Finder information at A5 + 16
  (SL-4 Figure 1), and 2/8/84 calls it the "Finder information handle" in that
  area (ST-9). **[DOC85]** places the handle in AppParmHandle (II-57).
- **Finder information** [BOTH] (II-55–56 Figure 1; SL-5; ST-9). In order:
  - message word: 0 = open, 1 = print;
  - count word;
  - for each document: volume reference number (word), file type (long),
    version (byte), an unused byte, name length (byte) and name characters.
- 1985: "File names are padded to an even number of bytes if necessary"
  (II-56). ST-9 states the rule exactly: an extra byte follows a name of even
  length, so that the next entry begins on a word boundary.
- **[DOCPE]** Documents appear in desktop icon order, left to right and top to
  bottom, without volume prefixes (ST-9).
- **[BOTH]** An application marks a processed document by setting its file
  type to 0 (II-57; SL-6; ST-9).
- CountAppFiles, GetAppFiles and ClrAppFiles are "[Not in ROM]" (II-57–58;
  SL-7). They are linked into the application, so the system only has to supply
  a correct Finder information block **[INF]**.

### 2.6 Routines

Common rules [DOC85]:

- Every trap word is Toolbox format, bit 11 set (I-89; III-215). Trap numbers
  are $1F0–$1F5 by III-215's rule **[INF]**.
- Stack-based traps preserve only A2–A6 and D3–D7 (I-95). I-94's general rule
  is the same: every routine preserves all registers except A0, A1, D0–D2 and
  A7.
- The callee removes its own parameters (I-91).
- On entry, the return address is at (SP) and the last parameter at 4(SP)
  (I-91–92 Figure 4).
- Appendix B routines may move or purge memory and "may not be called from
  within an interrupt" (III-211).

| Routine | Trap (III-226 numeric; alphabetical page) | Parameters and locations | Results and documented errors | Stack and registers | Return or transfer | Memory, globals and lifecycle | Edition notes |
| --- | --- | --- | --- | --- | --- | --- | --- |
| **LoadSeg** | A9F0 (III-218) | Segment number, word, on the stack (II-60, II-63). Assembly only (II-57). | No result. A failed read of a segment is system error 15 (II-364; EH-12). | **[INF]** On entry: return address (after the entry's trap word) at (SP), segment number at 4(SP), the original caller's return address at 6(SP). LoadSeg must remove 6 bytes. Register effects at transfer are undocumented (LQ-4). | **Continuation**: "invokes the routine that was called" by the entry's last six bytes (II-60–61). It does not return after the trap. | Reads 'CODE' n through the Resource Manager if absent and locks it, making it nonrelocatable and nonpurgeable (II-55, II-60). Converts **all** the segment's entries to loaded. Appendix B (III-212). | **[DIFF]** 8/24/84: "24(SP): segment number (integer)" (SL-11, SL-15). |
| **UnloadSeg** | A9F1 (III-220) | routineAddr: Ptr, "address of any externally referenced routine in the segment" (II-59). On entry 4(SP) (SL-9). | No result; no documented error. | Callee pops 4 bytes **[INF]** (I-91). | Returns. | Restores the segment's entries to unloaded and makes it relocatable and purgeable; it stays in memory until space is needed (II-59, II-61). Appendix B (III-213). [DOC85] "will work only if called from outside the segment" (II-59). [BOTH] "A segment should never unload the segment that called it", because of the return addresses on the stack (II-57; SL-7). | 8/24/84 lacks the "outside the segment" note |
| **Launch** | A9F2 (III-218) | A0 → block: (A0) pointer to the file name (length byte first); 4(A0) buffer-configuration word: 0 main buffers, positive alternate sound, negative alternate sound and screen (II-59–60; SL-9–10) | None. A failed CODE 0 read is system error 26 (II-364). | Register-addressed block, although the trap is Toolbox format | Starts the application; does not return **[INF]** | Like Chain, but frees the application heap and restores its original size (II-60). Preserves the desk-scrap handle (II-60; I-454). Called by the Finder (II-57). Sets CurPageOption (II-60, II-64). Appendix B (III-212). | — |
| **Chain** | A9F3 (III-215) | Same block as Launch (II-59; SL-9) | As Launch | As Launch | Does not return **[INF]** | Leaves the application heap alone (II-59). Closes the previous application's resource file and opens the new one (II-60; SL-10). [DOC85] Use DetachResource for resources to keep. Appendix B (III-211). | — |
| **ExitToShell** | A9F4 (III-216) | None (II-59; SL-9, SL-11) | None documented. ID 41 reports a missing Finder (II-365). | — | Does not return **[INF]** | Releases the entire application heap and launches FinderName (II-59). 8/24/84: "starting up the Finder with the Launch procedure" (SL-11). Appendix B (III-211). | Wording only |
| **GetAppParms** | A9F5 (III-216) | VAR apName, VAR apRefNum: INTEGER, VAR apParam: Handle: three 4-byte addresses pushed in that order (II-58; I-91). **[DIFF]** apName is Str255 (1985) or STRING[31] (8/24/84, SL-9). | Writes CurApName, CurApRefNum and AppParmHandle (II-58). No error. | Callee pops 12 bytes; apParam's address at 4(SP) **[INF]** | Returns | Not in Appendix B. Equivalent globals are readable directly (II-58). | apName buffer size differs; the name itself is at most 32 bytes (II-64) **[INF]** |

**[INF]** LoadSeg's stack walk. Let the caller's A7 be S before it calls entry
k's executable part.

1. The call leaves return address R at S − 4.
2. The entry pushes the segment word, leaving A7 = S − 6.
3. The trap leaves LoadSeg's own return address, entry + 8, at S − 10 (I-91;
   the dispatcher removes the status word).
4. LoadSeg derives the entry base as that return address minus 8.
5. It removes the 6 bytes, so A7 = S − 4 with R on top.
6. It transfers to entry + 2, which now jumps to the routine.

The routine therefore runs exactly as if called directly, with the caller's
parameters still above R. This assumes the caller reached the entry with a
subroutine call; SPEC-0026 provides the necessary JSR forms.

## 3. State transitions

### 3.1 Launch (CODE-only)

Documented steps are marked; the order of undocumented steps is **[ENG]**.

1. Choose the buffer configuration and so BufPtr; record CurPageOption (II-60).
2. Open the application's resource file and record CurApRefNum and CurApName
   (II-58, II-60). [ENG] Under SPEC-0024 this means an in-memory resource fork
   supplied by the host.
3. Read 'CODE' 0. If it is absent or unreadable, that is system error 26
   (II-364).
4. Validate the CODE 0 arithmetic and space (section 8) before any change
   [ENG].
5. Reinitialize the application heap, keeping the desk scrap (II-25, II-28,
   II-60; I-454). Set ApplLimit to leave the default stack allotment (II-17).
6. Set A5 and CurrentA5 = BufPtr − above, CurJTOffset = the offset, and
   CurStackBase = A5 − below (II-19–20, II-62) **[INF]**. Copy the jump table to
   A5 + offset (II-61).
7. Build the Finder information and set AppParmHandle (II-57). [ENG] Also store
   it at A5 + 16 (LK-7).
8. Establish the entry register and stack state (LK-6).
9. Execute the first jump-table entry. It loads 'CODE' 1 and starts the
   application (II-62).

### 3.2 Entry states

```
            (launch copies CODE 0)
                    |
                    v
   UNLOADED --- LoadSeg(n), all entries of n ---> LOADED
      ^                                              |
      +--- UnloadSeg(any routine of n), all entries -+
            (never for the main segment, LK-9)
```

A purged segment is reloaded on the next call (II-59). SPEC-0023 has no
purging yet, so "purgeable" can only be recorded as a flag (LK-10).

### 3.3 LoadSeg (from an unloaded entry)

Order is **[ENG]**; effects are documented or **[INF]** as cited in 2.6.

1. **Validate before any change** (section 8):
   - the entry is identified from the return address;
   - the 'CODE' n named by the stacked segment word exists and its header is
     sane;
   - the called entry lies inside the header's range, and every entry in that
     range is unloaded according to the loader's state table (LK-4);
   - every routine offset to be written resolves inside the segment;
   - the handle can be allocated and locked.
2. **Commit:** the segment is resident and locked, and all of its entries are
   rewritten to the loaded state. Then remove 6 bytes from the stack.
3. **Transfer** to entry + 2. From here on the guest is executing the
   application's routine.

### 3.4 UnloadSeg

1. Resolve routineAddr to a segment. An address inside a loaded jump-table
   entry gives the segment from bytes 0–1. A code address inside a resident
   segment gives that segment. An unloaded entry or an unknown address means
   nothing to do.
2. Refuse when the caller executes inside that segment (II-59). **[INF]** The
   caller is identified by UnloadSeg's own return address. The main segment is
   a no-op (LK-9). Unloading the segment that called the caller is not detected
   (LK-17).
3. Restore all of the segment's entries, unlock it and mark it purgeable.
   Return.

### 3.5 Exit

- **ExitToShell:** release the application heap and launch FinderName (II-59).
  ClasSICK has no Finder yet. [ENG] End the guest session with an exit status
  and return control to the host shell (LK-8).
- **Return from main:** undocumented. [ENG] Return through an owned exit veneer
  to the same exit (LK-6, LK-8).
- **Launch** and **Chain** are deferred for guest callers in the first profile
  (LK-11).

## 4. Edition disagreements

| Item | 1985 (SRC-0071) | Promotional Edition (SRC-0068) | Source |
| --- | --- | --- | --- |
| Below-A5 size | Application globals plus QuickDraw globals | Application globals (SL, 8/24/84) | II-62; SL-13 |
| Offset 32 and above = 32 + length | "For all applications" | "For most applications" | II-62; SL-13 |
| First-entry execution at launch | Stated | Not stated | II-62; SL-12–13 |
| LoadSeg's argument | "stack: segment number (word)" | "24(SP): segment number (integer)" | II-60, II-63; SL-11, SL-15 |
| Application parameters | First long is the QuickDraw globals pointer; rest reserved | A5+0 reserved for QuickDraw; A5+16 Finder information handle | II-20; SL-4; ST-9 |
| BufPtr meaning | End of jump table | "End of application parameters" (MM-59, 10/9/84) but figure shows end of jump table (MM-16) | II-51, III-227; MM-59, MM-16 |
| QuickDraw globals size in the memory figure | 206 | 40 (MM-16, 10/9/84) | II-19; MM-16 |
| GetAppParms apName | Str255 | STRING[31] | II-58; SL-9 |
| UnloadSeg only from outside the segment | Stated | Not stated | II-59; SL-8–9 |
| Why a segment must not unload its caller | Return addresses "would refer to code that may be moved or purged" | "would refer to code no longer in memory" | II-57; SL-7 |
| Calling LoadSeg yourself | "there isn't any need for you to call it yourself" | "Normally you'll never need to call LoadSeg" | II-60; SL-11 |
| Chain and DetachResource | Advised | Not mentioned | II-60; SL-10 |
| ExitToShell | Launches FinderName | Starts the Finder "with the Launch procedure" | II-59; SL-11 |
| Error 26 text | "'CODE' resource 0" | "segment" | II-364; EH-12 |
| Main segment naming | — | Blank (eight spaces); Pascal intrinsics must be in it | SL-4 |
| Desk accessories | — | "You can't segment the code of a desk accessory" | DS-16 |

## 5. Open questions

| ID | Question | Notes |
| --- | --- | --- |
| LQ-1 (part of AL-5) | Signedness and upper limits of the four CODE 0 fields; whether an offset other than 32 occurs | CurJTOffset is a word, so an offset must fit in 16 bits. Other values are allowed by "for most applications" (8/24/84) and excluded by "for all" (1985). |
| LQ-2 (AL-2) | Whether an unloaded entry's routine offset counts the 4-byte header | Literal reading: counts it. Settle only by eligible documentation or an approved observation (probe LO-1 in the test plan). |
| LQ-3 (AL-3) | How LoadSeg identifies the called entry, and what 8/24/84's 24(SP) reflects | The return-address derivation is the only documented path. 24(SP) suggests 20 bytes above the return address inside LoadSeg; it is not guest-visible except to a patch. |
| LQ-4 | Register state when LoadSeg transfers to the routine | Stack-based traps preserve only A2–A6 and D3–D7 (I-95), so callers cannot rely on others. I-95 also says a routine "called as the result of a Toolbox or Operating System call" should rely on no register except A5; whether that covers a routine reached through LoadSeg is not stated. Whether LoadSeg preserves more is unknown. |
| LQ-5 (AL-4) | Initial A7, stack contents, D0–D7, A0–A4, A6, condition codes and interrupt mask at the first instruction | Only A5 and supervisor mode are documented |
| LQ-6 (AL-4) | Whether application globals and the parameter area are cleared at launch | — |
| LQ-7 | What a main program that returns does | Undocumented |
| LQ-8 | Exact BufPtr for each buffer configuration, and how CurPageOption moves it | The figures give buffer sizes; positions are machine-specific |
| LQ-9 | UnloadSeg's behavior for the main segment, for an address of an unloaded entry, and when called from inside the segment | II-59 only says it works from outside |
| LQ-10 | Whether routineAddr for UnloadSeg is normally a jump-table address or a code address | "Address of any externally referenced routine" admits both |
| LQ-11 | Whether segments above 32K occur, and what happens | Routine offsets are 2 bytes |
| LQ-12 | Launch and Chain failure behavior for a missing or nonexecutable file, beyond system error 26 | — |
| LQ-13 (AL-7) | Which of these behaviors January 1984 programs and the original Finder depend on | Needs owner-approved observation |
| LQ-14 | What LoadSeg does when called directly rather than through an unloaded entry | Both editions discourage it (II-60; SL-11) without forbidding it; with no entry there is no "routine that was called" to invoke |
| LQ-15 | What happens when an application unloads the segment that called it | Both editions warn against it (II-57; SL-7). With no purging (LK-10) the code stays put until a compaction moves it. |

## 6. Proposed engineering decisions (for lead review)

| ID | Decision | Recommendation |
| --- | --- | --- |
| LK-1 | CODE 0 decoding | Four big-endian unsigned 32-bit values. Refuse any value whose use overflows checked 32-bit arithmetic or leaves the 24-bit strict address space (SPEC-0026). |
| LK-2 | CODE 0 acceptance (respects FA-3) | **Require:** length a nonzero multiple of 8; an even offset from 32 to $7FFE, so it fits CurJTOffset's word whether that word is read as signed or unsigned (LQ-1); above ≥ offset + length; below and above even; CODE 0 at least 16 + length bytes. **Do not:** add a separate QuickDraw reservation or refuse a small below size, including 0; InitGraf checks its own span later. **Warn** when above ≠ 32 + length, when offset ≠ 32, or when CODE 0 has bytes after the table (they are ignored). |
| LK-3 | Routine-offset base (AL-2) | One profile constant, defaulting to the literal reading (offset from the first byte of the resource, so code offsets are at least 4), and flagged as unverified parity. Changing it must be a data change only. Do not claim compatibility for multi-segment applications until probe LO-1 or an eligible source settles it. |
| LK-4 | LoadSeg mechanics | Identify the entry from the return address minus 8. Require it inside the jump table and 8-byte aligned. Require the stacked segment word n to name a 'CODE' n whose header range contains the entry, and every entry in that range to be unloaded according to a loader-owned state table (not by decoding instructions). Preflight everything before writing. Consume exactly 6 bytes and transfer to entry + 2. A direct call (a return address outside the table) is refused with a diagnostic. |
| LK-5 | Restoring unloaded entries | Keep a loader-owned copy of the original CODE 0 jump table and restore entries byte for byte. Charge the copy to the RAM budget, at most the table length. |
| LK-6 | Entry state (AL-4) | A5 = CurrentA5. A7 = CurStackBase − 4, holding the logical address of an owned exit veneer. D0–D7 and A0–A4, A6 zero. SR $2000: supervisor, interrupt level 0, flags clear. PC = first entry + 2. All [ENG]; LQ-5 stays open. |
| LK-7 | Application parameters | Clear the 32 bytes, then store the Finder information handle at A5 + 16 as well as in AppParmHandle. This satisfies the 8/24/84 reading and stays within 1985's "reserved for the system". |
| LK-8 | Globals and exit | Zero-fill [CurStackBase, A5) at launch (LQ-6). ExitToShell and a return through the exit veneer end the session with a reported status. Release the application zone and leave nothing resident. |
| LK-9 | Main segment | Never unload 'CODE' 1. UnloadSeg on it is a no-op with a diagnostic (II-57). |
| LK-10 | Purging | Until SPEC-0023 gains purging, UnloadSeg unlocks and sets the purgeable flag. LoadSeg relocks the existing handle, recomputing addresses because the block may have moved. |
| LK-11 | First profile scope | Launch by the host only. Guest Launch and Chain are refused with a diagnostic. GetAppParms, LoadSeg, UnloadSeg and ExitToShell are supported. |
| LK-12 | Register preservation by LoadSeg | Preserve D0–D7 and A0–A6 across the transfer, a superset of I-94–95's guarantee, so register-passing callers keep working. The condition codes are also preserved. |
| LK-13 | Segment size | Accept a segment above 32K with a warning when every routine offset and the header range resolve inside it, matching SPEC-0024 L-7 |
| LK-14 | Interrupt context | LoadSeg, UnloadSeg and the lifecycle traps refuse at interrupt level (III-211), before any change. "Interrupt level" means while ClasSICK is running a guest interrupt or completion routine, which the runtime knows; it is not inferred from the SR mask. |
| LK-15 | Launch-space parameters | The profile names three constants: the BufPtr for each buffer configuration it supports, the default stack allotment (8K, II-17) and a minimum application-zone size H_min. Launch requires ApplLimit = CurStackBase − stack allotment to be at least ApplZone + H_min. Values are the lead's choice; the test plan uses them symbolically. |
| LK-16 | Direct LoadSeg (LQ-14) | Refuse in the first profile (LK-4). The alternative of loading the segment, converting its entries, removing the 2-byte argument and returning would be a ClasSICK invention; adopt it only if a needed application shows the pattern through approved observation. |
| LK-17 | Unloading the caller's segment (LQ-15) | Not detected: ClasSICK does not scan the stack for return addresses. The application error is documented, not guarded. UnloadSeg still completes normally. |
| LK-18 | GetAppParms writes | Write exactly 1 + length bytes of the name, the apRefNum word and the apParam long; nothing else in the caller's buffers changes. This is the narrowest behavior consistent with both apName declarations (II-58; SL-9). |
| LK-19 | Auto-pop bit (I-89) | Honor it for UnloadSeg and GetAppParms as documented: after the routine, discard the trap's return address and return to the calling program. LoadSeg with the bit set is refused like a direct call (LK-16). ExitToShell does not return, so the bit has no effect. |
| LK-20 | First entry | The first jump-table entry must load 'CODE' 1 (II-62). If the first LoadSeg names another segment, refuse with closest ID 26 before loading anything. |

## 7. Dependencies on current and future contracts

| Need | Current state | Required |
| --- | --- | --- |
| Find 'CODE' 0 and 'CODE' n in the application's fork | SPEC-0024 reader (contract at HEAD; implementation in progress, uncommitted) | Loader adapter from reader spans to guest memory; no Resource Manager search chain |
| Segment handles, locking, heap limit | SPEC-0023: handles, HLock/HUnlock and an ApplLimit global; fixed zones; no purge, InitApplZone or heap reset | Heap-reset contract with scrap preservation (I-454); purgeable flag; setting ApplLimit at launch |
| Toolbox-format A-line dispatch with stack parameters | SPEC-0020 returns UNSUPPORTED_FORMAT for Toolbox words; SPEC-0025 and SPEC-0027 cover selected OS register traps | Stack marshalling with callee cleanup (I-91), the auto-pop bit (I-89; LK-19), plus two new completion kinds: **continuation** (LoadSeg) and **no return** (ExitToShell, Launch, Chain) |
| Calls through the jump table | SPEC-0026: JSR/JMP including d16(An) and absolute long, strict even 24-bit targets | Verify that the 4-byte unloaded-entry instruction the CPU meets is supported. For the test fixtures the natural choice is MOVE.W immediate to −(A7) (application-loading.md), whose A7 case application-loading.md asked to verify against SPEC-0022. |
| Running the application | SPEC-0026 is a bounded call that must return to a sentinel by RTS | A **session** execution mode: unbounded by return, bounded by budget, ended by the exit veneer or ExitToShell |
| Failures 15, 25, 26, 28 | No System Error Handler contract | A reported-error path standing in for SysError until a real alert exists |
| Finder information, CurApName, CurApRefNum | None | Builder from host-supplied document list (empty in the first profile) |
| InitGraf span check (FA-3) | Planned | Unchanged; the loader adds no QuickDraw reservation |
| Patching LoadSeg or UnloadSeg | SPEC-0027 admits only OS memory signatures | Later; LoadSeg's continuation shape is not a returning signature |

## 8. Failure boundaries

**Documented Macintosh failures** (system errors, which do not return):

| ID | Meaning | Source |
| --- | --- | --- |
| 15 | GetResource of a segment failed | II-364; EH-12 |
| 25 | Cannot allocate the requested block / "Out of memory!" | II-364; EH-12 |
| 26 | GetResource of 'CODE' 0 failed; usually a nonexecutable file | II-364, II-366; EH-12, EH-14 |
| 28 | Stack expanded into the heap (stack sniffer) | II-365, II-18 |
| 41 | The file named "Finder" can't be found | II-365 |

**Proposed ClasSICK refusals** (reported, with the closest documented ID where
one applies):

| Phase | Refusal | Closest ID |
| --- | --- | --- |
| Launch | No CODE 0 or CODE 0 shorter than 16 + length | 26 |
| Launch | Table length 0, not a multiple of 8, or beyond the resource | 26 |
| Launch | Offset below 32, odd or above $7FFE; above < offset + length; odd sizes | 26 |
| Launch | Arithmetic overflow or a result outside the 24-bit space | 26 |
| Launch | ApplLimit would fall below ApplZone + H_min (LK-15) | 25 |
| First LoadSeg | The first entry names a segment other than 1 (LK-20) | 26 |
| LoadSeg | Missing 'CODE' n, or shorter than 4 bytes | 15 |
| LoadSeg | Header range not 8-aligned or beyond the table; called entry outside it; routine offset odd, outside the segment, or inside the header (LK-3) | 15 |
| LoadSeg | Segment number 0 or negative; the named segment's header range does not contain the entry; an entry in that range is already loaded (LK-4) | 15 |
| LoadSeg | Return address not inside the jump table (direct call, LK-16) | ClasSICK only |
| LoadSeg | Allocation or locking fails | 15 |
| UnloadSeg | Called from inside the target segment | ClasSICK only (II-59) |
| Any | Interrupt context (LK-14) | ClasSICK only (III-211) |

**Consequences [ENG].**

- A launch refusal starts no session.
- A LoadSeg refusal ends the session with a reported error carrying the closest
  ID, as a system error would not return.
- An UnloadSeg refusal, and UnloadSeg on the main segment (LK-9), changes
  nothing, records a diagnostic and returns normally with the 4-byte argument
  removed.
- A call at interrupt level ends the session before any change.

**Where validation ends.**

- **Launch:** every refusal happens before the heap is reset (step 4 before
  step 5 in 3.1). The previous session's state, if any, is untouched.
- **After the heap reset:**
  - Copying the jump table and writing the globals are infallible after
    preflight.
  - A failure in building the Finder information, which needs an allocation,
    must leave a defined state. [ENG] Report it and end the session; no
    rollback to the previous application.
- **LoadSeg:** header and offset checks run on the reader's span before any
  guest allocation. An allocation or locking failure leaves no new handle.
  Every refusal happens before any entry is rewritten. After the commit, a
  later fault inside the routine keeps the segment loaded and the entries
  converted. These retained effects follow SPEC-0026 and SPEC-0027's
  rule; no rollback is promised.
- **UnloadSeg:** validation happens before any change, and the commit cannot
  fail.

## 9. Citation verification

Text came from poppler `pdftotext -layout` 24.02.0 of both verified PDFs.

- Every cited page's printed number was matched against its PDF page using the
  mappings in the source table: the 1985 footer and the Promotional Edition
  running header with its chapter date footer.
- Checked as page images:
  - II-61 (Figure 2; segment header table);
  - II-62 (CODE 0 table and "for all applications" note);
  - III-211–213 (Appendix B entries);
  - III-226 (numeric trap table A9F0–A9F5);
  - SL-4 (Figure 1, application parameters);
  - SL-11 (LoadSeg 24(SP));
  - MM-16 (Figure 9);
  - MM-59 (BufPtr wording);
  - PA-18 in an earlier session, because its OCR header is unreliable
    (rechecked this session: printed header "18 Programming in Assembly
    Language", footer 1/22/85).
- Re-verified from application-loading.md: II-19–20, II-55–64, II-28,
  III-215–220 and III-227–229, plus the SL page mapping (n + 776).
  application-loading.md's statement that LoadSeg's argument is "a word on the
  stack" holds for 1985 only; the 8/24/84 chapter says 24(SP).
- Re-read in extracted text during final review: I-87 (word boundaries),
  I-89 (Toolbox trap word, auto-pop bit), I-91 (the dispatcher removes the
  status word), I-92 (supervisor mode, one stack), I-94–95 (register saving,
  the A5 warning and the register note), II-17–18 (8K stack allotment, 1K
  margin), II-55 (32K), II-56 (Finder information figure and padding),
  II-57 (main segment note and warning), II-59 (UnloadSeg note), II-60
  (LoadSeg), II-61 (contiguity, segment header, 'CODE' 0 as a special
  segment), II-62 (first entry), II-364–365 (IDs 2, 15, 25, 26, 28, 41),
  SL-3, SL-7, SL-8, SL-9, SL-11, SL-12 and ST-9.
- Global addresses were cross-checked against the repository's
  [low-memory map](system1-low-memory.md).
- The worked arithmetic in 2.4 and the stack walk in 2.6 were recomputed by
  hand.
