# CODE-only launch and Segment Loader — test plan draft, 2026-10-13

Research draft prepared by Claude at the owner's request, companion to the
[contract draft](launch-segment-contract-draft.md). It describes fixtures and
expected behavior only. It contains no generator, application code, executable
fixture or implementation test, assigns no stable identifiers and is not
committed. The implementation lead decides what to adopt.

Checked repository state: `C:\Repos\ClasSICK-0.97` at HEAD
`190263b5b814b449b9b6edb2e5522d83cbca7721`; the contract draft records the
working-tree status.

## 1. Ground rules

- **What a pass means.** Every expected result is tied to a fact or inference
  in the contract draft (cited by section, page or label) or to a proposed
  decision LK-n. A case tied to an LK decision tests ClasSICK's selected
  engineering policy. It says nothing about Apple's behavior.
- **Fixtures are synthetic and independently authored.** All field values,
  names and layouts below were invented for this plan. None comes from an Apple
  application, System or Finder file, a disassembly, an inspected jump table or
  a manual sample. Fixture routines are described by role, not by instruction
  sequence.
- **The undocumented offset base (AL-2, LQ-2) is not settled here.** Fixture A
  comes in two variants, each coherent only under its own policy setting.
  Passing either variant shows that ClasSICK honors its chosen setting, not that
  the setting is historically right. Probe LO-1 (section 13) is the route to
  evidence, and it is not authorized.
- **No observation is authorized.** Section 13 lists gated probes for the
  record. No emulator, VM or reference-system run is part of this plan.
- **The oracle is independent of the implementation.** Expected values come
  from the formulas in contract section 2.4 applied to the fixture's declared
  fields, never from ClasSICK's current code or output.
- **Labels are temporary.** Case labels use a group letter and number (L1,
  G7 and so on). They are not TEST identifiers.

## 2. Profile symbols

The planned engineering profile supplies these values (LK-15). The plan uses
them symbolically so that no historical address is implied.

| Symbol | Meaning | Basis |
| --- | --- | --- |
| B | BufPtr for buffer configuration 0 (main buffers) | LK-15; LQ-8 |
| Z | Start of the application zone (ApplZone) after the launch reset | LK-15; II-25, II-28 |
| D | Stack allotment used to set ApplLimit; 8K = $2000 | II-17; LK-15 |
| H | Minimum application-zone size H_min | LK-15 |
| P | Offset-base policy: **lit** (routine offset counted from the resource's first byte) or **alt** (counted from just after the 4-byte header) | LK-3 |
| V | Logical address of the loader-owned exit veneer | LK-6 |

The worked numbers in section 2.4 of the contract (B = $01A000, D = $2000) are
used below only to check arithmetic.

## 3. Observation points

Each case is judged from these observables. All of them exist outside the guest
program, so a fixture does not have to report on itself unless stated.

- **Snapshot:** guest RAM, the low-memory globals named in contract 2.4, the
  SPEC-0023 handle table and flags, and the loader's own state (per-entry
  state table, retained jump-table copy, resident segments).
- **Register file and SR** at a named stop point (the first instruction of a
  routine, or a trap service's entry).
- **Loader trace:** each LoadSeg with the entry it identified and the segment
  number it read; each UnloadSeg with its resolution; diagnostics; warnings.
- **Session status:** running, or ended with a status (EXIT_TO_SHELL,
  RETURNED, REFUSED with the closest system-error ID, FAULT) [ENG, LK-8].
- **Fixture event log:** a count word and a list of event words kept by the
  fixture in its own application globals, inside [CurStackBase, A5). Each
  routine appends a distinct event code and may store a value it observed.

## 4. Fixture A: the minimal two-segment application

### 4.1 Resources

**'CODE' 0** (40 bytes):

| Field | Value | Note |
| --- | --- | --- |
| above-A5 | 56 | 32 + 24, the 1985 "for all applications" shape (II-62) |
| below-A5 | 256 | Holds the fixture's event log and slots; no InitGraf call |
| jump-table length | 24 | Three entries |
| jump-table offset | 32 | |
| jump table | E0, E1, E2 | Below |

**Jump table**, unloaded form as written into 'CODE' 0 (II-61 Figure 2):

| Entry | Address after launch | Bytes 0–1, routine offset (lit / alt) | Bytes 2–5 | Bytes 6–7 |
| --- | --- | --- | --- | --- |
| E0 | A5 + 32 | 4 / 0 (MAIN) | 4-byte instruction pushing the word 1 | LoadSeg trap word A9F0 |
| E1 | A5 + 40 | 4 / 0 (R2A) | pushing the word 2 | A9F0 |
| E2 | A5 + 48 | 4 + L_A / L_A (R2B) | pushing the word 2 | A9F0 |

The fixture author chooses the 4-byte push from instructions that the CPU
contract in force supports. Contract section 7 records that dependency.

**'CODE' 1** (main segment): header first-entry offset 0, count 1. MAIN starts
at resource byte 4.

**'CODE' 2**: header first-entry offset 8, count 2. R2A starts at resource
byte 4 and is L_A bytes long (even). R2B starts at resource byte 4 + L_A.

**Host-supplied launch data:** application name "Fixture A" (9 characters), an
empty document list and buffer configuration 0.

### 4.2 Routines (described by role)

- **R2A**, a procedure with one word parameter, which it removes itself (I-91):
  - appends event A and stores the parameter it finds at 4(A7);
  - stores the A7 it received and the return address at (A7);
  - stores the register file it received;
  - returns, removing 2 bytes.
- **R2B**, a function with no parameters returning a word: appends event B,
  stores the A7 it received, writes $BBBB into the result space at 4(A7) and
  returns.
- **MAIN** runs the scenario SC-1 in 4.3. It touches no register except those
  its steps name and never changes A5.

### 4.3 Scenario SC-1

Let S0 = CurStackBase − 4. In the worked example CurStackBase = $019EC8, so
S0 = $019EC4. MAIN pushes nothing except what its steps name, so A7 is S0
between steps.

| Step | MAIN's action | What it exercises |
| --- | --- | --- |
| 1 | Append M0; store the A7 it received and the long at (A7) | First-entry execution |
| 2 | Load distinct sentinel values into D0–D7, A0–A4 and A6. Later steps use memory-to-memory moves and A5-relative addressing, so MAIN itself changes none of these. | Register preservation |
| 3 | Push word $1111; call E1's executable part (E1 + 2) | First cross-segment call, LoadSeg |
| 4 | Append M1; reserve a result word; call E2 + 2; pop the result into a slot | Call through an entry LoadSeg already converted |
| 5 | Push word $2222; call E1 + 2 | Call through a loaded entry |
| 6 | Call GetAppParms with the addresses of a 256-byte name buffer pre-filled with the byte $EE, a word slot and a long slot | Stack-based OS trap |
| 7 | Call UnloadSeg with the address of E1 | Unload |
| 8 | Reserve a result word; call E2 + 2; pop the result | Reload |
| 9a | Call ExitToShell | Documented exit |
| 9b | Return by RTS (alternative ending) | Return from main |

The calls in steps 3, 4, 5 and 8 are subroutine calls to A5-relative
addresses. SPEC-0026 provides the needed JSR forms; that is a CPU-coverage
dependency (contract section 7).

Fixture A-lit and Fixture A-alt differ only in bytes 0–1 of E0, E1 and E2.
A-lit runs with P = lit and A-alt with P = alt. Running either variant with the
other setting is undefined in this plan and is not a test.

## 5. Launch state (L)

Fixture A, before its first instruction, under either variant.

| Case | Expected | Basis |
| --- | --- | --- |
| L1 | A5 = CurrentA5 = B − 56 ($019FC8 in the example) | 2.4 formula; I-95 |
| L2 | CurJTOffset = 32 | II-62, II-64 |
| L3 | CurStackBase = A5 − 256 = B − 312 ($019EC8) | 2.4 formula; II-51 |
| L4 | BufPtr = B, unchanged by launch | II-51 [INF] |
| L5 | ApplLimit = CurStackBase − D = B − 312 − D ($017EC8) | II-17 [INF]; LK-15 |
| L6 | Bytes [A5 + 32, A5 + 56) equal 'CODE' 0 bytes 16–39 exactly | II-61–62 |
| L7 | The 32 bytes at A5 are zero except A5 + 16, which holds AppParmHandle | LK-7 |
| L8 | [CurStackBase, A5) is all zero | LK-8 |
| L9 | AppParmHandle is a handle to a 4-byte block holding message 0 and count 0 | II-56 Figure 1; ST-9; first-profile empty list |
| L10 | CurApName holds 9 followed by "Fixture A". CurApRefNum equals the reference number the host reports for the fixture's fork. | II-58, II-64; [ENG] |
| L11 | CurPageOption = 0 | II-60 |
| L12 | Neither 'CODE' 1 nor 'CODE' 2 is resident. The state table marks E0–E2 unloaded. The retained copy equals 'CODE' 0 bytes 16–39. | LK-5 |
| L13 | Registers: D0–D7, A0–A4 and A6 zero; A5 as L1; A7 = S0 with (S0) = V; SR $2000; PC = A5 + 34 | LK-6 |
| L14 | The application zone holds only blocks the launch created (the Finder information) | II-25, II-28; SPEC-0023 dependency |
| L15 | The session report names the offset-base policy in force and marks it unverified parity | LK-3 |
| L16 | Two launches of the same fixture produce identical L1–L14 snapshots | Determinism [ENG] |
| L17 | (A5) = 0, since no InitGraf has run; launch does not set the QuickDraw globals pointer | I-163, II-20; LK-7 |

## 6. First-entry execution (E)

| Case | Setup | Expected | Basis |
| --- | --- | --- | --- |
| E1 | SC-1 to MAIN's first instruction | The loader trace shows exactly one LoadSeg, identifying E0 and reading segment 1 | II-62; LK-4 |
| E2 | Same | 'CODE' 1 is resident and locked. E0 is loaded: bytes 0–1 = 1, and bytes 2–7 decode under the CPU contract as a jump to the 'CODE' 1 block's address + 4 (lit) or + 4 + 0 (alt). The two variants reach the same byte. | II-61; LK-3 |
| E3 | Same | E1 and E2 are unchanged | II-60 (only segment 1's entries) |
| E4 | Same | At MAIN's first instruction A7 = S0 and (S0) = V. MAIN's stored values in step 1 agree. | 2.6 stack walk [INF]; LK-6 |
| E5 | Same | D0–D7, A0–A4 and A6 are zero, and A5 is unchanged. SR equals the SR LoadSeg received. | LK-12 |
| E6 | Fixture A with a 6-byte data prefix in 'CODE' 1 so MAIN starts at byte 10; E0's offset 10 (lit) or 6 (alt) | MAIN is reached, showing the offset is used rather than assumed | LK-3 |
| E7 | Harness view at LoadSeg's entry | (SP) = E0 + 8, 4(SP) = 1, 6(SP) = V | 2.6 [INF]; I-91 |

## 7. Calls between segments and stack checks (C, S)

| Case | Step | Expected | Basis |
| --- | --- | --- | --- |
| C1 | 3 | One LoadSeg, identifying E1 and reading segment 2. 'CODE' 2 is resident and locked. | II-60; LK-4 |
| C2 | 3 | E1 and E2 are both loaded with bytes 0–1 = 2, and their jumps target R2A and R2B. E0 is unchanged. | II-60 "all the routines in the segment" |
| C3 | 4 | No LoadSeg. R2B runs and writes $BBBB; MAIN's slot holds $BBBB. | II-61 |
| C4 | 5 | No LoadSeg. R2A logs $2222. | II-61 |
| C5 | 3 | R2A received D0–D7, A0–A4 and A6 equal to MAIN's sentinels; A5 unchanged | LK-12 (historical behavior is LQ-4) |
| C6 | 3–5 | Event log: M0, A($1111), M1, B, A($2222) | Scenario |
| S1 | 3 | Harness view at LoadSeg: (SP) = E1 + 8 at S0 − 12; 4(SP) = 2; 6(SP) = MAIN's return address | 2.6 [INF] |
| S2 | 3 | At R2A: A7 = S0 − 6, (A7) = return into MAIN, 4(A7) = $1111. This is the same depth as in step 5's direct jump. | 2.6 [INF]; LK-4 |
| S3 | 3, 5 | After R2A returns, A7 = S0 | I-91 |
| S4 | 4, 8 | At R2B: A7 = S0 − 6 and the result space is at S0 − 2. After the call and pop, A7 = S0. | I-91 |
| S5 | 6 | After GetAppParms, A7 = S0, so 12 bytes were removed | I-91 [INF] |
| S6 | 7 | After UnloadSeg, A7 = S0, so 4 bytes were removed | I-91; SL-9 |
| S7 | Any trap in SC-1 | A2–A6 and D3–D7 are unchanged across UnloadSeg and GetAppParms. No other register is asserted. | I-94–95 |

### 7.1 Fixture B: nested loading from a non-main segment

Fixture B is Fixture A plus 'CODE' 3: header first-entry offset 24, count 1,
one procedure R3 with no parameters that appends event T. The table length is
32 and above-A5 is 64. R2A calls E3 + 2 before returning.

| Case | Expected | Basis |
| --- | --- | --- |
| C7 | At step 3 the trace shows LoadSeg for segment 2, then LoadSeg for segment 3 identified from E3 | II-60; LK-4 |
| C8 | At R3, A7 is 4 below R2A's A7 at its call, and (A7) is the return into R2A | 2.6 [INF] |
| C9 | R2A calls E2 + 2 while 'CODE' 2 is loaded: a direct jump to R2B with no LoadSeg | II-61 |
| C10 | R2A calls UnloadSeg(E3) after R3 returns: segment 3 is unloaded normally, since the caller is outside it | II-59 |

## 8. Unload and reload (U)

| Case | Setup | Expected | Basis |
| --- | --- | --- | --- |
| U1 | Step 7, routineAddr = E1 | E1 and E2 equal 'CODE' 0 bytes 24–39 exactly. E0 stays loaded. 'CODE' 2 is unlocked and flagged purgeable; 'CODE' 1 stays locked. | II-59, II-61; LK-5, LK-10 |
| U2 | routineAddr = E1 + 2 | As U1 | Contract 3.4 (any address inside a loaded entry) |
| U3 | routineAddr = R2B's code address inside the resident 'CODE' 2 | As U1 | 3.4; LQ-10 |
| U4 | routineAddr = E0 (main) | No change; an informational diagnostic | II-57 note; LK-9 |
| U5 | Repeat step 7 after U1 (E1 already unloaded) | No change and no diagnostic | II-57 says calling UnloadSeg for every segment "isn't harmful" |
| U6 | routineAddr = an address in the application globals | No change; a diagnostic | [ENG] 3.4 |
| U7 | R2A calls UnloadSeg(E1), from inside 'CODE' 2 | No change; a diagnostic; normal return with 4 bytes removed | II-59; section 8 consequences |
| U8 | MAIN calls UnloadSeg for E0, E1 and E2 at the end of a loop pass | E1/E2 as U1 (the second call is as U5); E0 as U4 | II-57 |
| U9 | Step 8 after U1 | One LoadSeg identifying E2. The existing 'CODE' 2 handle is relocked; no new handle is allocated. E1 and E2 are loaded with targets at the block's current address. R2B returns $BBBB. | II-59; LK-10 |
| U10 | Between steps 7 and 8, MAIN allocates enough that SPEC-0023's bounded compaction may move the unlocked block | As U9. Jump targets are checked against the master pointer observed after the reload, whether or not the block moved. | SPEC-0023; LK-10 |
| U11 | UnloadSeg with the auto-pop bit set, reached by a subroutine call to a trap word | As U1; control returns to the calling program and A7 is as after an ordinary call | I-89; LK-19 |
| U12 | In Fixture B, R3 calls UnloadSeg(E1), unloading the segment that called it | UnloadSeg completes as U1; no detection. The test asserts nothing about R3's later return. | II-57, SL-7 warning; LK-17 |

## 9. Application parameters (P)

| Case | Setup | Expected | Basis |
| --- | --- | --- | --- |
| P1 | Step 6 | The name buffer holds 9 then "Fixture A" in its first 10 bytes; bytes 10–255 still hold $EE | II-58; LK-18 |
| P2 | Step 6 | The word slot equals CurApRefNum and the long slot equals AppParmHandle and (A5 + 16) | II-58; LK-7 |
| P3 | Step 6 with a 32-byte buffer (the 8/24/84 STRING[31] shape) followed by sentinel bytes | The same 10 bytes are written and the sentinels are untouched | SL-9; LK-18 |
| P4 | GetAppParms with the auto-pop bit set, reached by a subroutine call to a trap word | As P1–P2; return to the calling program | I-89; LK-19 |
| P5 | A 31-character host name | 32 bytes written: the length byte and 31 characters | II-64; LK-18 |
| P6 | Host name of 32 characters or more | The host launch request is refused before launch | II-64 [ENG] |

## 10. Launch-space limits and CODE 0 acceptance (Q, M, W)

### 10.1 Space (Q)

ApplLimit = B − above − below − D (contract 2.4). LK-15 requires
ApplLimit ≥ Z + H. Sizes are even (LK-2), so the smallest shortfall is two
bytes.

| Case | Fixture A variant | Expected | Basis |
| --- | --- | --- | --- |
| Q1 | below = B − 56 − D − Z − H (exact fit) | Accepted; ApplLimit = Z + H | LK-15 |
| Q2 | below as Q1 + 2 | Refused, closest ID 25; snapshot unchanged (R1) | LK-15; section 8 |
| Q3 | below 256; above = B − 256 − D − Z − H; offset 32 | Accepted with the W1 warning; ApplLimit = Z + H. The table stays at A5 + 32 and ends at A5 + 56, far below BufPtr. | LK-2, LK-15 |
| Q4 | above as Q3 + 2 | Refused, closest ID 25 | LK-15 |
| Q5 | above = B − Z (A5 = Z) | Refused, closest ID 25 | LK-15 |
| Q6 | above = B + 2 (A5 would be below address 0) | Refused, closest ID 26 (arithmetic) | LK-1 |

Q3 and Q4 show that a declared above-A5 size counts against the space as much
as the below-A5 size does, as the lead requires.

### 10.2 Malformed CODE 0 (M)

Every case is refused before the heap reset, with closest ID 26 (II-364) and
the snapshot unchanged (R1). Values are changes to Fixture A's CODE 0.

| Case | Change | Rule | Basis |
| --- | --- | --- | --- |
| M1 | No 'CODE' 0 | Absent | II-364 ID 26 |
| M2 | 'CODE' 0 of 12 bytes | Shorter than 16 | LK-2 |
| M3 | 32 bytes with length 24 | Table truncated | LK-2 |
| M4 | length 0, above 32 | Zero-length table | 2.1 [INF]; LK-2 |
| M5 | length 20, above 52 | Not a multiple of 8 | 2.1 [INF] |
| M6 | offset 24, above 48 | Offset below 32 overlaps the parameters | 2.1 [INF] |
| M7 | offset 33, above 57 | Odd | II-364 ID 2 [INF]; LK-2 |
| M8 | offset $8000, above $8018 | Above $7FFE | LK-2; LQ-1 |
| M9 | above 48 with offset 32 and length 24 | above < offset + length | LK-2 |
| M10 | below 255 | Odd | LK-2 |
| M11 | above $FFFFFFF8 | Overflow | LK-1 |
| M12 | below $01000000 | Result outside the 24-bit space | LK-1 |
| M13 | length $FFFFFFF8 | 16 + length overflows before any read | LK-1 |

### 10.3 Accepted with a warning or silently (W)

| Case | Change | Expected | Basis |
| --- | --- | --- | --- |
| W1 | above 64 (8 bytes more than offset + length) | Accepted; warning; the table ends at BufPtr − 8 | LK-2; II-62 vs SL-13 [DIFF] |
| W2 | offset 40, above 64 | Accepted; warning; CurJTOffset = 40; entries at A5 + 40, 48, 56 | LK-2; SL-13 "for most applications" |
| W3 | below 0 | Accepted with no warning; CurStackBase = A5. The fixture's log moves to a heap block. | FA-3; LK-2 |
| W4 | below 8 | Accepted with no warning; no QuickDraw reservation is added | FA-3; LK-2 |
| W5 | 'CODE' 0 of 48 bytes (8 trailing bytes) | Accepted; warning; trailing bytes ignored, not copied | LK-2 |
| W6 | offset 34, above 58 | Accepted; warning, as W2. LK-2 asks only for an even offset; the lead may prefer to require a multiple of 8, which nothing documented requires. | LK-2 |

W3 and W4 record the lead's rule that a small below-A5 declaration is not by
itself proof that an application is invalid. Whether QuickDraw initialization
later fits is InitGraf's own span check, outside this plan.

## 11. Malformed segments and LoadSeg refusals (G)

Each case is a change to Fixture A, judged at the call that triggers LoadSeg
(step 3 unless stated). Expected for every G case unless stated:

- session ends with a refusal and the closest ID given;
- no jump-table entry changes;
- no new handle remains;
- the state table and retained copy are unchanged (R2).

| Case | Change | Closest ID | Basis |
| --- | --- | --- | --- |
| G1 | No 'CODE' 2 | 15 | II-364 |
| G2 | 'CODE' 2 of 2 bytes | 15 | 2.2 [INF] |
| G3 | Header first-entry offset 12 | 15 | 2.2 [INF]; LK-4 |
| G4 | Header first 8, count 3 (range past the table) | 15 | 2.2 [INF] |
| G5 | Header count 0 | 15 | LK-4 |
| G6 | Header first 16, count 1 (E1 outside) | 15 | LK-4 |
| G7 | E2's offset beyond 'CODE' 2's end; E1 valid | 15; E1 also unchanged, since all entries are preflighted | LK-4; 3.3 |
| G8 | E1's offset odd | 15 | I-87; LK-4 |
| G9 | E1's offset 2 under P = lit (inside the header) | 15. Under P = alt, offsets 0 and 2 are valid; see D2. | LK-3 |
| G10 | E1 pushes 0 | 15 | 2.2; LK-4 |
| G11 | E1 pushes $FFFF | 15 | LK-4 |
| G12 | E1 pushes 3; 'CODE' 3 exists with range [16, 24) | 15 | LK-4 |
| G13 | E1 pushes 3; no 'CODE' 3 | 15 | II-364 |
| G14 | 'CODE' 2's header claims first 0, count 3, including E0, which segment 1 already loaded | 15 | LK-4 state-table rule |
| G15 | MAIN calls E1 + 6 instead of E1 + 2, so the trap runs without the push | 15 when the application zone lies below $020000, as in the worked example: the word LoadSeg finds is the high half of MAIN's return address, so it names segment 0 or 1, neither of which owns E1. Detection is not guaranteed in other layouts. | LK-4 |
| G16 | MAIN pushes 2 and executes the LoadSeg trap itself | ClasSICK only; 'CODE' 2 not resident | II-60, SL-11; LK-16 |
| G17 | E1's trap word has the auto-pop bit set | As G16 | LK-19 |
| G18 | 'CODE' 2 of 32,770 bytes with valid offsets | **Accepted** with a warning; one of exactly 32,768 bytes gets no warning | II-55; LK-13 |
| G19 | MAIN fills the heap so that 'CODE' 2 cannot be allocated | 15; no partial handle | 3.3; section 8 |
| G20 | E0 pushes 2, and 'CODE' 2's header is first 0, count 3, so E0 belongs to segment 2. 'CODE' 1's header count is 0. | 26 at the first LoadSeg, before anything is loaded; LK-20 is checked before the range rules | II-62; LK-20 |
| G21 | Fixture A-lit run on a profile whose P was changed by data alone | The changed policy shows in L15. No code change was needed (process check) | LK-3 |

## 12. Exit, retained effects and scope (X, R, I)

### 12.1 Exit (X)

| Case | Setup | Expected | Basis |
| --- | --- | --- | --- |
| X1 | SC-1 ending 9a | Session ends EXIT_TO_SHELL. No fixture event after the trap. The application zone is released and no session handle stays reachable. | II-59; LK-8 |
| X2 | R2A calls ExitToShell while nested | As X1 | II-59 |
| X3 | SC-1 ending 9b | PC reaches V with A7 = CurStackBase; session ends RETURNED, a status distinct from X1 | LK-6, LK-8 (historical behavior is LQ-7) |
| X4 | ExitToShell with the auto-pop bit set | As X1 | LK-19 |
| X5 | FinderName set to arbitrary bytes before X1 | Same outcome; the first profile does not consult FinderName | LK-8 [ENG] |
| X6 | Relaunch after X1 or X3 | Snapshot identical to L16's | LK-8 |
| X7 | MAIN calls Launch (A9F2) with a valid A0 block | Session ends with a refusal diagnostic; no file is opened; nothing else changes | LK-11 |
| X8 | MAIN calls Chain (A9F3) | As X7 | LK-11 |

### 12.2 Retained effects (R)

The scope of each "no change" claim is the snapshot of section 3. No
whole-operation rollback is promised beyond these statements.

| Case | Situation | Expected | Basis |
| --- | --- | --- | --- |
| R1 | Any launch refusal (Q2, Q4–Q6, M1–M13) | The snapshot is byte-identical to the one taken before the launch request | Section 8 (validation before the heap reset) |
| R2 | Any LoadSeg refusal (G cases) | Entries, state table, retained copy and handle table are as they were before the call; earlier loads stay loaded. The session ends. | Section 8 |
| R3 | After C1, R2A faults (an unsupported instruction or the budget runs out) | 'CODE' 2 stays resident and locked; E1 and E2 stay loaded; the fault is reported under SPEC-0026/0027's rule | Section 8; SPEC-0026, SPEC-0027 |
| R4 | Harness fault injection makes the Finder-information allocation fail after the heap reset | Session ends with a reported launch failure; the previous state is not restored. Deferred if the harness cannot inject the fault. | Section 8 |
| R5 | U4, U6 or U7 | Only the 4-byte argument is removed and a diagnostic recorded | Section 8 consequences |

### 12.3 Interrupt level and scope (I)

These cases apply once the runtime runs guest interrupt or completion
routines; until then they are deferred.

| Case | Call made from a guest interrupt or completion routine | Expected | Basis |
| --- | --- | --- | --- |
| I1 | A call through unloaded E1 | Session ends before any change | III-211–212; LK-14 |
| I2 | UnloadSeg | As I1 | III-213; LK-14 |
| I3 | ExitToShell | As I1, with an interrupt-refusal status rather than EXIT_TO_SHELL | III-211; LK-14 |
| I4 | GetAppParms | Allowed, as P1–P2; it is not in Appendix B | III-211–213 [INF] |

## 13. Offset-base discriminator and gated probes (D, LO)

### 13.1 Fixture D (tests the policy setting only)

Fixture D is Fixture A with 'CODE' 2 rearranged. E1's routine offset is X
(even, at least 4). The segment holds:

- at byte X, a 4-byte control transfer to a routine that appends event LIT;
- at byte X + 4, a routine that appends event ALT.

| Case | Policy | Expected | Basis |
| --- | --- | --- | --- |
| D1 | P = lit | Event LIT | LK-3 |
| D2 | P = alt | Event ALT; offsets 0 and 2 are also accepted under alt (G9) | LK-3 |

Fixture D was designed so that the two readings give different results. That
makes it the right shape for a historical probe, but running it under ClasSICK
shows only which setting is in force.

### 13.2 Gated observation probes (not authorized)

Each probe would need the owner's go-ahead, a reference platform cleared as a
black box under the existing rules, and a fixture file whose construction is
itself not authorized by this plan. A result would describe that platform's ROM
and System version only. It would not establish January 1984 behavior unless
that exact platform is the one cleared.

| Probe | Question | Design |
| --- | --- | --- |
| LO-1 | AL-2 / LQ-2: offset base | Fixture D as an application file; record which event appears |
| LO-2 | AL-4 / LQ-5, LQ-6: entry state | A main segment that records every register, A7, the long at (A7), the parameter area and its globals at its first instruction |
| LO-3 | LK-7 basis: A5 + 16 | Compare the long at A5 + 16 with AppParmHandle |
| LO-4 | LQ-4: registers through LoadSeg | Fixture A's C5 with sentinels, comparing first and later calls |
| LO-5 | LQ-7: main returns | SC-1 ending 9b |
| LO-6 | LQ-14: direct LoadSeg | G16 |
| LO-7 | LQ-9: UnloadSeg from inside and on main | U4 and U7 |
| LO-8 | LQ-1: offset other than 32, above greater than 32 + length | W1 and W2 |

## 14. Traceability

| Item | Cases |
| --- | --- |
| LK-1 | M11–M13, Q6 |
| LK-2 | M2–M10, W1–W6, Q3 |
| LK-3 | E2, E6, G9, G21, D1–D2, L15 |
| LK-4 | E1, E7, C1, S1–S2, G3–G17 |
| LK-5 | L12, U1 |
| LK-6 | L13, E4, X3 |
| LK-7 | L7, P2, L17 |
| LK-8 | L8, X1–X6 |
| LK-9 | U4, U8 |
| LK-10 | U1, U9, U10 |
| LK-11 | X7, X8 |
| LK-12 | E5, C5 |
| LK-13 | G18 |
| LK-14 | I1–I4 |
| LK-15 | Q1–Q5, L5 |
| LK-16 | G16 |
| LK-17 | U12 |
| LK-18 | P1, P3, P5 |
| LK-19 | U11, P4, G17, X4 |
| LK-20 | G20 |
| LQ-1 | W1, W2, W6, M8, LO-8 |
| LQ-2 | D1–D2, LO-1 |
| LQ-4 | C5, LO-4 |
| LQ-5, LQ-6 | L8, L13, LO-2 |
| LQ-7 | X3, LO-5 |
| LQ-9 | U4, U7, LO-7 |
| LQ-10 | U1–U3 |
| LQ-14 | G16, LO-6 |
| LQ-15 | U12 |

Not covered, with the reason:

- Desk-scrap preservation across launch (II-60; I-454): it needs a scrap
  contract first.
- Stack-overflow detection (system error 28, II-18): no proposal in the
  contract draft.
- Document lists from the host and the Finder-information padding rule (II-56;
  ST-9): the first profile passes an empty list. When lists arrive, test a
  name of even length (one pad byte) and one of odd length (none).
- Buffer configurations other than 0 (LQ-8).
