# Forward map: from today's runtime to a bootable System 1 — research draft, 2026-10-14

Research draft prepared by Claude at the owner's request, for lead review. It is
not a specification or plan of record, assigns no stable identifiers, changes no
code and is not committed. Temporary labels:

- **XR-n**: forward risks;
- **XD-n**: design options that are worth deciding early;
- **XQ-n**: research-queue items;
- **OD-n**: owner decisions.

Purpose: look past the next contract (SPEC-0030's implementation) and map what
stands between the current runtime and:

- an application running on the hosted tier;
- an own-ROM boot to a usable shell on Snow;
- named January 1984-era applications.

It does not repeat:

- [mac128k-feasibility.md](mac128k-feasibility.md) for RAM and ROM budgets;
- [system-startup-obligations.md](system-startup-obligations.md) for the
  startup catalog delivered alongside this draft.

Checked repository state: `C:\Repos\ClasSICK-0.97` at HEAD `81259d2`.

- Tracked documents were read as they stand in the working tree: the roadmap,
  status, questions, SPEC-0018 and the Mini vMac admission review.
- That includes the lead's staged edits.
- Untracked research drafts were consulted only for their labels and scope.

## Sources

| Source | Use |
| --- | --- |
| **SRC-0071** *Inside Macintosh* I–III (1985), PDF = I+10 / II+568 / III+1003 | Chapter scope and every manual fact below |
| **SRC-0068** Promotional Edition (March 1985), chapter offsets as in the startup catalog | Edition checks, cited by chapter code and date |
| Mini vMac publisher documentation, "Hardware" page, `https://www.gryphel.com/c/minivmac/hardware.html`, read 2026-10-14 | Attributed publisher statements only (same publisher as SRC-0074) |
| Snow publisher documentation, `https://docs.snowemu.com/` and `https://docs.snowemu.com/print.html`, read 2026-10-14 | Attributed publisher statements only. The exact executable is cleared by SRC-0082 |

No emulator source, Apple code, ROM, disk image or excluded draft was used. One
web article about Macintosh floppies by an emulator developer was identified by
title only; its technical content was **not** read (XQ-3).

Labels in the manual-fact sense, as in earlier drafts: **[BOTH]**,
**[DOC85]**, **[DOCPE]**, **[DIFF]**, **[INF]**, **[ENG]**, **[OPEN]**.

## 1. Findings in short

1. **The one hard documentation gap on the own-ROM path is the floppy encoding.**
   - Both editions give the disk's logical geometry [BOTH] (II-211–212;
     DD-3–4): 800 sectors of 512 bytes, each with an address mark and a data
     mark, and 80 tracks in five 16-track speed groups of 12, 11, 10, 9 and 8
     sectors.
   - The 1985 book gives drive-line control, stepping, eject, the 60
     pulses-per-revolution tachometer and the sound-buffer speed signal
     [DOC85] (III-21, III-33–36).
   - Neither edition gives the IWM data/handshake protocol, the bit encoding,
     the mark formats, the checksums or the speed values (XR-1).

   Everything else the own ROM needs at hardware level has a documented
   register interface: video, sound, VIA, SCC, mouse, keyboard and clock
   (III-17–45).
2. **Snow is the only cleared platform on which an independent ROM can use the
   disk and mouse at all.**
   - Mini vMac's publisher says it "does not emulate the floppy drive hardware
     but instead patches the ROM with a replacement disk driver". It "does not
     emulate the mouse hardware", and instead pokes mouse data into the
     emulated computer's low memory.
   - Snow's publisher says Snow emulates hardware "rather than patching ROMs".
     It "supports sector, bitstream and flux image files", and its "Disable ROM
     validation" setting "allows for loading modified ROMs".
   - Snow's default absolute mouse mode "patches a couple of global variables"
     and is "unsuited for … non-original operating systems and ROMs". The
     relative mode is hardware emulation.

   The project's Snow trial already uses the relative hardware mouse. Single-
   platform dependence remains a risk (XR-2).
3. **Trap encoding caps where entry points can live** [INF from I-87; PA-6].
   - A table entry is a 15-bit word offset, so every trap target is within
     65,534 bytes of ROMBase or RAMBase.
   - A 128 KB ClasSICK ROM can only expose its first 64 KB to traps directly;
     the rest has to be reached through stubs.
   - This is a new layout constraint for TD-001 (XR-6, XD-2).
4. **The Resource Manager runtime is on the hosted critical path *before*
   segment loading.**
   - A loaded segment "has been read into memory by the Resource Manager and
     locked" (II-55; SL-3).
   - The application's resource file is opened at launch (I-112; RM-14).
   - So LoadSeg cannot be implemented on the SPEC-0024 reader alone (section
     4, path P1). A Resource Manager runtime draft is the next research
     item (XQ-1).
5. **The first visible text needs an original font.**
   - InitFonts runs at startup, and ROMFont0 holds the system font record
     handle [BOTH] (II-357, I-233; EH-3, FM-23).
   - The default application font is Geneva [BOTH] (II-390 "2 (Geneva)" as
     font number minus 1; OU-5).
   - Font assets are pending in the asset register.

   Font *metrics* shape application layout, so the font decision is a
   compatibility decision too (XR-5). A font-format draft is queued (XQ-2).
6. **SANE's normative reference is outside the eligible set.** II-405 sends
   assembly-language users to the *Apple Numerics Manual* "for … how to call
   the Floating-Point Arithmetic and Transcendental Functions routines" [DOC85].
   That manual is not an eligible source today (XR-7, OD-3).
7. **Copy-protected originals are a corpus risk, not just a disk risk** [INF].
   - Snow's publisher presents running original floppies "with the copy
     protection intact" as a benefit of hardware-level emulation.
   - Many period applications on owner media may need a hardware-exact disk
     path.
   - A ClasSICK Disk Driver written from II-211's logical description would
     not reproduce such schemes (XR-15).
8. **Nothing in the eligible set describes the Finder itself.** The manuals
   describe only what the Finder does *for applications*:
   - Finder information and signatures;
   - 'BNDL', 'FREF' and icon lists;
   - the hidden Desktop resource file;
   - ExitToShell.

   (III-7–12; II-55–59; ST-4, ST-8–9.) A ClasSICK shell can be fully original
   provided it honors these interfaces (XR-8).

## 2. Where the project stands (as read on 2026-10-14)

| Area | Implemented and verified | Contract only | Research drafts awaiting intake |
| --- | --- | --- | --- |
| Native PC | SPEC-0001–0016 lanes, B1/M0.1; B2 partial on the firmware image hash | — | — |
| 68000 execution | SPEC-0020 shared trap-address services; SPEC-0021 bounded interpreter and vector-10 bridge (observed on PC and Snow); SPEC-0022 guest memory execution | SPEC-0017 historical gateway (draft) | trap-convention-exceptions-draft |
| Guest calls and dispatch | SPEC-0025–0029: memory traps, bounded guest calls, patches, sessions, typed Toolbox dispatch, root-only hosted ExitToShell | — | callback catalog; re-entry audit |
| Memory Manager | SPEC-0023 bounded 32-object fixed-zone profile | SPEC-0030 heap lifecycle | memory-manager and heap-lifecycle drafts |
| Resources | SPEC-0024 resource-fork reader | — | resourcefork draft; RM runtime queued (XQ-1) |
| Launch | — | — | launch/segment drafts (lead review done) |
| Toolbox UI | — | — | QuickDraw (lead review done), Window Manager, event selection, packages and glue |
| Files | — | — | MFS format draft; MFS lead reviews |
| Own ROM | SPEC-0018 demonstrator: Snow cold starts, own vectors, scene, VBL and mouse | — | startup catalog (this round) |

## 3. Coverage matrix

"Source depth" describes what the eligible manuals provide:

- **API+data**: interface plus record and resource formats;
- **API**: interface only;
- **HW**: register-level hardware;
- **gap**: a needed part is undocumented.

Chapter starts are SRC-0071 printed pages.

| Subsystem (chapter) | Source depth | ClasSICK research | Spec / implementation | Milestone | Main forward gap |
| --- | --- | --- | --- | --- | --- |
| 68000 CPU, exceptions (Motorola; III-45) | ISA manual | trap-convention-exceptions | SPEC-0021/0022 bounded | M0.3 / M0.6 | Full ISA and exception coverage (R-009); 24-bit address behavior (Lo3Bytes, II-25; III-228) |
| Trap dispatch (I-87) | API+data | SPEC-0017 draft | SPEC-0020/0021/0029 | M0.6 | Table address (TD-003); reach limit (finding 3) |
| Memory Manager (II-7) | API+data | drafts + lead review | SPEC-0023; SPEC-0030 contract | M0.4 | Purging, growth, compaction, grow-zone callbacks |
| Segment Loader (II-53) | API+data | drafts + lead review | — | M0.6 | Needs the Resource Manager runtime first (finding 4) |
| Resource Manager (I-101) | API+data | fork drafts; runtime draft queued (XQ-1) | SPEC-0024 reader | M0.4 | Search chain, maps in memory, purge/preload |
| QuickDraw (I-135) | API+data; pixel rules partly prose | draft + lead review | — | M0.4 | Exact rasterization and region internals (R-006) |
| Font Manager (I-215) | API+data | — (XQ-2 queued) | — | M0.4 | Original fonts and metrics (XR-5) |
| Toolbox and OS Event Managers (I-241, II-65) | API | event selection, re-entry audit | — | M0.4 | Undocumented mouse globals (XR-4) |
| Window Manager (I-267) | API+data | draft | — | M0.4 | Original WDEF artwork |
| Control Manager (I-309) | API+data | — | — | M0.4 | Original CDEF artwork |
| Menu Manager (I-339) | API+data | — | — | M0.4 | Original MDEF and menu bar |
| TextEdit (I-371) | API+data | — | — | M0.4 | Word-break and caret details in prose only |
| Dialog Manager (I-397) | API+data | — | — | M0.4 | Alert stages, item lists |
| Desk Manager (I-435) | API | — | — | M0.4 | Original desk accessories (XR-13) |
| Scrap Manager (I-451) | API+data; scrap file "usually 'Clipboard File'" (I-457) | — | — | M0.4 | — |
| Toolbox Utilities, Package Manager, Binary-Decimal, International (I-465, I-481, I-487, I-493) | API+data | package and glue draft | — | M0.4 | — |
| Standard File, Disk Initialization (I-515, II-393) | API | package and glue draft | — | M0.4 / M0.5 | Disk Initialization needs the encoding to format (XR-1) |
| Floating-point and transcendental packages (II-403) | API outline; defers to the *Apple Numerics Manual* | — | — | M0.6 | Normative reference not eligible (XR-7) |
| File Manager (II-77) | API+data | MFS format draft, filename and MFS reviews | — | M0.5 | Write and allocation behavior; runtime calls |
| Printing Manager (II-145) | API | — | — | M0.7 | Printer drivers and protocols undocumented (XR-12) |
| Device Manager (II-173) | API+data | startup catalog | — | M0.4 | — |
| Disk Driver (II-209) | API; geometry only | startup catalog | — | M0.3 / M0.5 | **Encoding gap (XR-1)** |
| Sound Driver (II-221; III-20–22) | API+HW | — | — | M0.4 | Sound buffer shares disk speed control (III-21 warning) |
| Serial Drivers (II-243; III-22–25) | API+HW | — | — | M0.7 | SCC phase adjustment method (SQ-10) |
| AppleTalk (II-261) | API | — | — | — | PE chapter dated 1/31/85; no eligible evidence it belongs in a January 1984 profile (OD-5) |
| VBL Manager, System Error Handler, OS Utilities (II-347, II-355, II-367) | API+data | startup catalog | SPEC-0019 is native PC only | M0.3 / M0.4 | Startup alert wording and artwork (assets) |
| Finder interface (III-7) | API+data for signatures, bundles, icons | — | — | M0.4 | The Finder itself is undocumented (XR-8) |
| Hardware (III-15–45) | HW | feasibility study; SPEC-0018 | SPEC-0018 demonstrator | M0.3 | Floppy encoding (XR-1); SCC phase (SQ-10); memory test content (not needed) |

## 4. Critical paths

### P1 — first application on the hosted tier

The tier-1 interface list in
[first-application-interfaces.md](first-application-interfaces.md) bounds the
target. Proposed order, by dependency:

1. **SPEC-0030 implementation**, which the roadmap names as next.
2. **Resource Manager runtime** on the SPEC-0024 reader. This covers:
   - opening the application file at launch;
   - the search chain, application then system (I-103);
   - GetResource with ResLoad;
   - locked and purgeable attributes;
   - RsrcZoneInit at each launch (I-114).

   This precedes segment loading (finding 4).
3. **Launch and segments**: the adopted LK decisions, CODE 0 jump table, A5
   world and LoadSeg through the Resource Manager.
4. **QuickDraw core**: InitGraf, ports, rectangles and minimal regions.
5. **Font Manager and one original system font**. This is an asset gate (OD-2).
6. **Events, windows, menus**, then TextEdit and dialogs as the chosen first
   application needs them.

Exit evidence: one synthetic CODE application that opens a window, draws text
with the original font, handles a menu and quits through ExitToShell. Then the
lead can choose a named legally supplied application (R-014).

### P2 — own-ROM boot to a usable shell on Snow

1. SPEC-0018 demonstrator and trap gateway on Snow (done for the scoped
   services).
2. **Startup state without a disk**:
   - the startup catalog's SK-2 steps 1–9;
   - parameter RAM, the trap table, the system heap, events, VBL tasks and
     the unit table.

   This is all documented interface plus [ENG] choices.
3. **System resources**. Either:
   - read from a startup disk, which is blocked on XR-1; or
   - taken from a **ROM-resident resource image** (XD-1). That lets steps
     11–13 of SK-2 proceed without the encoding.
4. **Read-only MFS** on whatever block device step 3 provides (M0.5 read-only
   first).
5. **Shell**: an original launcher that builds Finder information and is the
   FinderName target (XR-8).
6. **Physical Macintosh** (roadmap gate): needs XR-1 resolved and SQ-10
   answered.

### P3 — named January 1984-era applications

These need everything in P1, plus:

- a lawful corpus (R-014);
- complete CPU behavior (R-009);
- a symptom catalog of undocumented dependencies (R-017; XR-4);
- SANE for numeric applications (XR-7);
- font metrics close enough for layout (XR-5);
- a disk path that can read the owner's original media (XR-1, XR-15).

## 5. Forward risks, ranked

| ID | Risk | Severity | Evidence | Mitigation and next step |
| --- | --- | --- | --- | --- |
| XR-1 | Floppy encoding and IWM protocol undocumented in eligible sources | **Critical** for own-ROM disk boot, physical Mac and Disk Initialization | II-211–212 and DD-3–4 give geometry only; III-33–36 give drive lines only | XQ-3 eligibility screen of published sources; XD-1 interim ROM-resident resources; owner decision OD-1 |
| XR-2 | Single cleared platform for own-ROM work | High | Mini vMac patches the ROM disk driver and injects mouse data into low memory (publisher). Snow is hardware-level, has ROM validation that can be disabled and a relative hardware mouse (publisher) | Keep Snow as primary; keep the physical-Mac gate. Never use Snow's absolute mouse mode for ClasSICK ROM trials |
| XR-3 | No source earlier than the March 1985 Promotional Edition (TD-003, R-001) | High | System1-sources record; all PE chapters but ST post-date January 1984 | Profile = documented behavior with edition deltas labeled; owner-authorized black-box observations only (startup catalog SO-1..3) |
| XR-4 | Applications reading undocumented globals: mouse state, internal manager fields | High for games and utilities | Appendix D lists CrsrThresh but no mouse position or button state (III-227); Mini vMac's publisher says the real mouse interrupt writes mouse movement into low memory | R-017 symptom catalog; reserve unlisted low-memory ranges as "unknown, keep zero" rather than reuse them |
| XR-5 | Original fonts change text metrics and therefore layout | High | System font required at startup (II-357); default application font Geneva (II-390); character widths are font data (I-228), so line breaks depend on them [INF] | XQ-2 font-format draft; asset decision OD-2 on metric-compatible originals; measure layout drift in tests |
| XR-6 | ROM capacity and trap reach | Medium-high | 64 KB reach per base (finding 3); feasibility study's ROM size question (TD-001) | XD-2 code-placement tiers; SK-4 build check |
| XR-7 | SANE normative reference not eligible | Medium-high for spreadsheets and BASIC-type applications | II-405 | OD-3; XQ-4 Gemini availability and eligibility screen; IEEE 754 as a fallback reference |
| XR-8 | No Finder specification | Medium | III-7–12 cover only the application side | Define a minimal original shell around the documented interfaces |
| XR-9 | Copy-protected originals | Medium (corpus scope) | Snow publisher statement; II-211's logical model | Exclude copy-protected titles from early corpus milestones; document as a known limitation |
| XR-10 | 24-bit address assumptions on a 32/64-bit host | Medium | Master pointer flags in the high byte; "the lock bit is also the sign bit" (II-25); Lo3Bytes $31A = $00FFFFFF (III-228) | Mask guest addresses to 24 bits in the interpreter profile; test flag-bit arithmetic |
| XR-11 | Timing-sensitive code | Medium | VBL 60.15 Hz (III-19); sound buffer low bytes drive disk speed (III-21) | Ticks fidelity first; cycle accuracy out of scope unless a corpus title needs it |
| XR-12 | Printing beyond the interface | Low-medium | II-145 chapter documents the Printing Manager, not printer protocols | Defer to M0.7; a "print to image" driver is a possible original design |
| XR-13 | Desk accessories must be original | Low-medium | Unit-table figures name Calculator, Alarm Clock, Key Caps, Puzzle, Note Pad, Scrapbook and Control Panel (II-192; DV-23) | Original desk accessories under the documented 'DRVR' interface; names per the asset dossier |
| XR-14 | AppleTalk scope | Low | Chapter dated 1/31/85 | OD-5 |
| XR-15 | Test-oracle weakness | Medium | No reference-system experiment authorized | Synthetic tests per drafts; Snow debugger on **own** images (XD-4); owner-authorized observations |

## 6. Design options worth deciding early

- **XD-1. ROM-resident system resource image (interim boot).** Place a
  ClasSICK-built resource map (DSAT, alert tables, the system font, cursors,
  patterns) in ROM. InitResources then opens it as the system resource file
  until a disk path exists. This is an original ClasSICK design, not a claim
  about the 1984 ROM. Its costs are ROM space (XR-6) and a second code path in
  the Resource Manager.
  - Benefit: P2 steps 3–5 and the welcome alert become reachable on Snow
    without XR-1.
  - Risk: the code path diverges from the disk-based System file. Mitigation:
    the same map format (SPEC-0024) and a read-only flag.
- **XD-2. Code-placement tiers.** Put each part where its access pattern fits:

  | Tier | Contents |
  | --- | --- |
  | ROM | Kernel, trap dispatcher and the managers every application uses. All trap entry points sit within the first 64 KB of ROM (SK-4) |
  | System heap | Patches, drivers and VBL tasks, within RAMBase + 64 KB |
  | System file | 'PACK' resources loaded on demand, as the Package Manager documents (I-481–484): Standard File, Disk Initialization, International, Binary-Decimal and, if adopted, SANE |

  Rarely used code then costs application-heap RAM only while it is in use,
  and ROM pressure drops. TD-001 can then be measured per tier.
- **XD-3. Disk strategy.** Three branches for OD-1:
  - **(a)** An eligible published source for the encoding is found and
    approved. Implement the Disk Driver at IWM level and run it on Snow sector
    images, then on hardware.
  - **(b)** No source is approved. Keep XD-1 for Snow and defer physical-
    floppy support. M0.5 MFS work continues on synthetic block devices.
  - **(c)** An owner-authorized black-box study of the IWM using
    ClasSICK-written test patterns on owner hardware. No Apple media or code.
    This needs a separate experiment authorization.
- **XD-4. Snow as test oracle for ClasSICK's own images.** The publisher
  documents:
  - A-line trap breakpoints;
  - system trap history;
  - bus-access breakpoints;
  - watchpoints with a Mac globals catalog;
  - a memory viewer.

  Used **only on ClasSICK's own ROM and disks**, these can check trap
  dispatch, startup-state values (the SK-1 record) and VBL behavior without
  instrumenting the ROM. Any use needs the owner's go-ahead under the existing
  VM/emulator gate.

## 7. Research queue

| ID | Item | Who | Blocks | State |
| --- | --- | --- | --- | --- |
| XQ-1 | Resource Manager runtime contract and test plan | Claude | P1 step 2 | Next. Both chapters extracted and compared; draft not yet written. Differences already found: SetResLoad(FALSE) suppresses preloading in I-118 but not in RM-21; GetIndResource with index ≤ 0 gives noErr in I-119 but resNotFound in RM-22; RM-1 records that SizeResource changed from INTEGER to LONGINT in the 11/28/84 draft |
| XQ-2 | Font Manager and visual resource formats (FONT, FWID, CURS, ICON, ICN#, PAT, PAT#) | Claude | P1 step 5; asset register | Queued |
| XQ-3 | Eligibility screen of published sources for the 400K floppy encoding and IWM protocol. One candidate, an emulator developer's article (`thomasw.dev/post/mac-floppy-emu`), is listed but unread because its derivation is unknown | Gemini (search), then owner and lead (eligibility) | XR-1, OD-1 | Prompt below |
| XQ-4 | Availability and eligibility of the *Apple Numerics Manual* and the IEEE 754 standard as SANE references | Gemini (search), owner | XR-7, OD-3 | Prompt below |
| XQ-5 | Menu Manager and Control Manager drafts and test plans | Claude | P1 step 6 | Next candidates |
| XQ-6 | TextEdit and Dialog Manager drafts | Claude | P1 step 6 | Later |
| XQ-7 | File Manager runtime (high- and low-level calls, VCB/FCB structures, startup-volume mount) | Claude | P2 step 4; M0.5 | Later |
| XQ-8 | Mouse, keyboard and clock hardware contracts from III-25–32 and III-36–38 for the own ROM | Claude | P2 step 2 | Ready (sources sufficient) |
| XQ-9 | Desk Manager and 'DRVR' desk accessory interface; an original desk-accessory set | Claude; owner for names | XR-13 | Later |
| XQ-10 | Shell obligations: Finder information construction, signatures, 'BNDL'/'FREF', Desktop file, ExitToShell target | Claude | P2 step 5; XR-8 | Later |
| XQ-11 | Low-memory map consolidation with trap-table placement (startup catalog SK-3) | Codex (lead) | P2 step 2 | Decision |
| XQ-12 | 68000 instruction and exception completeness matrix from the Motorola manual against the bounded interpreter | Claude | R-009; P3 | Ready |
| XQ-13 | Undocumented-dependency symptom catalog: which documented globals and routines period applications are likely to touch first | Claude, from the manuals only | R-017; XR-4 | Ready (scope with lead) |

## 8. Owner decisions

- **OD-1. Disk strategy.** Choose a branch of XD-3, (a), (b) or (c). In the
  meantime, authorize XD-1 as the Snow boot path.
- **OD-2. Font assets.** Decide on original fonts, and on whether to target
  metric compatibility with the documented system and application fonts. This
  ties to the asset dossier and R-016.
- **OD-3. SANE reference.** Decide whether to seek an eligible copy of the
  *Apple Numerics Manual*, use IEEE 754 alone, or defer floating point to M0.7.
- **OD-4. Names.** Choose the shell (FinderName target), the System file name,
  startup-alert wording and the desk-accessory names. This feeds startup
  catalog SK-8 and SK-9.
- **OD-5. AppleTalk.** Decide whether AppleTalk is in or out of the 0.97
  profile.
- **OD-6. Snow debugger on own images.** Allow it (XD-4) under the existing
  emulator gate.
- **OD-7. Black-box observations on owner hardware.** Authorize the startup
  catalog's SO-1..3, or decline them.

## 9. Gemini prompts for XQ-3 and XQ-4

Paste-ready. Each asks for a source screen, not for technical content.

**Prompt A, floppy encoding sources:**

> Find **published** documents that describe the Apple Macintosh 400K
> 3.5-inch floppy format at the bit and byte level: IWM register protocol, data
> encoding, address and data mark layout, checksums, and per-zone rotational
> speeds. For each candidate give title, author or publisher, date, how it was
> published (book, Apple technical note, patent, magazine, web), how the author
> obtained the information (published Apple material, independent measurement,
> ROM or software disassembly, emulator source), a stable URL or ISBN, and
> whether it is freely available. Do **not** summarize the technical content
> and do not quote code. Flag any source that says it was derived from
> disassembly, ROM analysis or emulator source. Output a table named
> `classick_floppy_format_sources.md`.

**Prompt B, numerics references:**

> Identify the publication history and availability of Apple's *Apple Numerics
> Manual* (editions, dates, ISBN, publisher). Identify the IEEE 754 standard
> edition contemporaneous with 1984 (title, date, publisher, how to obtain it).
> Also identify any published Apple document that specifies the calling
> interface of the Macintosh Floating-Point Arithmetic and Transcendental
> Functions packages. For each give bibliographic data and availability only;
> do not summarize algorithms. Output a table named
> `classick_numerics_sources.md`.

## Appendix A. Locator index

Generated from the citations above. Each entry gives the printed page, its PDF
page and the running head or footer printed on that page (for SRC-0068, the
chapter footer date is in parentheses). Ranges longer than seven pages list
their end pages only.

| Printed page | PDF page | Running head or footer printed on that page |
| --- | --- | --- |
| SRC-0071 I-87 | 97 | The Trap Dispatch Table |
| SRC-0071 I-101 | 111 | Contents |
| SRC-0071 I-103 | 113 | About the Resource Manager |
| SRC-0071 I-112 | 122 | Resource References |
| SRC-0071 I-114 | 124 | Resource Manager Routines |
| SRC-0071 I-118 | 128 | Resource Manager Routines |
| SRC-0071 I-119 | 129 | Resource Manager Routines |
| SRC-0071 I-135 | 145 | Contents |
| SRC-0071 I-215 | 225 | Chapter contents page: 7 THE FONT MANAGER |
| SRC-0071 I-228 | 238 | Format of a Font |
| SRC-0071 I-233 | 243 | Format of a Font |
| SRC-0071 I-241 | 251 | Chapter contents page: 8 THE TOOLBOX EVENT MANAGER |
| SRC-0071 I-267 | 277 | Chapter contents page: 9 THE WINDOW MANAGER |
| SRC-0071 I-309 | 319 | Contents |
| SRC-0071 I-339 | 349 | Chapter contents page: 11 THE MENU MANAGER |
| SRC-0071 I-371 | 381 | Chapter contents page: 12 TEXTEDIT |
| SRC-0071 I-397 | 407 | Chapter contents page: 13 THE DIALOG MANAGER |
| SRC-0071 I-435 | 445 | Chapter contents page: 14 THE DESK MANAGER |
| SRC-0071 I-451 | 461 | Chapter contents page: 15 THE SCRAP MANAGER |
| SRC-0071 I-457 | 467 | Scrap Manager Routines |
| SRC-0071 I-465 | 475 | Chapter contents page: 16 TOOLBOX UTILITIES |
| SRC-0071 I-481 | 491 | Contents |
| SRC-0071 I-482 | 492 | Page with little or no extractable text |
| SRC-0071 I-483 | 493 | About Packages |
| SRC-0071 I-484 | 494 | About Packages |
| SRC-0071 I-487 | 497 | Chapter contents page: 18 THE BINARY-DECIMAL CONVERSION PACKAGE |
| SRC-0071 I-493 | 503 | Chapter contents page: 19 THE INTERNATIONAL UTILITIES PACKAGE |
| SRC-0071 I-515 | 525 | Chapter contents page: 20 THE STANDARD FILE PACKAGE |
| SRC-0071 II-7 | 575 | Chapter contents page: 1 THE MEMORY MANAGER |
| SRC-0071 II-25 | 593 | Using the Memory Manager |
| SRC-0071 II-53 | 621 | Chapter contents page: 2 THE SEGMENT LOADER |
| SRC-0071 II-55 | 623 | Finder Information |
| SRC-0071 II-56 | 624 | Finder Information |
| SRC-0071 II-57 | 625 | Segment Loader Routines |
| SRC-0071 II-58 | 626 | Segment Loader Routines |
| SRC-0071 II-59 | 627 | Segment Loader Routines |
| SRC-0071 II-65 | 633 | Chapter contents page: 3 THE OPERATING SYSTEM EVENT MANAGER |
| SRC-0071 II-77 | 645 | Chapter contents page: 4 THE FILE MANAGER |
| SRC-0071 II-145 | 713 | Contents |
| SRC-0071 II-173 | 741 | Chapter contents page: 6 THE DEVICE MANAGER |
| SRC-0071 II-192 | 760 | The Structure of a Device Driver |
| SRC-0071 II-209 | 777 | Chapter contents page: 7 THE DISK DRIVER |
| SRC-0071 II-211 | 779 | About the Disk Driver |
| SRC-0071 II-212 | 780 | About the Disk Driver |
| SRC-0071 II-221 | 789 | Chapter contents page: 8 THE SOUND DRIVER |
| SRC-0071 II-243 | 811 | Chapter contents page: 9 THE SERIAL DRIVERS |
| SRC-0071 II-261 | 829 | Chapter contents page: 10 THE APPLETALK MANAGER |
| SRC-0071 II-347 | 915 | Chapter contents page: 11 THE VERTICAL RETRACE MANAGER |
| SRC-0071 II-355 | 923 | Chapter contents page: 12 THE SYSTEM ERROR HANDLER |
| SRC-0071 II-357 | 925 | About the System Error Handler |
| SRC-0071 II-367 | 935 | Contents |
| SRC-0071 II-390 | 958 | Summary of the Operating System Utilities |
| SRC-0071 II-393 | 961 | Contents |
| SRC-0071 II-403 | 971 | Contents |
| SRC-0071 II-405 | 973 | The Floating-Point Arithmetic Package |
| SRC-0071 III-7 | 1010 | Chapter contents page: THE FINDER INTERFACE |
| SRC-0071 III-8 | 1011 | Page with little or no extractable text |
| SRC-0071 III-9 | 1012 | Signatures and File Types |
| SRC-0071 III-10 | 1013 | Signatures and File Types |
| SRC-0071 III-11 | 1014 | Finder-Related Resources |
| SRC-0071 III-12 | 1015 | Finder-Related Resources |
| SRC-0071 III-15 | 1018 | Chapter contents page: 2 THE MACINTOSH HARDWARE |
| SRC-0071 III-17 | 1020 | Overview of the Hardware |
| SRC-0071 III-19 | 1022 | The Video Interface |
| SRC-0071 III-20 | 1023 | The Video Interface |
| SRC-0071 III-21 | 1024 | The Sound Generator |
| SRC-0071 III-22 | 1025 | The Sound Generator |
| SRC-0071 III-23 | 1026 | The SCC |
| SRC-0071 III-24 | 1027 | The SCC |
| SRC-0071 III-25 | 1028 | The Mouse |
| SRC-0071 III-32 | 1035 | The Keyboard and Keypad |
| SRC-0071 III-33 | 1036 | The Disk Interface |
| SRC-0071 III-34 | 1037 | The Disk Interface |
| SRC-0071 III-35 | 1038 | The Disk Interface |
| SRC-0071 III-36 | 1039 | The Disk Interface |
| SRC-0071 III-37 | 1040 | The Real-Time Clock |
| SRC-0071 III-38 | 1041 | The Real-Time Clock |
| SRC-0071 III-45 | 1048 | Summary |
| SRC-0071 III-227 | 1230 | Global Variables |
| SRC-0071 III-228 | 1231 | Global Variables |
| SRC-0068 DD-3 (9/18/84) | 975 | ABOUT THIS MANUAL |
| SRC-0068 DD-4 (9/18/84) | 976 | Disk Driver Programmer's Guida |
| SRC-0068 DV-23 (6/15/84) | 953 | THE STRUCTURE OF A DEVICE DRIVER |
| SRC-0068 EH-3 (9/26/84) | 1145 | ABOUT THIS MANUAL |
| SRC-0068 FM-23 (6/11/84) | 366 | FORMAT OF A FONT |
| SRC-0068 OU-5 (1/11/85) | 1162 | PARAMETER RAM |
| SRC-0068 PA-6 (1/22/85) | 104 | Programming in Assembly Language |
| SRC-0068 RM-1 (11/28/84) | 119 | MACINTOSH USER EDUCATION |
| SRC-0068 RM-14 (11/28/84) | 132 | Resource Manager Programmer's Guide |
| SRC-0068 RM-21 (11/28/84) | 139 | RESOURCE MANAGER ROUTINES |
| SRC-0068 RM-22 (11/28/84) | 140 | Resource Manager Programmer's Guide |
| SRC-0068 SL-3 (8/24/84) | 779 | ABOUT THIS MANUAL |
| SRC-0068 ST-4 (2/8/84) | 1206 | Structure of a Macintosh Application |
| SRC-0068 ST-8 (2/8/84) | 1210 | Structure of a Macintosh Application |
| SRC-0068 ST-9 (2/8/84) | 1211 | OPENING AND PRINTING DOCUMENTS FROM THE FINDER |
