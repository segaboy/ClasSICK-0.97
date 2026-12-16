# Application heap reset and memory lifetime — original test plan draft, 2026-10-13

This untracked case list accompanies
[heap-lifecycle-draft.md](heap-lifecycle-draft.md). It describes original cases
and their expected outcomes, and nothing more. No case has been executed. No
fixture, guest program, executable byte, generator, harness or implementation
code exists or is proposed here. The case labels (HT-A1 and so on) are local to
this draft. They are not stable test IDs and must not be copied into a TEST
record without lead review.

Checkout: HEAD `bf978462a2baf1919adee0e45b393f4eda83b114`. Sources:
- SRC-0071, rechecked in this session.
- SRC-0068 entries are attributed only, because SRC-0068 was not available here.

Excluded: SRC-0070 material, emulator, VM and reference-system runs.

## How to read the cases

### Basis

Each case names its basis.

- **[DOC85]**: the expected outcome follows directly from SRC-0071 behavior
  checked in the draft. Even so, the case tests ClasSICK, not a historical
  system. No reference run is authorized.
- **[ENG HL-En]**: the expected outcome holds only if the named proposal in the
  draft is adopted. **These cases depend on proposed decisions.** If the lead
  changes a proposal, the expectation changes with it.
- **[OPEN HL-Qn]**: documentation stops here. The case asserts only ClasSICK's
  safety properties or engineering outcome. It never asserts a historical
  answer.
- **[LK-n] or [SPEC-nnnn]**: the case relies on an existing lead disposition or
  finalized contract.

### Symbols

No numeric 128K values are implied.

| Symbol | Meaning |
| --- | --- |
| Z | Application-zone start (ApplZone) |
| E | Configured zone end (HeapEnd) |
| L | ApplLimit |
| B | BufPtr |
| S | Stack allotment |
| H | Minimum application-zone size (H_min) |
| K | Staging capacity for the scrap |
| e | The zone epoch |

### Observables

Each case compares some of these before and after the operation:

- a digest of guest RAM outside the staging area;
- a digest of the staging area;
- the low-memory globals named in the case;
- the manager's records: kind, zone, address, size, flags and epoch;
- the cell band;
- the reset or teardown report: operation, phase reached, cause, epochs,
  scrap old and new handle, resulting globals, retained-fault flag (HL-E16);
- the CPU frame, for register-level cases.

### Common preconditions

Unless a case says otherwise:

- the system zone holds at least two live objects, one relocatable and one
  nonrelocatable;
- the application zone holds a mix of locked, unlocked, purgeable and
  nonrelocatable objects;
- no session is active;
- the context is ordinary, not interrupt.

## A. Reset preconditions and preflight

| Case | Setup and action | Expected outcome | Basis |
| --- | --- | --- | --- |
| HT-A1 | A SPEC-0028 session (root) is active; host requests reset | Refused in preflight; all observables except the report unchanged; report phase = preflight, cause = active session | [ENG HL-E11, HL-E2] |
| HT-A2 | A session is inside a synchronous returning callback; host requests reset | As HT-A1 | [ENG HL-E11] |
| HT-A3 | Reset requested in a known interrupt context | Refused before any effect; nothing but the report changes | [DOC85 II-27, III-211] [ENG HL-E10] [LK-14] |
| HT-A4 | Reset requested with an unknown or unclassified context | Refused before any effect | [ENG HL-E10] [LK-14] |
| HT-A5 | Profile where Z + H > L | Refused in preflight; unchanged | [ENG HL-E8] [LK-15] |
| HT-A6 | Profile where Z + H = L exactly (even values) | Accepted at preflight; continues to staging | [ENG HL-E8] [LK-15] |
| HT-A7 | Profile where the computed L is odd, exceeds E, or lies inside the zone's reserved metadata span | Refused in preflight | [ENG HL-E8] [SPEC-0023] |
| HT-A8 | Profile values whose combination overflows or wraps (for example B − aboveA5 below Z, or S larger than CurStackBase − Z) | Refused in preflight with an arithmetic cause; no partial computation reaches RAM | [ENG HL-E1] [LK-2, LK-15] |
| HT-A9 | ScrapHandle is non-NIL but not a live application-zone handle: forged address, freed record, system-zone handle, or a pointer rather than a handle | Refused in preflight; scrap globals and RAM unchanged | [ENG HL-E5] |
| HT-A10 | ScrapHandle is live, but its logical size ≠ ScrapSize | Refused in preflight | [ENG HL-E5] |
| HT-A11 | Scrap size > K | Refused in preflight; scrap untouched and still live in the old epoch | [ENG HL-E5] (I-454's half-memory bound is historical and not asserted) |
| HT-A12 | The scrap fits K, but scrap + Finder information + CODE 1 + loader state + metadata exceed the zone between Z and L | Refused in preflight; no staging write | [ENG HL-E1] |
| HT-A13 | Epoch counter at its saturation value | Refused in preflight; no wrap | [ENG HL-E6] |
| HT-A14 | A registered guest RAM driver, desk accessory or queue entry refers into the application zone (any such registration in the first profile) | Refused in preflight; nothing scrubbed | [ENG HL-E12] [OPEN HL-Q6] |
| HT-A15 | Successful preflight-only request, if the operation exposes one | Report shows every check passed; no RAM, staging, global or record change | [ENG HL-E1] |
| HT-A16 | Guest executes the InitApplZone trap word (A02C) in the first profile | Unsupported status through the existing unsupported-trap path; no zone, global or RAM change; no claim about D0 beyond that path's contract | [ENG HL-E7] |
| HT-A17 | Guest executes SetApplBase (A057) in the first profile | As HT-A16 | [ENG HL-E7] |
| HT-A18 | Guest executes Launch (A9F2) or Chain (A9F3) | Explicitly unsupported; no effect | [LK-11] [ENG HL-E7, HL-E15] |
| HT-A19 | Future profile admits guest InitApplZone; the calling PC lies inside the application zone | Refused before effects | [DOC85 II-28 warning] [ENG HL-E7] |
| HT-A20 | Future profile admits guest InitApplZone; the caller is outside the zone, but an active session's return token or saved return address lies in the zone | Refused before effects | [ENG HL-E7] |
| HT-A21 | Future profile admits SetApplBase; startPtr is below the end of the system zone | noErr; application-zone start, records and globals unchanged; no reset occurs | [DOC85 II-28] [ENG HL-E7] |
| HT-A22 | Future profile admits SetApplBase in a fixed-zone profile; startPtr is at or above the end of the system zone | Refused with an explicit status; no effect | [ENG HL-E7] |

## B. Preserved versus discarded objects

| Case | Setup and action | Expected outcome | Basis |
| --- | --- | --- | --- |
| HT-B1 | Successful reset with mixed application objects | Every previous-epoch application record is retired; the new epoch = old + 1; the application zone holds only objects created by the commit or by population | [DOC85 II-10, II-28] [ENG HL-E1, HL-E6] |
| HT-B2 | Same | Every system-zone record is unchanged in kind, address, size, flags and payload bytes; SysZone unchanged | [DOC85 II-10] |
| HT-B3 | Same | TheZone = the application zone's identity after commit, even if it held the system zone before | [DOC85 II-28 "makes it the current zone"] [ENG] |
| HT-B4 | Same | ApplZone and HeapEnd keep their configured values; L = the profile value | [SPEC-0023] [ENG HL-E8] |
| HT-B5 | Scrap in memory: live handle, ScrapState > 0, size n > 0 | After commit, ScrapHandle names a live new-epoch relocatable handle of logical size n whose bytes equal the pre-reset bytes; ScrapSize, ScrapCount, ScrapState and ScrapName are unchanged | [DOC85 II-60, I-454] for content survival; [ENG HL-E5] for globals and placement |
| HT-B6 | As HT-B5 | The case does **not** assert that the new handle value equals the old one, and does not assert that it differs | [OPEN HL-Q3] [ENG HL-E5] |
| HT-B7 | As HT-B5, with the old scrap block locked and purgeable before reset | The new scrap block is unlocked and unpurgeable | [DOC85 II-11 defaults for a new block] [ENG HL-E5] |
| HT-B8 | Scrap of logical size 0 with a live handle | A new live handle of logical size 0; ScrapHandle updated | [ENG HL-E5] |
| HT-B9 | ScrapState = 0, but ScrapHandle is live and non-empty (I-457's note) | Preserved as HT-B5; ScrapState stays 0 | [DOC85 I-457] [ENG HL-E5] |
| HT-B10 | ScrapState < 0 and ScrapHandle NIL | Nothing staged; ScrapHandle NIL after commit; other scrap globals unchanged | [DOC85 I-457] [ENG HL-E5] |
| HT-B11 | ScrapHandle is an empty handle (live master pointer that is NIL) | Nothing staged; ScrapHandle NIL after commit; report notes the empty scrap | [ENG HL-E5] |
| HT-B12 | Scrap on disk (ScrapState 0, ScrapHandle NIL) | No allocation; ScrapHandle NIL | [DOC85 I-457] [ENG HL-E5] |
| HT-B13 | Previous application left an AppParmHandle value | After population, AppParmHandle and parameter slot +16 name a new-epoch handle; the old value is not reused | [ENG HL-E14] [LK-7] [OPEN HL-Q4] |
| HT-B14 | Old application's code segments, both loaded and unloaded, are in the zone before reset | All are retired with the epoch; no segment survives into the new epoch except CODE 1 recreated by population | [DOC85 II-10, II-28] [ENG HL-E1] |
| HT-B15 | Successful teardown after a valid session exit | Application zone empty except the preserved scrap; new epoch; system zone as HT-B2; no Finder launched; no population objects | [DOC85 II-59, II-60] [ENG HL-E4] [LK-8] |
| HT-B16 | Successful reset or teardown | Retired handles' cells in the band read NIL until reused | [ENG HL-E6] |
| HT-B17 | Successful reset or teardown | No assertion about discarded payload bytes outside regions rewritten by preserved or new objects | [OPEN HL-Q16] [ENG HL-E13] |
| HT-B18 | Future profile with a resource map: a system resource loaded into the application zone before reset | Its map entry is NIL after commit; the system resource file stays open; application files are closed | [DOC85 I-114, I-115] [ENG HL-E12] (future service) |
| HT-B19 | Future driver profile: a driver whose dCtlStorage names an application-zone handle | dCtlStorage is NIL after commit | [DOC85 II-190] [ENG HL-E12] (future service) |
| HT-B20 | Future callback profile: a driver with dNeedGoodBye set | Its control routine receives csCode goodBye (−1) before commit, and the reset proceeds only after that call completes within its budget | [DOC85 II-188/189] [ENG HL-E12]; depends on a SPEC-0026/0027 callback contract |

## C. Application limits

| Case | Setup and action | Expected outcome | Basis |
| --- | --- | --- | --- |
| HT-C1 | Successful reset | L = CurStackBase − S under the proposed reading; L even; Z + H ≤ L ≤ E | [DOC85 II-17 8K default] [ENG HL-E8] [OPEN HL-Q2] |
| HT-C2 | Guest previously raised or lowered ApplLimit by a direct store; then reset | L is restored to the profile value | [DOC85 II-17 "At the start of each application program"] [ENG HL-E8] |
| HT-C3 | Guest stores an L below the end of an existing application object | No existing object is moved, truncated or freed; later allocations and growth stay below L | [DOC85 II-30] [SPEC-0023] |
| HT-C4 | Guest stores an odd L, an L above E, or an L below Z's payload area | Next manager call is a state failure under SPEC-0023's existing global validation; no allocation proceeds | [SPEC-0023] |
| HT-C5 | Future SetApplLimit (A02D) admission; A0 holds an accepted even limit | D0 low word = noErr; condition codes reflect TST.W of D0's low word (Z set); A0, A1, D1 and D2 equal their values before the trap; ApplLimit = the requested value | [DOC85 I-94/95, II-27, II-30, III-219] [ENG HL-E8] |
| HT-C6 | Future SetApplLimit; A0 holds an out-of-envelope value | D0 low word = memFullErr; condition codes negative; ApplLimit unchanged; no object moved | [DOC85 code list II-30] [ENG HL-E8 condition] [OPEN HL-Q9] |
| HT-C7 | Future SetApplLimit to a value below the current extent of existing objects but inside the envelope | noErr; no object cut back; later growth blocked beyond the new L | [DOC85 II-30] |
| HT-C8 | Future SetApplLimit in an interrupt context | Refused before effect | [DOC85 II-27] [ENG HL-E10] |
| HT-C9 | Changing L during a session | Session stack bounds (SPEC-0026/0028) are not derived from L and do not change; L restrains only heap extents | [DOC85 II-18] [ENG] |
| HT-C10 | Profile adopts II-18's 1K margin (optional) | Preflight requires L ≤ CurStackBase − S and a further 1K between the heap's maximum extent and the deepest permitted stack address; otherwise refused | [DOC85 II-18] [ENG HL-E8 optional]. Skip unless the margin is adopted |

## D. Flag transitions

| Case | Setup and action | Expected outcome | Basis |
| --- | --- | --- | --- |
| HT-D1 | A non-main segment is loaded (lock = 1, purge = 0, resource = 1); UnloadSeg from outside it, under LK-17's safety rules | Lock bit 0, purge bit 1, resource bit and address bits unchanged; block not disposed and handle not empty; the segment's entries are in the unloaded state | [DOC85 II-55, II-59, II-61] [ENG HL-E9] |
| HT-D2 | UnloadSeg twice on the same segment | The second call changes no flag, entry or record | [ENG HL-E9] |
| HT-D3 | Allocation pressure after HT-D1 that would need the segment's space | No purge occurs; the allocation fails with memFullErr if no non-purging placement exists; the segment handle stays non-empty | [LK-10] [SPEC-0023] [ENG HL-E9] |
| HT-D4 | After HT-D1, an allocation compacts the zone and moves the unloaded segment | The segment's master pointer is updated to the new address; flags unchanged | [SPEC-0023 compaction] [DOC85 II-14 master pointer updated] |
| HT-D5 | After HT-D4, the guest calls a routine through the segment's unloaded entry | LoadSeg sets lock = 1 and purge = 0, converts every entry of the segment to loaded, and targets routines at the moved block's current address; no target refers to the old address | [DOC85 II-55, II-60] [ENG HL-E9] [LK-4, LK-10] [OPEN HL-Q11] |
| HT-D6 | UnloadSeg aimed at the main segment | No flag or entry change; diagnostic reported | [DOC85 II-57] [LK-9] |
| HT-D7 | LoadSeg or UnloadSeg on a segment handle whose resource bit is set | Bit 5 unchanged by either | [ENG HL-E9] [OPEN HL-Q12] |
| HT-D8 | Future HPurge on an unlocked, unpurgeable handle | Bit 6 set; bits 7 and 5 and address bits unchanged; D0 low word noErr; A0 preserved | [DOC85 II-41, I-95] [ENG HL-E9] |
| HT-D9 | Future HPurge on a locked handle | Bit 6 set, bit 7 still set; block not moved | [DOC85 II-42] |
| HT-D10 | After HT-D9, HUnlock | Bit 7 cleared, bit 6 still set; with no purge contract the block remains resident and non-empty | [DOC85 II-42] [LK-10] [ENG HL-E9] |
| HT-D11 | HPurge on an already purgeable handle; HNoPurge on an already unpurgeable handle | No change; noErr | [DOC85 II-41/42] |
| HT-D12 | Future HNoPurge on a purgeable handle | Bit 6 cleared only | [DOC85 II-42] |
| HT-D13 | Future HPurge or HNoPurge with A0 = NIL, or with a handle whose master pointer is NIL | nilHandleErr; no change | [DOC85 II-41/42 codes] [SPEC-0023 conventions] |
| HT-D14 | Future HPurge or HNoPurge with a freed, forged or odd handle, or a pointer | memWZErr; no change | [DOC85 code list] [ENG SPEC-0023 mapping] |
| HT-D15 | Guest writes the purge bit directly into the flag byte, then calls HNoPurge | The manager reads the current byte at the call boundary; the result is unpurgeable; no cached state disagrees | [SPEC-0023] |
| HT-D16 | Future HPurge, HNoPurge, HLock or HUnlock in an interrupt context | Refused before effect, even though these are not in Appendix B | [DOC85 II-27] [ENG HL-E10] |
| HT-D17 | Comparison set: one unloaded segment, one purge-eligible data handle, one disposed handle, one reset-discarded handle | The unloaded and purge-eligible handles are valid and non-empty with lock 0 and purge 1. The disposed handle is invalid (memWZErr) and does not read as empty. The reset-discarded handle behaves as section E describes. No purged (empty) state can arise in this profile | [ENG HL-E9 state table] |

## E. Stale references

| Case | Setup and action | Expected outcome | Basis |
| --- | --- | --- | --- |
| HT-E1 | Keep an application handle from epoch e; reset; the cell is not yet reused; call GetHandleSize with it | SPEC-0023's unallocated-cell error (memWZErr under its current invalid-object rule); no other object affected | [ENG HL-E6] [SPEC-0023] |
| HT-E2 | As HT-E1, but call HLock or SetHandleSize | Same error as HT-E1; nothing created, moved or locked | [ENG HL-E6] |
| HT-E3 | As HT-E1, but call DisposHandle | Same error as HT-E1; no new-epoch object is freed | [ENG HL-E6] [SPEC-0023] |
| HT-E3a | As HT-E1, but the guest reads the master pointer directly | Reads NIL, because the commit cleared the band | [ENG HL-E6] |
| HT-E4 | Keep a handle from epoch e; reset; allocate in epoch e+1 until the same cell is reused; then call GetHandleSize with the stale value | The call reports the new object (aliasing). The case asserts only that no native undefined behavior occurs and that no object other than the aliased one is affected, recording the documented limitation | [ENG HL-E6] [SPEC-0023 stale-alias limit] [OPEN HL-Q14] |
| HT-E5 | Keep a nonrelocatable pointer from epoch e; reset; call DisposPtr with it before its address is reused | memWZErr; no change | [ENG HL-E6] [SPEC-0023] |
| HT-E6 | Guest code reads through a stale master pointer directly (no manager call) | The read stays within the guest map and causes no native undefined behavior. No value is asserted | [OPEN HL-Q14] [ENG HL-E6] |
| HT-E7 | The test records the pre-reset ScrapHandle value outside the guest; after reset, a manager call uses that recorded value while ScrapHandle holds the new one | If the values differ, the old one behaves as HT-E1 or HT-E4. If they are equal, it names the live scrap. The test asserts nothing about which occurs; only the global is authoritative | [ENG HL-E5, HL-E6] [OPEN HL-Q3] |
| HT-E8 | Dereference a relocatable handle into a copy; compact the zone so the block moves | The master pointer is updated; the copy refers to the old address and is not updated ("dangling", II-14). No manager call accepts the copy as that handle | [DOC85 II-14] [SPEC-0023] |
| HT-E9 | A future native service retains an application-zone handle (for example a resource-map entry); reset | The service's reference is scrubbed during commit (NIL or retired), before preserved objects are recreated | [ENG HL-E12] [DOC85 I-114, II-190] for the documented kinds |
| HT-E10 | Two consecutive successful resets | Epoch advances by exactly one each time; handles from either earlier epoch follow HT-E1 to HT-E4 | [ENG HL-E6] |

## F. Failures, teardown and retained fault state

| Case | Setup and action | Expected outcome | Basis |
| --- | --- | --- | --- |
| HT-F1 | Each preflight refusal in group A, one at a time | For every refusal: RAM, staging-area use, globals, records, cells and epoch unchanged; report phase = preflight with the specific cause | [ENG HL-E2] |
| HT-F2 | Any refusal raised during staging, for example the staging span failing its own owned-map write check | Application zone, globals and records unchanged; staging-area contents unspecified; report phase = staging | [ENG HL-E1, HL-E2] |
| HT-F3 | A review or inspection case, not an injected fault: enumerate every commit-time write | Each write's precondition is shown to be checked in preflight or staging, so commit has no ordinary failure path. An internal invariant violation during commit, if reachable, is reported as a post-commit fault, never as a refusal | [ENG HL-E1, HL-E3] |
| HT-F4 | Population fails after commit: Finder-information allocation is refused because the profile's H omitted it | Retained fault state: new epoch; preserved scrap present; partially created population objects listed in the report; no session started; no rollback claimed; report phase = population | [ENG HL-E3] |
| HT-F5 | Population fails after commit because CODE 1 fails a check that should have been preflighted | As HT-F4. The case also flags the gap: the check must move into preflight (LK-20 preflight timing) | [ENG HL-E3] [LK-20] |
| HT-F6 | After HT-F4, host requests teardown | Zone returns to empty-plus-scrap in a new epoch; retained fault objects retired; report = teardown success | [ENG HL-E4] |
| HT-F7 | After HT-F4, host requests a fresh reset with a corrected profile | Succeeds as in group B; epoch advances | [ENG HL-E1] |
| HT-F8 | A SPEC-0028 session ends in a CPU or service fault | No automatic teardown; application-zone records, flags and payloads are exactly as the session left them; the session's guest-stop snapshot is untouched | [SPEC-0028] [ENG HL-E4, HL-E11] |
| HT-F9 | A session ends with an accepted explicit exit, followed by host teardown | Teardown report distinguishes this from fault retention; post-state as HT-B15 | [SPEC-0028] [ENG HL-E4] |
| HT-F10 | Host teardown requested while a session is active | Refused in preflight; no effect | [ENG HL-E11] |
| HT-F11 | Teardown of an already empty zone (second teardown) | Succeeds; only the epoch and report change; preserved scrap untouched in content | [ENG HL-E4] |
| HT-F12 | Every ClasSICK refusal or fault in groups A, E and F | The report never labels it with historical System Error Handler IDs 15, 25, 26, 28 or 41 unless a future contract maps them | [DOC85 II-364/365 meanings] [ENG HL-E16] |
| HT-F13 | Host launch with a CODE 0 that fails LK-1/2 checks | Rejected before commit, so the previous application zone and scrap remain intact; contrast with the documented post-release failure signal (ID 26) | [ENG HL-E1] [LK-1, LK-2, LK-20] [OPEN HL-Q8] |
| HT-F14 | Report field check on success, refusal, population fault and teardown | Each report carries operation, phase reached, cause, epoch before and after, scrap size, old and new scrap handle values, and resulting ApplZone, TheZone, ApplLimit and HeapEnd values | [ENG HL-E16] |
| HT-F15 | No case in this plan asserts System Error Handler resume behavior (II-358) or any Finder launch | Recorded as out of scope; ExitToShell ends a session without starting a Finder | [LK-8] [OPEN HL-Q8] |

## Register and condition-code conventions covered

Cases HT-C5, HT-C6 and HT-D8 check the documented register-trap conventions,
for routines admitted later:

- The result is in D0's low word; D0's high word follows SPEC-0023's existing
  adapter rule.
- The condition codes match a TST.W of D0's low word (II-27).
- A0 is preserved because bit 8 is clear (I-95).
- A1, D1 and D2 are preserved (I-94).
- The program counter and A7 change only as an ordinary trap return does.

The draft proposes no register promise for unsupported traps (HT-A16 and
HT-A17) beyond the existing unsupported-trap contract.

## Dependence summary

| Group | Cases resting only on documented behavior or finalized contracts | Cases that depend on proposed decisions (HL-E) |
| --- | --- | --- |
| A | HT-A3 (partly) | All others; HT-A19 to HT-A22 also assume a future admission |
| B | HT-B2 | HT-B1, HT-B3 to HT-B20 (HT-B5's content survival is documented; its placement and globals are not) |
| C | HT-C3, HT-C4, HT-C7 | HT-C1, HT-C2, HT-C5, HT-C6, HT-C8 to HT-C10 |
| D | HT-D4, HT-D6, HT-D9, HT-D11, HT-D12, HT-D15 | HT-D1 to HT-D3, HT-D5, HT-D7, HT-D8, HT-D10, HT-D13, HT-D14, HT-D16, HT-D17 |
| E | HT-E8 | All others, including HT-E3a |
| F | None | All |

HT-D8 to HT-D14 and HT-D16 apply only after HPurge and HNoPurge are admitted.
Likewise, HT-C5 to HT-C8 apply only after SetApplLimit is admitted. Their
outcomes follow documented results, but the admission itself is a future
decision.

Cases tagged [OPEN] never assert a historical answer. They assert only
ClasSICK's safety property or the proposed engineering outcome.

## Not covered and why

- **Allocation order, purge selection, compaction policy and grow-zone
  behavior.** These are excluded by the assignment. SPEC-0023 owns ClasSICK's
  original placement.
- **Guest Launch, Chain and Finder behavior.** These are unsupported (LK-11).
- **January 1984 or Promotional Edition differences** (HL-Q18, HL-Q19). They
  need SRC-0068 rechecks and remain research questions, not test expectations.
- **Physical or final 128K budgets.** Section 7 of the draft lists inputs only.

End of plan. No case has been executed. No fixture, generator, executable byte
or implementation code was created.
