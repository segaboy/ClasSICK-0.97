# Trap calling-convention exceptions — research note, 2026-10-13

This is an untracked research note for lead review. It is research input for
SPEC-0017 Q2, "Does the gateway choose register or stack handling from bit 11
alone?", and for the runtime plan's "typed Toolbox stack dispatch" step. Nothing
here was implemented or executed. The labels are local; this note assigns no
stable IDs.

Checkout: HEAD `bf978462a2baf1919adee0e45b393f4eda83b114`. Sources are the same
copies verified earlier today:
- SRC-0071, 1985: SHA-256 `b65fe8ef…1d97`.
- SRC-0068, Promotional Edition: SHA-256 `92490207…b237`.

Page mapping:
- I-n = PDF n + 10; II-n = PDF n + 568; III-n = PDF n + 1003.
- In the Promotional Edition:
  - assembly chapter (1/22/85): PDF = page + 98;
  - Segment Loader (8/24/84): SL-n = PDF n + 776;
  - OS Utilities (1/11/85): OU-n = PDF n + 1157;
  - System Error Handler (9/26/84): PDF = page + 1142.

Revision 2. This adds the Operating System-format survey, Enqueue and Dequeue,
the internal-use-only words and the shared-table evidence. It also corrects the
condition-code statement in section 4. Section 5 lists what is still not covered.

## 1. Results in short

1. **Every documented Operating System-format word (bit 11 = 0) in SRC-0071
   shows a register convention, or a parameterless trap box.** I found none
   documented as stack-based.
2. **Twelve Toolbox-format words (bit 11 = 1) are documented as register-based
   in both editions:** Enqueue, Dequeue, Secs2Date, Date2Secs, SysError,
   HandToHand, PtrToXHand, PtrToHand, HandAndHand, PtrAndHand, Launch, Chain.
   So "bit 11 = 0 means registers" held across this survey, but "bit 11 = 1
   means stack" has twelve documented exceptions.
3. **I-90's "exceptions on both sides" is about manager families, not trap
   formats.** The other side is stack-based Operating System routines, such as
   the Segment Loader's, which use Toolbox-format words. The Promotional
   Edition's SL-9 says so directly.
4. **Four Operating System-format words are marked "(internal use only)"** in
   Appendix C and have no routine description: DrvrInstall, DrvrRemove,
   AddDrive, RDrvrInstall.
5. **The editions disagree on the exit register** of PtrToXHand, HandAndHand and
   PtrAndHand: A0 in 1985, A1 in the Promotional Edition. Both sides were checked
   on page images.

## 2. The documented rule for identifying a register-based routine

- **I-90 (PDF 100):** Toolbox routines are generally stack-based and Operating
  System routines register-based, "but there are exceptions on both sides".
  Register-based conventions are given for every routine that has one; a
  routine shown without one is stack-based. The Promotional Edition's assembly
  chapter p. 9 (PDF 107) has the same rule.
- **I-93 (PDF 103):** register-based routines normally use A0 for addresses and
  D0 for other values, with a parameter block in A0. Some routines use other
  registers, such as A1.
- **I-94/95 (PDF 104/105):**
  - The dispatcher saves A1, D1 and D2 "for register-based routines".
  - A0 is preserved or passed back according to **bit 8 of the trap word**, a
    bit of the Operating System format (I-89).
  - Just before returning from a register-based call, the dispatcher tests D0's
    low word with TST.W.

[INF] The classification is per routine and comes from each routine's
description, not from the trap word. In the Toolbox format, bit 8 is part of the
trap number (I-89), so it cannot also carry the A0 flag.

## 3. Toolbox-format words with documented register conventions

These are A9xx words, so bit 11 = 1. Trap words come from Appendix C's numeric
listing, III-225/226 (PDF 1228/1229), and agree with the alphabetical listing and
with the Promotional Edition's trap appendix.

| Routine | Word | SRC-0071 entry → exit | SRC-0068 entry → exit | Edition note |
| --- | --- | --- | --- | --- |
| Dequeue | A96E | II-383 (PDF 951): A0 qEntry, A1 theQueue → A1 theQueue, D0 result | OU-20 (PDF 1177): same | Same (the parameter is named qElement in the Promotional Edition) |
| Enqueue | A96F | II-382 (PDF 950): A0 qEntry, A1 theQueue → A1 theQueue (no D0 listed) | OU-19 (PDF 1176): same | Same |
| Secs2Date | A9C6 | II-380 (PDF 948): D0 secs → A0 pointer to date/time record | OU-16 (PDF 1173): same | Same |
| Date2Secs | A9C7 | II-379 (PDF 947): A0 record pointer → D0 secs | OU-15 (PDF 1172): same | Same |
| SysError | A9C9 | II-362 (PDF 930): D0 errorCode → "All registers changed" | System Error Handler p. 10 (PDF 1152): same | Same; it does not return normally |
| HandToHand | A9E1 | II-374 (PDF 942): A0 handle → A0 new handle, D0 result | OU-9 (PDF 1166): same | Same |
| PtrToXHand | A9E2 | II-375 ◉ (PDF 943): A0 srcPtr, A1 dstHndl, D0 size → **A0** dstHndl, D0 result | OU-10 ◉ (PDF 1167): same inputs → **A1** dstHndl, D0 result | **Exit register differs** |
| PtrToHand | A9E3 | II-375 ◉: A0 srcPtr, D0 size → A0 dstHndl, D0 result | OU-10 ◉: same | Same |
| HandAndHand | A9E4 | II-375 ◉: A0 aHndl, A1 bHndl → **A0** bHndl, D0 result | OU-11 ◉ (PDF 1168): → **A1** bHndl, D0 result | **Exit register differs** |
| PtrAndHand | A9EF | II-376 ◉ (PDF 944): A0 pntr, A1 hndl, D0 size → **A0** hndl, D0 result | OU-11 ◉: → **A1** hndl, D0 result | **Exit register differs** |
| Launch | A9F2 | II-60 ◉ (PDF 628): A0 → block with file-name pointer and buffer-configuration word | SL-10 ◉: same | Same; no-return |
| Chain | A9F3 | II-59 ◉ (PDF 627): same block | SL-9 ◉: same | Same; no-return |

◉ = page image inspected. All other entries come from text extraction with the
printed headers and footers checked.

**How the list was found.** I scanned every "Trap macro" box in SRC-0071 for
register lines, then matched the macro names against Appendix C entries
confirmed in both its alphabetical and numeric listings. Every hit was
rechecked by hand. Because the scan depends on OCR, a Toolbox-format word whose
box is badly garbled could still be missed. The twelve above are a verified
lower bound.

## 4. Operating System-format words (bit 11 = 0)

- **Scope.** I took the OS-format words from Appendix C's numeric listing
  (III-221/222, PDF 1224/1225). For each Pascal routine name, I located the
  routine heading in Volumes I–III and checked for a register convention box.
- **Result.** Every routine found shows a register convention, with two items
  checked by hand:
  - BlockMove's box on II-44 (PDF 612) was missed by the scan. It shows A0, A1
    and D0 inputs and a D0 result.
  - FInitQueue / `_InitQueue` (II-103, PDF 671) has a trap box with no
    parameters. II-98 (PDF 666) says every File Manager routine except InitQueue
    returns a result code in D0.
- **No stack-based OS-format word was found.**
- **Internal-use words.** Appendix C marks four OS-format words "(internal use
  only)" in both listings: DrvrInstall A03D, DrvrRemove A03E, AddDrive A04E and
  RDrvrInstall A04F (alphabetical III-215/216/219; numeric III-222). None has a routine description. Their
  conventions are undocumented, and a first profile can refuse them explicitly.
- **The other side of I-90's exceptions.** The Promotional Edition's SL-9
  (PDF 785) says that, unlike most Operating System routines, a few Segment
  Loader routines are stack-based: LoadSeg A9F0, UnloadSeg A9F1, ExitToShell
  A9F4 and GetAppParms A9F5. SRC-0071 shows the same conventions, with LoadSeg's
  stack word on II-60 and no register boxes for the others, but drops the
  sentence. These are Operating System routines with Toolbox-format words. So
  as far as this survey shows, trap format and convention disagree in only one
  direction: register-based routines with Toolbox-format words.

### Shared-table evidence (corroborates SPEC-0017 item 3)

The numeric listing on III-222 (PDF 1225) sorts by trap number across both
formats. It places A054 UprString and A057 SetAppBase among A850–A85F Toolbox
words, and no Toolbox word A854 or A857 appears. [INF] This is consistent with
one 512-entry table, where OS number $54 and Toolbox number $054 would share a
slot; the listing has no collisions in that range.

## 5. Consequences for a typed dispatcher [INF], with open questions

1. **Bit 11 alone is not enough** (SPEC-0017 Q2). The dispatcher needs a
   per-routine convention record. A rule of "bit 11 = 0 means registers" is
   consistent with every documented OS-format word found. The twelve
   register-based Toolbox words need explicit records, and the four
   internal-use words need explicit refusal or their own contracts. This is
   evidence about the 1985 and Promotional Edition documentation, not about
   January 1984.
2. **Register preservation is undocumented for register-based Toolbox words.**
   - The A0 rule is defined only through the OS format's bit 8.
   - The A1/D1/D2 save is stated only "for register-based routines", without
     saying how the dispatcher would know a Toolbox word is register-based.
   - Several of these routines return results in A0 or A1, which those rules
     would otherwise restore.

   Open question: which registers other than the documented outputs survive.
3. **Condition codes.** I-94 says the dispatcher does a TST.W of D0's low word
   before returning from a register-based call. For register-based Toolbox
   words that return a D0 result, the same open question applies: the dispatcher
   is not described as distinguishing them. Open. (Revision 1 said no rule was
   stated; I-94's general rule exists, but its applicability to these words is
   unstated.)
4. **The editions disagree on an output register.** For PtrToXHand, HandAndHand
   and PtrAndHand, the 1985 book returns the handle in A0 and the Promotional
   Edition in A1. A profile must choose one per edition, or define a documented
   superset, such as returning the handle in both. That superset would be an
   engineering choice, not historical behavior.
5. **Completion kinds.**
   - SysError ("All registers changed"), Launch, Chain and ExitToShell do not
     return to the caller in the ordinary way.
   - LoadSeg transfers to the routine that was called.

   These need the no-return and continuation completion kinds listed for the
   typed dispatcher (lead review, prerequisite 2). Launch and Chain stay
   unsupported (LK-11).
6. **Queue routines with Toolbox-format words.** Enqueue and Dequeue are
   register-based (A0 element, A1 queue). Other managers rely on queues, for
   example VBL and driver queues. A gateway that stack-dispatches A96E/A96F
   would corrupt those queue operations.

## 6. Still not covered

- **Package traps** (_PackN, with routine selectors on the stack) and
  **"Not in ROM" or "No trap macro" routines** were not catalogued.
- **A complete Promotional Edition sweep.** The comparison covered the routines
  listed above, the assembly-chapter rule and SL-9, not every other trap in that
  edition.
- **January 1984 applicability.** Unknown. SPEC-0017 Q7 and Q9 stay open.

## 7. Exposure

I read routine-description boxes, convention prose and appendix listings only.
No sample code, Apple implementation, ROM, binary or SRC-0070 material was used.
