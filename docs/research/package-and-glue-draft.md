# Package dispatch and library-only routines — research note, 2026-10-14

This is an untracked research note for lead review. It covers two kinds of
routine that a typed Toolbox dispatcher sees differently from ordinary traps:

- **Packages.** These enter through eight `_PackN` trap words, with a routine
  selector. They fill the gap listed in section 6 of
  `trap-convention-exceptions-draft.md`: "Package traps (_PackN, with routine
  selectors on the stack) … were not catalogued". They also extend entry D5 of
  `callback-catalog-draft.md`.
- **Routines marked [Not in ROM].** These are library code linked into the
  application, so the dispatcher never sees them. Several of them read or write
  low-memory globals, or ROM, directly.

Nothing here was implemented or executed. The labels (PG-…) are local; this
note assigns no stable IDs.

Checkout: HEAD `e6248a5f277f4acb914d23b9ae97827825bee774`, observed at the start of
this session. The link to the computer dropped partway through, so the note
reads no repository file beyond those already cited in earlier notes.

Sources are the copies verified earlier:

- SRC-0071, 1985 edition, SHA-256 `b65fe8ef…1d97`. Page mapping: I-n = PDF n + 10;
  II-n = PDF n + 568; III-n = PDF n + 1003.
- SRC-0068, Promotional Edition (PE), SHA-256 `92490207…b237`. Page mapping
  (PDF = page + offset), with each chapter's footer date:

  | Chapter | Prefix | Offset | Date |
  | --- | --- | ---: | --- |
  | Macintosh Packages | PK | 662 | 5/7/84 |
  | Assembly language | AL | 98 | 1/22/85 |
  | Toolbox Event Manager | EM | 375 | 11/19/84 |
  | TextEdit | TE | 532 | 1/14/85 |
  | Dialog Manager | DL | 564 | 7/6/84 |
  | Toolbox Utilities | TU | 645 | 11/13/84 |
  | Memory Manager | MM | 714 | 10/9/84 |
  | Segment Loader | SL | 776 | 8/24/84 |
  | OS Event Manager | OSEM | 792 | 11/19/84 |
  | File Manager | FS | 806 | 5/21/84 |
  | Printing Manager | PR | 887 | 6/11/84 |
  | Device Manager | DV | 930 | 6/15/84 |
  | Sound Driver | SN | 986 | 11/15/84 |
  | Vertical Retrace Manager | VR | 1132 | 6/15/84 |
  | OS Utilities | OU | 1157 | 1/11/85 |

◉ marks a page whose image I inspected. Other citations come from text
extraction, with the printed page headers and footers checked.

## 1. Results in short

1. **Six packages use six trap words.** _Pack2 to _Pack7 are A9E9 to A9EE
   (III-218; III-226). _Pack0 (A9E7) and _Pack1 (A9E8) are "reserved for future
   use" (III-226). _FP68K and _Elems68K are synonyms for _Pack4 and _Pack5
   (I-485; III-216). InitPack is A9E5 and InitAllPacks is A9E6. InitAllPacks
   "will already have been called when your application starts up" (I-484;
   PK-5). [BOTH]
2. **Each package identifies the routine from a word on the stack.**
   - Disk Initialization (2): even selectors 0–10.
   - Standard File (3): 1–4.
   - International Utilities (6): even selectors 0–16.
   - Binary-Decimal (7): 0–1.
   - The two floating-point packages (4 and 5) take a two-byte opword instead.
     Their interface is "fully documented in the Apple Numerics Manual", which
     is not among our sources (II-406/407).
   - Every selector value is the same in both editions (section 3).
3. **The Binary-Decimal routines combine conventions.**
   - Their arguments and results are in A0 and D0 (I-489–491; PK-20/21).
   - They are reached through a Toolbox-format word (A9EE), with a selector
     pushed on the stack.
   - This is a thirteenth register-based Toolbox-format case, beyond the twelve
     in the trap-convention note.
   - [OPEN] Who removes the selector word, and which other registers survive.
4. **Package code is Apple code stored in the system file** as 'PACK'
   resources (I-483; PK-4).
   - [INF] ClasSICK must provide packages natively or refuse them.
   - The manuals also tell applications to treat packages as resources. Early
     versions of the Transcendental Functions Package stay locked, so pre-3.1
     Lisa Pascal programs must unlock the handle that GetResource('PACK', 5)
     returns (II-407/408). The Disk Initialization chapter suggests reading
     PACK 2 with GetResource and HNoPurge (II-396).
   - So GetResource('PACK', n) needs a defined answer.
5. **The International Utilities Package calls code stored in a resource.**
   - International resource 1 ends with `localRtn`, "a routine for localizing
     string comparison" (I-500/501).
   - "The null localization routine consists of an RTS instruction" (I-503;
     PK-14).
   - No other part of its calling convention is documented. The PE says
     "Information on how to write your own localization routine is
     forthcoming" (PK-15).
   - Applications and documents may carry their own international resources
     (I-495). So this is a guest-code path that the re-entry audit's RA-P list
     lacks.
6. **Some package behavior is specified exactly enough to implement and test
   from the manuals.**
   - NumToString and StringToNum, including StringToNum's low-nibble rule:
     'CAT' converts to 314, I-490 ◉.
   - The string-comparison ordering rules (I-501/502).
   - The editions differ on spaces in StringToNum (section 5).
7. **[Not in ROM] marks library code linked into the program.**
   - "There are no trap macros for these routines (though they may call other
     routines for which there are trap macros)" (I-96).
   - The PE's January 1985 assembly chapter says the notation was "previously
     [Pascal only] or [No trap macro]" (AL-15). Older PE chapters still use
     those two forms.
8. **The dispatcher never sees thirty globals, one ROM location and
   one ROM entry point, but application code uses them.**
   - Library routines read or write the globals directly (table 6.2).
   - Environs reads "the word that's at an offset of 8 from the beginning of
     ROM".
   - Restart jumps into ROM at a fixed offset from ROMBase (II-385). Both are
     1985 only.
   - II-383 tells programmers they can detect a patched trap by comparing its
     address with ROMBase.
   - [INF] These locations must hold valid values whenever guest code runs, not
     only at trap boundaries.
9. **The Pascal interface routines for register-based Memory Manager traps
   keep their own result code.**
   - They "manufacture" noErr when the trap returns none, and store it "where
     it can later be accessed with MemError" (II-27).
   - The 1985 book names no global for that storage, and Appendix D lists none.
   - [INF] So MemError's state belongs to the linked library, not to
     ClasSICK's low-memory view.

## 2. The package mechanism

| Item | Documented fact | Source |
| --- | --- | --- |
| Storage | Packages are 'PACK' resources in the system resource file, "brought into memory only when needed" | I-483; PK-4 [BOTH] |
| IDs | dskInit 2, stdFile 3, flPoint 4, trFunc 5, intUtil 6, bdConv 7 | I-483, I-485; PK-4, PK-41 [BOTH] |
| Entry | The routine macros "aren't trap macros themselves; instead, they expand to invoke the trap macro _PackN … The package determines which routine to execute from the routine selector, an integer that's passed to it in a word on the stack." Example: SFPutFile pushes 1, then invokes _Pack3 | I-483/484; PK-4 [BOTH; the PE says "on the stack", not "in a word"] |
| Floating point | The FP and Transcendental macros "push a two-byte opword onto the stack and then invoke _FP68K (same as _Pack4)" or "_Elems68K (same as _Pack5)" | II-406/407 [1985 only; PE PK-4 says these packages "will be documented in a future draft"] |
| InitPack | "Enables you to use the package … (It gets a handle that will be used later to read the package into memory.)" | I-484; PK-5 [BOTH] |
| InitAllPacks | "As though InitPack were called for each one"; already called at application start | I-484; PK-5 [BOTH] |
| Trap words | InitPack A9E5, InitAllPacks A9E6, _Pack0 A9E7 and _Pack1 A9E8 reserved, _Pack2–_Pack7 A9E9–A9EE | III-217/218, III-226 |
| Loading | Each package chapter says the package is "automatically read into memory when one of its routines is called" | I-489, I-503, I-518; II-395, II-406, II-407 |

[INF] The routine selector sits on the stack above the Pascal parameters,
because the macro pushes it last. Neither edition says whether the package or
the caller removes it. Neither says what happens with an undefined selector.
[OPEN]

## 3. Routine selectors and conventions by package

Selector values come from each chapter's assembly note and summary. All of them
agree between the editions.

| Package (trap) | Selector | Routine | Convention | Source |
| --- | ---: | --- | --- | --- |
| Disk Initialization (_Pack2, A9E9) | 0 | DIBadMount(where: Point; evtMessage: LONGINT): INTEGER | Stack | II-396, II-400; PK-36 |
| | 2 | DILoad | Stack | II-396 |
| | 4 | DIUnload | Stack | II-396 |
| | 6 | DIFormat(drvNum: INTEGER): OSErr | Stack | II-398 |
| | 8 | DIVerify(drvNum: INTEGER): OSErr | Stack | II-398 |
| | 10 | DIZero(drvNum: INTEGER; volName: Str255): OSErr | Stack | II-399 |
| Standard File (_Pack3, A9EA) | 1 | SFPutFile(where; prompt; origName; dlgHook; VAR reply) | Stack | I-519; PK-25 |
| | 2 | SFGetFile(where; prompt; fileFilter; numTypes; typeList; dlgHook; VAR reply) | Stack | I-519, I-523 |
| | 3 | SFPPutFile(… , dlgID, filterProc) | Stack | I-523 |
| | 4 | SFPGetFile(… , dlgID, filterProc) | Stack | I-526 |
| Floating-Point (_Pack4 / _FP68K, A9EB) | opword | — | "Preserves all MC68000 registers … (except that the remainder operation modifies D0), but modifies the MC68000 CCR flags". Uses at most 200 bytes of stack | II-406 [1985 only] |
| Transcendental (_Pack5 / _Elems68K, A9EC) | opword | — | Preserves all registers; modifies CCR; at most 200 bytes of stack; calls the FP package | II-407 [1985 only] |
| International Utilities (_Pack6, A9ED) | 0 | IUDateString(dateTime; form: DateForm; VAR result) | Stack | I-504; PK-16 |
| | 2 | IUTimeString(dateTime; wantSeconds; VAR result) | Stack | I-505 |
| | 4 | IUMetric: BOOLEAN | Stack | I-505 |
| | 6 | IUGetIntl(theID): Handle — calls GetResource('INTL', theID) | Stack | I-505 |
| | 8 | IUSetIntl(refNum; theID; intlParam) — adds or replaces the resource in that file | Stack | I-506 |
| | 10 | IUMagString(aPtr, bPtr: Ptr; aLen, bLen: INTEGER): INTEGER | Stack | I-506 |
| | 12 | IUMagIDString(aPtr, bPtr: Ptr; aLen, bLen: INTEGER): INTEGER | Stack | I-507 |
| | 14 | IUDatePString(… , intlParam: Handle) | Stack | I-505 |
| | 16 | IUTimePString(… , intlParam: Handle) | Stack | I-505 |
| Binary-Decimal (_Pack7, A9EE) | 0 | NumToString: entry A0 = string pointer, D0 = number; exit A0 = string pointer | **Register, plus a stack selector** | I-489, I-491; PK-20 |
| | 1 | StringToNum: entry A0 = string pointer; exit D0 = number | **Register, plus a stack selector** | I-490 ◉, I-491; PK-21 ◉ |

Notes on the table:

- **No register boxes for the other packages.** [INF] Their routines follow the
  Pascal stack convention.
- **Spacing of selectors.** International Utilities and Disk Initialization use
  even selectors, while Standard File and Binary-Decimal number theirs
  consecutively. The manuals do not explain the difference.
- **Pascal-only comparison routines.** IUCompString and IUEqualString have no
  selector. They are [Not in ROM] Pascal routines that "eventually call"
  IUMagString and IUMagIDString (I-506/507; PK-18, marked [Pascal only]).

## 4. What packages depend on

**Standard File** (I-517–528):

- **Code it reads and calls.**
  - It reads the Disk Initialization Package when a disk is ejected (I-518).
  - It calls the application's dlgHook immediately after each ModalDialog call
    (I-522).
  - It calls fileFilter "for each file", passing GetFileInfo's parameter block
    (I-524).
  - It passes filterProc to ModalDialog (I-523).
  - These are guest-code paths; compare callback-catalog D-entries.
- **Dialog and alert resources.**
  - Dialog templates: −3999 (put) and −4000 (get). Applications may substitute
    their own at the same IDs (I-521; PK-28).
  - Alerts: −3994 to −3997 (I-523).
  - ModalDialog reports a null event as the "fake" item 100. Disk-inserted
    events also look like null events (I-522).
- **The SFSaveDisk global ($214).**
  - "If you set the global variable SFSaveDisk to the negative of a volume
    reference number, Standard File will use that volume" (I-519;
    III-230). [1985 only; not found in the PE]

**Disk Initialization** (II-395–399):

- **One dialog.** It uses a single dialog "with only some of them visible at
  one time" (II-395).
- **DILoad and DIUnload.**
  - DILoad makes the package and its dialog unpurgeable.
  - DIUnload makes them purgeable.
  - Standard File calls both (II-395/396).
- **DIBadMount.**
  - It ejects and returns the code for extFSErr, memFullErr, nsDrvErr,
    paramErr and volOnLinErr.
  - It offers to initialize for ioErr, badMDBErr and noMacDskErr.
  - It returns 1 for Eject, and 2 when the drive already holds a mounted
    volume. Otherwise it returns a low-level disk error or MountVol's result
    (II-396–398).

**International Utilities** (I-495–507):

- **Resources it reads.**
  - It reads 'INTL' 0 and 1 through the Resource Manager. The package and its
    resources take "about 2K bytes" (I-503).
  - "Routines in other packages, in desk accessories, and in ROM also access
    the international resources" (I-495). [OPEN] Which ROM routines.
- **localRtn.** This is executable code inside INTL 1, called during string
  comparison. Its declared type is "INTEGER … actually may be longer than one
  integer" (I-500). Only the null routine (RTS) is described (I-503; PK-14).

**Floating-point packages.**

- Early Transcendental packages lock themselves when read and stay locked.
  Programs built with pre-3.1 Lisa Pascal must unlock PACK 5 themselves
  (II-407/408).
- Interface details are in the Apple Numerics Manual, which we do not have.

## 5. Behavior precise enough to specify

**NumToString** (I-489; PK-20):

- A leading minus sign for negative values.
- Leading zeroes suppressed; zero produces '0'.

**StringToNum** (I-490 ◉; PK-21 ◉):

- An optional leading plus or minus sign.
- The magnitude is converted modulo 2^32, and negated if the string begins with
  a minus sign. The documented examples:
  - '2147483648' converts to −2147483648;
  - '4294967295' converts to −1;
  - '−4294967295' converts to 1.
- Characters are not checked. The low four bits of each character are used as
  the digit, so '2:' converts to 30 and 'CAT' to 314.
- **Edition difference on spaces:**
  - 1985: "Spaces are treated as zeroes".
  - PE: "Leading spaces before the first digit are treated as zeroes".

  The masking rule gives every space the value 0 anyway. The PE wording leaves
  embedded spaces unstated. [DIFF, images checked]

**String comparison** (I-501/502; PK-12/13):

- Characters are ranked in a two-dimensional table: primary rows and a
  secondary order within each row.
- The secondary order applies only when the primary comparison is equal.
- A longer string is greater than its prefix, and this takes precedence over the
  secondary order.
- A ligature equals its two-letter expansion in the primary order and is greater
  than it in the secondary order.
- IUEqualString and IUMagIDString ignore the secondary order. They return 0 for
  equal strings and 1 otherwise. IUCompString and IUMagString return −1, 0 or 1.
- Figure 6 gives the full ranking. Localization through `localRtn` modifies the
  built-in ordering, for example for Germany and Great Britain (I-503).

**IUMetric** "simply returns the value of the corresponding field in
international resource 0" (I-504).

## 6. Routines marked [Not in ROM]

### 6.1 What the notation means

- I-6: "Routines marked with this notation are not part of the Macintosh ROM.
  Depending on how the interfaces have been set up … these routines may or may
  not be available."
- I-96 adds: "There are no trap macros for these routines (though they may call
  other routines for which there are trap macros). Some of them were created
  just to allow Pascal programmers access to assembly-language information …
  Others, however, contain code that's executed before a trap macro is
  invoked."
- II-383 gives two examples: "FSOpen eventually invokes _Open, and IUCompString
  invokes the macro for IUMagString".
- In the PE:
  - The notation appears as [Not in ROM], [Pascal only] or [No trap macro].
  - AL-15 (1/22/85) says the first replaced the other two.
  - OU-9 repeats the change.

[INF] When an application was linked with these routines, their code is part
of the application. ClasSICK sees only the traps they call and the memory they
touch.

### 6.2 Library routines that touch system state directly

Addresses come from Appendix D (III-227–231).

| Routine | State it uses | Address | Access | 1985 | PE |
| --- | --- | --- | --- | --- | --- |
| GetDblTime | DoubleTime | $2F0 (long) | Read | I-260 | EM-24/25 |
| GetCaretTime | CaretTime | $2F4 (long) | Read | I-260 | EM-25 [No trap macro] |
| TEScrapHandle / TEGetScrapLen | TEScrpHandle / TEScrpLength | $AB4 / $AB0 | Read | I-389 | TE-24 |
| TESetScrapLen | TEScrpLength | $AB0 | Write | I-390 | TE-24 |
| TEFromScrap / TEToScrap | Desk scrap ↔ TextEdit scrap; the assembly route goes through InfoScrap/PutScrap and these two globals | — | Read/write | I-389 | TE-23 |
| SetWordBreak / SetClikLoop | The edit record's wordBreak / clikLoop fields; installs "a special routine that calls" the Pascal routine | Record field | Write | I-390 | Not found; the PE uses fixed names PasWordBreak / PasClikLoop |
| SetDAFont | DlgFont | $AFA (word) | Write | I-412 | DL-19 [Pascal only] |
| DlgCut / DlgCopy / DlgPaste / DlgDelete | The dialog record's editField and textH fields, then TextEdit | Record fields | Read | I-418 | DL-26/27 |
| GetAlrtStage | ACount (ANumber also documented) | $A9A / $A98 | Read | I-422 | DL-32 |
| ResetAlrtStage | ACount := −1 | $A9A | Write | I-423 | DL-32 |
| ScreenRes | ScrHRes / ScrVRes | $104 / $102 | Read | I-473 | Not found |
| GetApplLimit | ApplLimit | $130 | Read | II-29 | Not found |
| SystemZone / ApplicZone | SysZone / ApplZone | $2A6 / $2AA | Read | II-32 | MM-31/32 [No trap macro] |
| GZSaveHnd | GZRootHnd | $328 | Read | II-43 | MM-46 |
| TopMem | MemTop | $108 | Read | II-44 | MM-47 |
| CountAppFiles / GetAppFiles / ClrAppFiles | Finder information through AppParmHandle; ClrAppFiles sets a file type to 0 | $AEC | Read/write | II-57/58 | SL-7/8 (the PE text also spells it "ClearAppFiles") |
| SetEventMask | SysEvtMask | $144 (word) | Write | II-70 | OSEM-7 |
| GetEvQHdr | EventQueue | $14A (10 bytes) | Address | II-71 | OSEM-8 |
| GetFSQHdr / GetVCBQHdr / GetDrvQHdr | FSQHdr / VCBQHdr (DefVCBPtr $352 also named) / DrvQHdr | $360 / $356 / $308 | Address | II-125/126/128 | FS-58/60/63 [Pascal only] |
| PrError / PrSetError | PrintErr. "You shouldn't, however, store into this variable if it already contains a nonzero value" | $944 (word) | Read/write | II-161 | PR-23 [Pascal only] |
| StopSound | KillIO, and CurPitch := 0 for the square-wave synthesizer | $280 | Write | II-232 | SN-15 |
| GetSoundVol / SetSoundVol | Low three bits of SdVolume | $260 (byte) | Read/write | II-232/233 | SN-15/16 |
| GetVBLQHdr | VBLQueue | $160 | Address | II-352 | VR-7 [Pascal only] |
| GetDateTime / GetTime | Time | $20C (long) | Read | II-378, II-380 | OU-14/16 |
| GetSysPPtr | SysParam (low-memory copy of parameter RAM) | $1F8 (20 bytes) | Address | II-381 | OU-18 |
| Environs | The word at ROMBase + 8: "$00xx for the Macintosh 128K or 512K and $xxFF for the Macintosh XL, where xx is the ROM version number (between 1 and $FE)" | ROMBase $2AE | Read ROM | II-385 | Not found |
| Restart | Restarts by jumping into ROM at a fixed offset from ROMBase (assembly note) | ROMBase $2AE | Jump into ROM | II-385 | Not found |
| SetUpA5 / RestoreA5 | CurrentA5; saves and restores A5 | $904 | Read | II-386 | Not found (as recorded in callback-catalog G7) |
| GetDCtlEntry | Device control entry handle "from the unit table" | UTableBase $11C | Read | II-190 | Not found; the PE has GetDCtlQHdr instead (DV-24, [Pascal only]) |
| MemError | The result stored by the Pascal interface routines (II-27) | Not documented | Read | II-44 | MM-48 [No trap macro] |

Related findings:

- **SFSaveDisk ($214).** No routine sets it; the application writes it and
  Standard File reads it (section 4).
- **GZCritical.** The PE Memory Manager also has `GZCritical: BOOLEAN [No trap
  macro]` (MM-46). It reports whether the Memory Manager "critically needs
  space". It is not in the 1985 book.

### 6.3 Library routines that wrap traps or packages

These add no state of their own that the documents describe. ClasSICK sees the
calls they make.

- **File Manager high-level routines** (II-89–97). Examples: FSOpen, OpenRF,
  FSRead, FSWrite, SetFPos, GetEOF, Allocate, FSClose, Create, GetFInfo,
  SetFInfo, SetFLock, RstFLock, Rename, FSDelete, GetVInfo, GetVol, SetVol,
  FlushVol, UnmountVol, Eject. "FSOpen eventually invokes _Open" (II-383).
- **Device Manager high-level routines** (II-178/179): OpenDriver, CloseDriver,
  FSRead, FSWrite, Control, Status, KillIO.
- **Disk, Sound and Serial Driver routines** (II-214/215, II-231–233,
  II-249–253). They are documented as equivalent Control, Status, Write or
  KillIO calls. Examples:
  - StartSound is "a Device Manager Write call with ioRefNum = −4" (II-231);
  - SerSetBuf is "a Control call with csCode = 9" (II-251).
- **AppleTalk Pascal interface** (II-275–303). The 1985 book marks it
  [Not in ROM]; it is a 1985 subsystem.
- **Printing Manager** (II-157–163): "There are no trap macros for these
  routines" (II-157).
- **Others:**
  - GetIndString and GetIndPattern call GetResource('STR#') and
    GetResource('PAT#') (I-468, I-473; TU-4, TU-10).
  - IUCompString and IUEqualString use Pack6 selectors 10 and 12.
  - GetTime and SetTime use Secs2Date, Date2Secs and SetDateTime (II-380).
  - MaxApplZone (II-30) has no assembly equivalent: assembly programmers must
    "call this Pascal procedure". MoveHHi (II-44) has no trap either.

## 7. Consequences for ClasSICK [INF / engineering]

- **PG-O1. Package dispatch records.**
  - Give each (package, selector) pair its own typed record, as SPEC-0029 does
    for traps:
    - arguments;
    - result;
    - convention (stack, or register plus stack selector);
    - completion kind;
    - which side removes the selector.
  - Refuse an undefined selector, or a reserved _Pack0/_Pack1, explicitly
    before any effect. That is a ClasSICK choice; the manuals are silent.
- **PG-O2. Support in stages.**
  - **First:** Binary-Decimal. It needs only CPU registers and guest memory, and
    I-489/490 documents its behavior fully.
  - **Next:** International Utilities, once ClasSICK has original INTL 0 and 1
    data. The system file's international resources are Apple data, which the
    asset-replacement work must cover.
  - **After Dialog Manager and File Manager contracts exist:** Standard File and
    Disk Initialization.
  - **Refuse:** FP68K and Elems68K, because we have no source for their opword
    interface.
- **PG-O3. localRtn.**
  - With ClasSICK's own INTL 1, the routine can be a native no-op.
  - If an application or document supplies INTL 1 (I-495), its localRtn is
    guest code. Refuse the comparison routines then, until a contract exists.
  - Add this as a re-entry path, next to RA-P12–P16.
- **PG-O4. GetResource('PACK', n).** Decide what this returns. It could be a
  ClasSICK-owned, non-executable placeholder handle, so that HUnlock and
  HNoPurge sequences (II-396, II-407/408) succeed. Or it could be "not found",
  with that consequence documented.
- **PG-O5. Values that must stay valid while guest code runs.** Treat table 6.2's
  globals, plus SFSaveDisk, as a class in the low-memory view whose
  values must be correct whenever guest code runs.
  - **ROMBase** must name a ClasSICK-owned region. That region's word at +8
    must be a value ClasSICK chooses and documents. It must not claim to be an
    Apple ROM version.
  - **The Restart target** must lead to a defined ClasSICK outcome, such as
    ending the session.
- **PG-O6. Trap addresses and ROMBase.** II-383 tells applications that a trap
  address below ROMBase means a patch. Check SPEC-0020 and SPEC-0027's address
  model against that comparison, so that unpatched ClasSICK routines do not
  look patched.
- **PG-O7. MemError.** Memory Manager traps called through register glue need
  correct D0 results and condition codes. The glue keeps MemError's value
  itself (II-27), so ClasSICK needs no global for it.

## 8. Open questions

| Label | Question | Sources that stop short |
| --- | --- | --- |
| PG-Q1 | Who removes the selector word: the package or the caller? This includes the register-based Binary-Decimal routines | I-483/484, I-489 |
| PG-Q2 | What an undefined selector does, and what calling _Pack0 or _Pack1 does | I-483; III-226 |
| PG-Q3 | Which registers, other than the documented ones, survive the Disk Initialization, Standard File, International Utilities and Binary-Decimal packages. II-406/407 answers this only for FP and Transcendental | Package chapters |
| PG-Q4 | localRtn's calling convention: inputs, outputs, registers | I-500/501, I-503; PK-14/15 |
| PG-Q5 | Where InitPack keeps "a handle that will be used later", and what happens when a PACK resource is missing | I-484 |
| PG-Q6 | Which ROM routines read the international resources | I-495 |
| PG-Q7 | The opword interface of _FP68K and _Elems68K | II-406/407; Apple Numerics Manual not available |
| PG-Q8 | Whether StringToNum treats embedded spaces as zero digits (1985 wording) or describes only leading spaces (PE wording) | I-490 ◉; PK-21 ◉ |
| PG-Q9 | What the Restart routine's ROM entry does, beyond "restarts the system" | II-385 |

## 9. Suggested follow-ups to existing drafts

These are suggestions for the lead; none of them was applied.

- **trap-convention-exceptions-draft section 3:** add NumToString and
  StringToNum through _Pack7 (A9EE) as a register-plus-stack-selector case.
- **trap-convention-exceptions-draft section 6:** replace the "not
  catalogued" item with a pointer to this note.
- **callback-catalog-draft D5:** add the selector tables, Standard File's
  dlgHook, fileFilter and filterProc, and localRtn as resource-supplied code.
- **application-reentry-audit-draft:** add localRtn, and Standard File's three
  hooks, as re-entry paths reached from _Pack6 and _Pack3.
- **system1-low-memory.md:** mark table 6.2's globals as read or written
  directly by linked library code, and SFSaveDisk as written by applications.
  Record ROMBase+8 and the Restart entry as ROM-region obligations.

## 10. Exposure

I read package chapters, routine headings, assembly-language notes, summaries
and Appendix C/D listings in SRC-0071 and SRC-0068. Several pages include
illustrative code: the INTL access example (I-505) and the PACK 5 unlock
sequence (II-408). I used none of it, and this note describes those pages only
in prose. No Apple implementation, ROM, binary, disassembly or SRC-0070
material was used. No emulator or reference run was made.
