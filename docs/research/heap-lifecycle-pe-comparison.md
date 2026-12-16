# Heap lifecycle — Promotional Edition comparison, 2026-10-13

This untracked research supplement goes with
[heap-lifecycle-draft.md](heap-lifecycle-draft.md) and
[heap-lifecycle-test-plan.md](heap-lifecycle-test-plan.md). It checks the
draft's attributed statements and its HL-Q18 list against the published March
1985 Promotional Edition (SRC-0068). It also records the further edition
differences found along the way.

The two earlier files are unchanged:

| File | Bytes | SHA-256 |
| --- | ---: | --- |
| heap-lifecycle-draft.md | 65,282 | `79ca5051b7c447a91a083323733a8fbebf14374cc1dcbdc80c27adb7d8f76cb4` |
| heap-lifecycle-test-plan.md | 24,272 | `5876485eb35cf95a55fd65e7dd1f7c6d0d70e57eab8b7b4d416046fec500481d` |

Where this file and the draft differ, this file records the verified edition
comparison. The draft's labels (HL-I, HL-D, HL-Q, HL-E, HT) continue here. They
are still local to the draft and are not stable IDs. This is research only:
nothing was executed, and no fixture, code or identifier was created.

Checkout: HEAD `bf978462a2baf1919adee0e45b393f4eda83b114`.

## 1. Results in short

1. **All eight attributed items (HL-D1 to HL-D8) are confirmed** against the
   published Promotional Edition. HL-D1 also turns up a second difference: 46K
   rather than 48K on a 512K.
2. **Of the eight HL-Q18 comparisons, five match and three differ.**
   - **Match:**
     - SetApplBase's ignore rule;
     - Launch's desk-scrap note;
     - RsrcZoneInit's NIL replacement;
     - the dCtlStorage and goodBye text;
     - the scrap move through the stack, including its figure.
   - **Differ:**
     - SetApplLimit lists **only noErr** in the Promotional Edition; memFullErr
       appears only in 1985.
     - The Promotional Edition has **no HPurge-on-locked-block note**.
     - InitApplZone's wording and extra facts differ: 6K initial size, 1K
       growth, 64 master pointers.
3. **New differences relevant to lifecycle (HL-D9 to HL-D20):**
   - BufPtr's described meaning;
   - Figure 9's QuickDraw-globals size, missing ApplLimit marker, addresses and
     system-heap sizes;
   - a system heap "initialized to a fixed size";
   - DefltStack and MinStack loaded at system startup from 8K and 1K
     constants;
   - no main-segment note;
   - a narrower list of routines that move memory and no Appendix B;
   - the System Error Handler's wording and IDs;
   - no FinderName.
4. **Inconsistencies inside the Promotional Edition (HL-I7 to HL-I9):**
   - 64 master pointers in the prose versus a constant of 32;
   - a 16.5K system heap in the prose versus a 16K constant;
   - BufPtr's text versus its own figure.
5. **Effect on the draft:**
   - HL-Q2 and HL-Q15 are partly informed.
   - HL-Q9 becomes an edition difference.
   - HL-Q18 is closed for the listed items.
   - HL-Q3, HL-Q4, HL-Q14 and HL-Q19 remain open **in both editions**.

   Two proposals now rest on 1985-only text:
   - HL-E8's memFullErr;
   - HL-E9's HPurge-on-locked behavior.

   Section 7 records each effect. No proposal is withdrawn.

## 2. Source identity and scope

### 2.1 SRC-0068 copy, verified in this session

- **Copy.** The owner supplied this copy in this conversation as
  `Inside_Macintosh_Promotional_Edition_1985.pdf`.
- **Size.** 53,888,388 bytes. Matches the SRC-0068 entry.
- **SHA-256** `924902074a9798457949c46f83ac016c98b10f50258ef36c277dcd0f8278b237`.
  Matches the SRC-0089 record and the launch-segment lead review.
- **SHA-1** `4ed5b3c20289835996b160d7ab3a628f497f13c5` and **MD5**
  `d3822276bc5f99a0e3e3beb69b609cbe`. Both match the SRC-0068 entry, which takes
  them from archive.org metadata.
- **Pages.** 1,326.
- **Publication marks.** The title page reads "Promotional Edition" (PDF 1), and
  "A Letter from the Macintosh Developers Group" is dated 15 March 1985 (PDF 2).
- **PDF metadata.** Producer "Adobe Acrobat 9.12 Paper Capture Plug-in",
  created 2009-07-23. Informational only; the catalog does not record it.
- **Text extraction.** poppler `pdftotext -layout` 24.02.0 produced 2,657,938
  bytes, SHA-256
  `a307ec2d6c971f8e5a7ac7904637e8eb021c9e21b416245dcf88f32d928e8590`. The PDF,
  the extract and the page renders are kept in a session scratch area outside
  Git. Nothing was committed or republished.

### 2.2 Chapter page mapping

This edition prints a page number in each page header and a date, author and
file path in each footer. The index cites pages with chapter prefixes such as
MM-29 and RM-16. Each offset below was checked against printed headers.

| Chapter | Index prefix | PDF page = printed page + | Footer date |
| --- | --- | ---: | --- |
| Programming in assembly language (register conventions) | — | 98 | 1/22/85 |
| Resource Manager | RM | 118 | 11/28/84 |
| Desk Manager | DS | 608 | 8/22/84 |
| Scrap Manager | SM | 627 | 1/31/85 |
| Memory Manager | MM | 714 | 10/9/84 |
| Segment Loader | SL | 776 | 8/24/84 |
| Device Manager | DV | 930 | 6/15/84 |
| AppleTalk Manager | AM | 1029 | 1/31/85 |
| System Error Handler (cited by chapter name) | — | 1142 | 9/26/84 |
| OS Utilities, Appendix B "System Traps" | OU | 1157 | 1/11/85 |

Footer dates are chapter draft dates inside the published March 1985 edition.
They do not establish January 1984 behavior.

### 2.3 Page images inspected

Page images were inspected for these Promotional Edition pages:
- MM-4 (PDF 718)
- MM-13/14 (727/728)
- MM-16, Figure 9 (730), at high resolution
- MM-27 (741)
- MM-30 (744)
- MM-43 (757)
- MM-56 (770); only the heap-zone and stack constant lines were cropped and read
- MM-59 (773)
- SM-5, Figure 1 (632)
- SL-9/10/11 (785–787)
- System Error Handler page 12 (1154)

For the comparison, SRC-0071's II-19 (Figure 9) and I-454 (Figure 1) images
were inspected again. All other citations come from text extraction with the
printed header and footer checked.

### 2.4 Not used

- No SRC-0070 material.
- No web source.
- No Apple or Microsoft code, ROM, binary, resource, disk image, disassembly or
  emulator source.
- No emulator, VM or reference-system run.

### 2.5 Exposure statement for this comparison

While locating prose, I read or saw the following. None of it is recorded or
adopted beyond what this paragraph names.

- The opening paragraph of the internal data-structure section at the foot of
  MM-17, which gives zone header and trailer sizes.
- InitZone's stated overhead figures and its available-space formula on MM-28/29.
- The SetApplLimit size example on MM-29.
- Pascal dereferencing examples on MM-11/12.
- On MM-56: the master-pointer count constants, the heap-zone and stack
  constants, and the minimum-zone constant's expression, which is built from
  private overhead sizes. Of these, the constant names and the 6K, 8K, 1K, 16K
  and $0B00 values are cited in sections 4 and 5. The minimum-zone expression is
  not recorded.
- The heading "Values for tag byte of a block header" on MM-56. Its values were
  not read.

The data-structure pages MM-18 to MM-23 were not read, except the "Using the
Memory Manager" text that begins on MM-23.

## 3. Attributed items now checked (HL-D1 to HL-D8)

| Label | Topic | Result against SRC-0068 |
| --- | --- | --- |
| HL-D1 | Typical system heap | **Confirmed, with an extension.** MM-4 ◉ says the system heap "is initialized to a fixed size when the system is started up": 16.5K on a 128K and 46K on a 512K or Lisa. Figure 9 on MM-16 ◉ repeats 16.5K and 46K. 1985 II-9 gives 16.75K and 48K and takes the initial size from the volume's startup information (II-120). Both the 128K and the 512K figures differ, and the editions disagree about where the size comes from. |
| HL-D2 | ExitToShell | **Confirmed.** SL-11 ◉: it starts the Finder "with the Launch procedure". SL-9 ◉'s Pascal description matches II-59 ("after releasing the entire application heap"). FinderName appears nowhere in the Promotional Edition (see HL-D20). |
| HL-D3 | Unloading the caller | **Confirmed.** SL-7: return addresses would refer to "code no longer in memory". 1985 II-57: code that "may be moved or purged". |
| HL-D4 | UnloadSeg only from outside the segment | **Confirmed absent** from SL-8 and from SL-9 ◉. |
| HL-D5 | DetachResource advice at Chain | **Confirmed absent.** SL-10 ◉ says only that Chain closes the previous application's resource file and opens the new one. |
| HL-D6 | 8K stack allotment | **Confirmed.** MM-13 ◉ gives the same sentence. Its Figure 8 labels the "initial application heap limit (8K bytes)". |
| HL-D7 | 6K initial zone; reinitialization at each start | **Confirmed.** MM-4 ◉ gives both, and MM-23 says the application zone is initialized each time an application starts. MM-27 ◉ adds growth "in 1K increments" (HL-D11). |
| HL-D8 | Disposal register effects | **Confirmed from text.** MM-33 (PDF 747) for DisposHandle and MM-37 (PDF 751) for DisposPtr list "A0: 0" on exit. |

## 4. The HL-Q18 comparisons

| Topic | SRC-0071 | SRC-0068 | Result |
| --- | --- | --- | --- |
| InitApplZone (HL-D11) | II-28 ◉: discards the previous zone's blocks; the code calling it must not be in the zone; the program's code "normally" resides there; grow-zone set to NIL; noErr | MM-27 ◉: same discard, grow-zone and noErr statements. The warning says the code "resides" in the zone, without "normally". Adds: initial size 6K, growth in 1K increments, and space for 64 master pointers at first, with 64 more added at a time when needed. D0 is described as "(integer)" | **Differs in additions.** The 64-master-pointer statement conflicts with the edition's own constant (HL-I7) |
| SetApplBase | II-28 ◉: a start below the system zone's end is ignored; the system zone never shrinks; same warning; noErr | MM-27/28: same rule, same warning and noErr. The routine box names the macro `_SetApplBase`. The trap appendix (OU-38/41) lists word A057 as SetAppBase, with SetApplBase as its Pascal name | **Same.** The macro name in the routine box differs |
| SetApplLimit (HL-D10) | II-30 ◉: noErr **and memFullErr**; assembly programs may store directly into ApplLimit | MM-29 and MM-30 ◉: **noErr only**. The assembly note says only that ApplLimit contains the limit. Expansion rules, "not cut back" and "not a byte count" are the same | **Differs.** memFullErr is 1985-only |
| HPurge on a locked block (HL-D12) | II-42 ◉: HPurge on a locked block marks it purgeable without unlocking it; a later HUnlock makes it subject to purging | MM-43 ◉: HPurge marks the block purgeable and is idempotent; results noErr, nilHandleErr, memWZErr; **no locked-block note**. MM-42/43 instead tell assembly programmers that setting or clearing the lock bit directly with BSET or BCLR is faster than HLock or HUnlock | **Differs: the note is 1985-only.** Neither edition contradicts the other |
| Launch's desk-scrap note | II-60 ◉ | SL-10 ◉: same wording; refers to the Scrap Manager manual | **Same** |
| RsrcZoneInit | I-114 | RM-16/17: same text, including the closing sentence about the previous heap no longer existing | **Same** |
| goodBye and dCtlStorage | II-188–190 | DV-20 and DV-22: same statements; goodBye's csCode is −1 | **Same** |
| Scrap moved through the stack | I-454 ◉, Figure 1 | SM-4 and SM-5 ◉: same text and same three-stage figure | **Same.** In both figures the low-memory "handle" arrow points straight at the scrap; no master pointer is drawn, so neither figure settles handle identity (HL-Q3) |

Also the same in both editions:
- **Desk accessories.** DS-8 says every desk accessory goes away when the
  application heap is released. DS-14 has the warning about a driver's private
  storage.
- **AppleTalk.** AM-35, AM-66 and AM-75 say 128K ATP and NBP code is lost when
  the heap is reinitialized.
- **Purging.** MM-8 says a purge empties the handle and keeps the master
  pointer.
- **Dangling copies.** MM-10 says a dereferenced copy is left dangling after the
  block moves.
- **EmptyHandle** (MM-41/42): unlocked but not necessarily purgeable; memPurErr
  if locked.
- **Segment state.** SL-3 says a loaded segment is locked "(so that it's neither
  relocatable nor purgeable)". So HL-I1's wording conflict exists in both
  editions.
- **Unloading.** SL-6 and SL-9 say segments aren't purged until their memory is
  needed.
- **Register conventions.** The assembly chapter's page 14 (PDF 112) gives the
  same saving rules and the same bit-8 rule for A0.

**A resource-handle identity rule found in both editions.** It is not in the
draft:
- ReleaseResource and DetachResource leave the old handle no longer recognized
  as a resource handle. A later request for the resource allocates **a new
  handle** (I-120 and RM-23/24).
- [INF] For resources whose map entries RsrcZoneInit sets to NIL, the next read
  therefore produces a new handle. This is the only documented handle-identity
  statement near the reset, and it concerns resources, not the scrap.

## 5. Further edition differences (HL-D9 onward)

| Label | Topic | SRC-0071 | SRC-0068 | Relevance |
| --- | --- | --- | --- | --- |
| HL-D9 | BufPtr's meaning | II-51 and III-227: "Address of end of jump table". Figure 9 places it above the jump table | MM-59 ◉: "Pointer to end of application parameters". Its own Figure 9 (MM-16 ◉) places it above the jump table (HL-I9) | LK-15's B and LQ-8. Both figures agree on placement; only the PE text differs |
| HL-D10 | SetApplLimit results | noErr, memFullErr | noErr only | HL-Q9, HL-E8, HT-C6 |
| HL-D11 | InitApplZone's added facts | None | 6K initial size, 1K increments, 64 master pointers | HL-Q15; master-pointer lifetime |
| HL-D12 | HPurge on a locked block | Note present | Absent | HL-E9, HT-D9, HT-D10 |
| HL-D13 | Figure 9 | QuickDraw globals 206 bytes; ApplLimit marked; no addresses; bracket for the application space; "system globals" | QuickDraw globals **40** bytes; **no ApplLimit marker**; addresses for 128K/512K (MemTop $1FFFF/$7FFFF, SoundLow $1FD00/$7FD00, ScrnBase $1A700/$7A700); SysZone **$B00**; system heap 16.5K/46K; the 2,816-byte area labeled "system globals and trap dispatch table" | Section 7 inputs. Below-A5 sizes must come from CODE 0, not from either figure |
| HL-D14 | Stack and zone defaults | II-17 says 8K at each start; II-51 names DefltStack and MinStack. No constants given | MM-14 ◉: DefltStack and MinStack are loaded **at system startup** from the constants dfltStackSize and mnStackSize. MM-56 ◉ gives dfltStackSize 8K, mnStackSize **1K**, appZoneSize 6K, sysZoneSize 16K, heapStart $0B00, plus a minimum-zone constant built from private sizes | HL-Q2, section 7 |
| HL-D15 | Main segment always loaded and locked | II-57 note | Not found in the Segment Loader chapter | LK-9 and HT-D6 rest on 1985 text |
| HL-D16 | Routines that may move memory | Appendix B (III-211–213) lists routines across all managers; II-11 says only those routines move blocks | No Appendix B. MM-11 lists only Memory Manager movers: NewHandle, NewPtr, SetHandleSize, SetPtrSize, ReallocHandle, ResrvMem, CompactMem, PurgeMem, MaxMem. InitApplZone is not on that list | HL-E10 is unaffected, because it refuses everything in interrupt context |
| HL-D17 | Interrupt warning | II-27: no Memory Manager call, direct or indirect, and no reliance on handles to unlocked blocks | MM-25: interrupt code "can't use the Memory Manager", because the heap may be inconsistent mid-operation | The same prohibition, worded differently |
| HL-D18 | System error IDs (HL-Q8) | II-364/365: 25 "Can't allocate requested memory block in the heap"; 26 names 'CODE' resource 0; 28 "stack has expanded into the heap" | Page 12 ◉: 25 "Out of memory!"; 26 "segment 0"; 28 "stack and heap have collided"; an extra range "32–53 Memory Manager error" | Wording only. Neither describes recovery |
| HL-D19 | Resume procedure | II-358: SP set from CurStackBase | Page 5 (PDF 1147): SP placed "at the bottom of the stack" | The same meaning [INF] |
| HL-D20 | Finder identity at exit | ExitToShell launches the name in FinderName ($2E0) | No FinderName anywhere; ExitToShell starts "the Finder" with Launch | The hosted profile launches no Finder (LK-8) |

## 6. Inconsistencies inside SRC-0068

| Label | Statements | Note |
| --- | --- | --- |
| HL-I7 | MM-27 ◉: InitApplZone allocates space for 64 master pointers at first and adds 64 at a time. MM-56 ◉: the default master-pointer count constant is 32 | Unresolved. 1985 states neither. SPEC-0023's 32-cell band is ClasSICK's own choice and is not derived from either figure |
| HL-I8 | MM-4 ◉ and MM-16 ◉: system heap of 16.5K on a 128K. MM-56 ◉: the "default size of system heap zone" constant is 16K | Unresolved. Neither value is a ClasSICK input |
| HL-I9 | MM-59 ◉: BufPtr points to the end of the application parameters. MM-16 ◉: BufPtr is above the jump table | The figure agrees with 1985 |

## 7. Effect on the draft

### 7.1 Open questions

- **HL-Q1 (globals InitApplZone writes):** both editions are silent. Unchanged.
- **HL-Q2 (who sets ApplLimit, reference point, MinStack):** partly informed.
  - In the Promotional Edition, DefltStack and MinStack are loaded at system
    startup, with defaults of 8K and 1K (HL-D14).
  - [INF] The per-application 8K allotment is plausibly read from DefltStack.
  - Neither edition says who applies it at application start, from which
    reference point, or what enforces MinStack.
- **HL-Q3 (scrap handle identity):** both editions use the same text and
  figure. Open in both.
- **HL-Q4 (where the Finder information lives):** neither edition says. Open in
  both.
- **HL-Q5 (Chain):** the Promotional Edition lacks even the DetachResource
  advice. Open in both.
- **HL-Q8 (failure after release):** wording differs (HL-D18). Neither edition
  describes recovery. Open in both.
- **HL-Q9 (SetApplLimit errors):** now an edition difference. memFullErr is
  1985-only, and its condition is unstated there.
- **HL-Q11 (flag details):** HPurge-on-locked is 1985-only. The other flag
  details are unstated in both.
- **HL-Q15 (Launch's "original size"):** partly informed. MM-27 gives 6K and 1K
  growth for InitApplZone. [INF] "Original size" in Launch (SL-10 and II-60)
  most likely means that initial size, but neither edition says so.
- **HL-Q18:** closed for the items listed at the end of draft section 4.2. The
  results are in sections 3 to 5 here.
- **HL-Q3/Q4/Q14/Q19:** still open. Neither edition addresses stale handles
  after a reset, and neither establishes January 1984 behavior. The
  Promotional Edition chapters cited here are dated 6/15/84 to 1/31/85.
- **New, HL-Q20:** BufPtr's documented meaning differs (HL-D9, HL-I9). Both
  figures place BufPtr above the jump table. A profile defining B should cite the
  figures' placement and record the text disagreement. LQ-8 stays open.

### 7.2 Proposals

No proposal is withdrawn. These now carry an edition note:

- **HL-E8:** using memFullErr for an out-of-envelope SetApplLimit rests on the
  1985 result list only. Under the Promotional Edition, any refusal code is
  purely an engineering extension. The lead may keep memFullErr, or select the
  result code per edition profile.
- **HL-E9:**
  - HPurge leaving the lock bit set on a locked block follows 1985 II-42 only.
    The Promotional Edition is silent, not contrary.
  - The main segment's "always loaded and locked" note and the
    "outside the segment" note for UnloadSeg are also 1985-only. These do not
    change LK-9 or LK-17, which are engineering dispositions.
- **HL-E4 and HL-E5:** strengthened. The Promotional Edition explicitly ties
  ExitToShell to Launch (HL-D2), and both editions preserve the scrap through
  Launch. So scrap preservation at exit has direct support in one edition and
  an inference in the other.
- **Section 7 of the draft, inputs:**
  - The Promotional Edition adds 128K/512K addresses for MemTop, SoundLow,
    ScrnBase and SysZone/heapStart ($B00, consistent with 2,816 bytes of system
    globals).
  - It adds the startup defaults of 8K stack, 1K minimum stack and 6K initial
    zone.
  - Its minimum-zone constant depends on Apple's private overheads and is **not**
    an input. ClasSICK's H_min still comes from its own measured metadata and
    allocations.
  - The two Figure 9s disagree on the size of the QuickDraw globals (40 versus
    206), so below-A5 sizes must come from CODE 0.

### 7.3 Test-plan cases

No cases are added or executed. These expectations now carry an edition note:

- **HT-C6:** memFullErr is a documented code only in 1985 (HL-D10).
- **HT-D9 and HT-D10:** the expected flag behavior is documented only in 1985
  (HL-D12).
- **HT-D6:** rests on 1985 II-57 and LK-9 (HL-D15).
- **HT-F12:** unchanged. Meanings of the historical IDs differ only in wording
  (HL-D18).
- **The group B scrap cases, HT-A21 and HT-B18 to HT-B20:** both editions
  support their documented parts.

## 8. Citation register (SRC-0068)

◉ = page image inspected. Every footer was checked.

| Page | PDF | Topic |
| --- | ---: | --- |
| Title page and letter | 1–2 | Promotional Edition; 15 March 1985 |
| Assembly chapter p. 14 | 112 | Register-saving conventions; bit 8 |
| RM-16/17 | 134/135 | RsrcZoneInit |
| RM-18 | 136 | CloseResFile at termination |
| RM-23/24 | 141/142 | ReleaseResource, DetachResource; a new handle on the next request |
| DS-8 | 616 | Desk accessories go away |
| DS-14 | 622 | Driver private storage; reinitialization at termination |
| SM-4 | 631 | Scrap in memory or on disk; moved through the stack |
| SM-5 ◉ | 632 | Figure 1 |
| SM-10 | 637 | InfoScrap fields; ScrapState note |
| MM-4 ◉ | 718 | Zone lifetimes; 16.5K/46K; 6K; Chain note |
| MM-5 | 719 | Permanent block properties; new-block defaults |
| MM-8 | 722 | Purge effect |
| MM-10/11 | 724/725 | Dangling copies; Memory Manager routines that move memory |
| MM-13 ◉ | 727 | Figure 8; 8K; 1K margin; stack sniffer |
| MM-14 ◉ | 728 | DefltStack and MinStack loaded at system startup |
| MM-15 | 729 | Application space contents; heapStart, sysZoneSize |
| MM-16 ◉ | 730 | Figure 9 |
| MM-23/24 | 737/738 | Using the Memory Manager; purgeable warning |
| MM-25 | 739 | Interrupt warning |
| MM-27 ◉ | 741 | InitApplZone; SetApplBase |
| MM-28 | 742 | SetApplBase rule (InitZone overhead seen, not adopted) |
| MM-29 | 743 | SetApplLimit |
| MM-30 ◉ | 744 | SetApplLimit results; MaxApplZone; MoreMasters |
| MM-33 / MM-37 | 747 / 751 | DisposHandle / DisposPtr "A0: 0" |
| MM-41/42 | 755/756 | EmptyHandle; HLock |
| MM-43 ◉ | 757 | HUnlock; HPurge |
| MM-44 | 758 | HNoPurge |
| MM-56 ◉ (cropped) | 770 | Master-pointer, heap-zone and stack constants |
| MM-59 ◉ | 773 | Variables, including BufPtr, DefltStack, MinStack |
| SL-3 | 779 | Loaded and unloaded segment state |
| SL-6 | 782 | UnloadSeg harmless; AppParmHandle |
| SL-7 | 783 | Unloading the caller; Chain and Launch overview |
| SL-8 | 784 | UnloadSeg (Pascal) |
| SL-9 ◉ | 785 | ExitToShell (Pascal); UnloadSeg and Chain (assembly) |
| SL-10 ◉ | 786 | Buffer configurations; CurPageOption; Chain resource file; Launch; scrap note |
| SL-11 ◉ | 787 | LoadSeg; ExitToShell with Launch |
| SL-15 | 791 | Segment Loader variables (no FinderName) |
| DV-20 / DV-22 | 950 / 952 | goodBye; dCtlStorage |
| AM-35 / AM-66 / AM-75 | 1064 / 1095 / 1104 | 128K ATP and NBP code lost |
| System Error Handler p. 5 | 1147 | Resume procedure |
| System Error Handler p. 12 ◉ | 1154 | System error IDs |
| OU-34–41, OU-45 | 1191–1198, 1202 | Trap words A02C, A02D, A049, A04A, A057 and A9F0–A9F4, all matching SRC-0071's Appendix C |

End of comparison. Nothing here has been executed, adopted or assigned a stable
ID.
