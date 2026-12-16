# System startup obligations — research catalog, 2026-10-14

Research draft prepared by Claude at the owner's request, for lead review. It is
not a specification, assigns no stable identifiers, changes no code and is not
committed. Temporary labels: **SQ-n** for open questions, **SK-n** for proposed
engineering decisions and **SO-n** for observations that would need separate
authorization. There is no companion test plan; section 11 describes acceptance
checks only.

Scope: every obligation that the eligible manuals place on the *system* between
power-on and the first instruction of an application's main segment, and what
each later launch resets or keeps. The aim is one checklist that both ClasSICK
delivery tiers can be measured against:

- the **hosted launch tier**, where the hosted runtime starts a 68000 CODE
  application, as ordered by the [68000 runtime plan](../development/m68k-runtime-plan.md);
- the **own-ROM boot tier**, where the SPEC-0018 demonstrator grows into a
  System 1 startup on Snow and, later, on hardware.

Two subjects are cross-referenced rather than repeated:

- Segment Loader launch details (the A5 world, jump table, Finder information
  and LoadSeg) are in [launch-segment-contract-draft.md](launch-segment-contract-draft.md)
  and its [lead review](launch-segment-lead-review.md).
- Heap retirement is SPEC-0030.

Checked repository state: `C:\Repos\ClasSICK-0.97` at HEAD `81259d2`
(2026-10-14 11:25 -0400). Tracked documents were read as they stand in the
working tree, including the lead's staged edits to the roadmap and status
pages. No file was modified.

## Sources, identity and labels

| Source | Identity | Mapping |
| --- | --- | --- |
| **SRC-0071**, *Inside Macintosh* I–III (1985) | 19,245,372 bytes; SHA-256 `b65fe8ef…1d97`; 1,284 pages | I-n = PDF n+10; II-n = PDF n+568; III-n = PDF n+1003 |
| **SRC-0068**, Promotional Edition (March 1985) | 53,888,388 bytes; SHA-256 `92490207…b237`; 1,326 pages | Per chapter, below |

Promotional Edition chapters used. PE page n is PDF page n plus the offset
shown; dates are the chapter footers.

| Code | Chapter (footer date) | PDF offset | Code | Chapter (footer date) | PDF offset |
| --- | --- | --- | --- | --- | --- |
| RO | Road Map (9/10/84) | 5 | FL | File Manager (5/21/84) | 806 |
| PA | Programming in Assembly Language (1/22/85) | 98 | PR | Printing Manager (6/11/84) | 887 |
| RM | Resource Manager (11/28/84) | 118 | DV | Device Manager (6/15/84) | 930 |
| FM | Font Manager (6/11/84) | 343 | DD | Disk Driver (9/18/84) | 972 |
| EM | Toolbox Event Manager (11/19/84) | 375 | SN | Sound Driver (11/15/84) | 986 |
| PK | Packages (5/7/84) | 662 | AM | AppleTalk Manager (1/31/85) | 1029 |
| MM | Memory Manager (10/9/84) | 714 | VR | Vertical Retrace Manager (6/15/84) | 1132 |
| SL | Segment Loader (8/24/84) | 776 | EH | System Error Handler (9/26/84) | 1142 |
| OE | OS Event Manager (11/19/84) | 792 | OU | OS Utilities (1/11/85) | 1157 |
| ST | Structure of a Macintosh Application (2/8/84) | 1202 | SM | Scrap Manager (1/31/85) | 627 |

Labels: **[BOTH]**, **[DOC85]**, **[DOCPE]**, **[DIFF]**, **[INF]**, **[ENG]**,
**[OPEN]**, as in earlier drafts. Appendix A lists every cited printed page
with its PDF page and section heading.

Edition caveats:

- Every PE chapter used is dated after January 1984, except ST (2/8/84).
- The 1985 book describes the May 1984 System file.
- Neither edition proves January 1984 behavior.
- Volume III's hardware chapter (III-15–45) has no counterpart in SRC-0068, so
  hardware power-on facts are single-source.

No Apple code, resource, ROM, emulator source or excluded draft was used.

Method:

- I searched both extracted texts for start-up, startup, starts up, system
  startup and boot, and read about 170 passages in the 1985 book and 85 in the
  PE in context.
- Page images were checked for the two places where OCR was doubtful: the PE
  system-heap sizes (MM-4, PDF 718) and the PE parameter-RAM default table
  (OU-5, PDF 1162).
- The PE printed page for PDF 116 is taken as PA-18. Its OCR running header
  reads "19", but PDF 115 is PA-17 and PDF 117 is PA-19.

## 1. Findings in short

1. **Neither edition gives a startup sequence; only outcomes are documented.**
   The ordered exceptions are:
   - III-42's hardware steps;
   - "system resource file opened as part of Resource Manager initialization"
     (I-103; RM-4).

   Manager initialization order is therefore [OPEN] (SQ-1) and has to be
   chosen from dependencies (SK-2).
2. **Startup parameters are read from the disk before the system that reads
   disks exists** [INF]:
   - The system heap's initial size, the event queue capacity and the number
     of open files come from the startup blocks (II-9, II-120, I-246; EM-7).
   - The Disk Driver that would normally read them allocates its variables in
     that system heap (II-212).
   - III-42 resolves this only as "the first two sectors … are read in and the
     normal disk load begins".

   So a ClasSICK boot needs a primitive pre-manager read of blocks 0–1 (SK-2,
   SQ-5).
3. **The low 2,816 bytes are system globals and the system heap follows
   immediately** [BOTH] (II-19 Figure 9, II-20; MM-15). That puts the system
   heap at $B00 [INF].
   - The PE adds that the 2,816 bytes also hold the trap dispatch table
     [DOCPE].
   - The table's address is in neither edition (TD-003, SQ-3).
4. **Trap table encoding limits where entry points may live** [INF from I-87;
   PA-6]. Each entry is a 15-bit **word** offset from ROMBase or RAMBase.
   Every trap target must therefore lie within 65,534 bytes above its base:
   - Every ROM routine reached through the table must sit in the first 64 KB
     of ROM.
   - Every RAM patch must sit in the first 64 KB of the system heap.

   This bears directly on the 64 KB versus 128 KB ROM question in TD-001
   (SK-4).
5. **System heap size differs by edition** [DIFF]: 16.75K on a 128K machine and
   48K on a 512K or XL (II-9), against 16.5K and 46K on a 512K or a Lisa (MM-4,
   image checked). Only the 1985 book says that the size comes from the startup
   information (II-9 note). SQ-17.
6. **The startup information block has no published format.** The manuals name
   its contents:
   - the event queue capacity, the initial system heap size and the number of
     open files (II-120);
   - the file-control-block buffer size (II-126);
   - the logical blocks are "zero if not a startup disk" [BOTH] (II-120
     Figure 6; FL-53 Figure 6).

   EM-7 says, "No more information is given there yet". ClasSICK must define
   its own format (SK-5).
7. **The event queue holds 20 events and discards the oldest** [BOTH] (I-245–246;
   EM-7). The system event mask starts as everyEvent − keyUpMask [BOTH]
   (I-254; OE-7).
8. **The system VBL task list grows between editions** [DIFF]:
   - The 1985 book lists six tasks, including keyboard reset every 32
     interrupts (II-349).
   - The 6/15/84 VR chapter lists five, with no keyboard task, and a
     stack-and-heap collision check (VR-3–4).
9. **Startup opens exactly two drivers by name, the Sound Driver and the Disk
   Driver** [BOTH] (II-176–177; DV-5).
   - AppleTalk's .MPP also opens at startup when port B is free and configured
     [BOTH, PE 1/31/85] (II-272, II-304; AM-15, AM-54).
   - The ROM serial drivers wait for an application's Open (II-248) [DOC85].
   - The unit-table figure differs [DIFF]: the PE shows it "just after the
     system starts up" (DV-22), the 1985 book "with the standard drivers and
     desk accessories installed" (II-191). Whether desk-accessory entries exist
     at startup is [OPEN] (SQ-8).
10. **The error path needs a font before any alert can draw.**
    - The System Error Handler requires that InitFonts has been called "when
      the system starts up" [BOTH] (II-357; EH-3).
    - ROMFont0 holds a handle to the system font's font record [BOTH] (I-233;
      FM-23).
    - If no alert table is in memory, SysError draws the "sad Macintosh" icon
      (II-362, step 3) [BOTH].

    For ClasSICK this means a system font and original sad-face artwork are
    boot prerequisites. Both are pending in the asset register.
11. **Startup alerts differ by edition** [DIFF]:
    - 1985: four messages with no IDs (II-365).
    - PE: six entries with IDs −12, −11, −10, 40, 42 and 43, and a statement
      that one alert (no startup disk: Eject and Restart) interrupts execution
      (EH-4, EH-13).
    - The PE also adds a third alert table, the programmer table 'INIT' 1
      (EH-6).
12. **Parameter RAM is 20 bytes, with validity byte $A8** [BOTH]. Invalid
    contents are replaced by defaults and written back to the clock chip
    [BOTH] (II-370, II-389–390; OU-5, OU-27).
    - The record's first four bytes differ [DIFF]: the 1985 book has
      valid/aTalkA/aTalkB/config bytes (II-370), the PE has `valid: LONGINT`
      (OU-4, OU-24).
    - 20 bytes in both [INF].
13. **The Finder handoff at the end of startup is undocumented** [OPEN]
    (SQ-7). The manuals give only:
    - the global FinderName ($2E0), which ExitToShell uses [DOC85] (II-59,
      III-228); the PE SL-9 omits the global;
    - error 41, "The file named 'Finder' can't be found on the disk" [BOTH]
      (II-365; EH-12).
14. **Startup patches live in the System file's data fork; their format does
    not appear in either edition.**
    - Corrected ROM routines are loaded into RAM "at system startup" and
      patched into the trap table [BOTH] (I-87; PA-6).
    - The system resource file's data fork "contains 'patches' to the routines
      in the Macintosh ROM" [BOTH] (I-105–106 Figure 3; RM-6 Figure 3).
    - The data-fork format, the loading step and when 'INIT' resources run are
      undocumented [OPEN] (SQ-6).
    - The 'INIT' type also carries data: the user alert table is 'INIT' 2
      (II-359).

## 2. Power-on and hardware (1985 only)

| # | System obligation | Locator | Label | Project status (own-ROM tier) |
| --- | --- | --- | --- | --- |
| H1 | Processor is held in a wait state while circuits get ready; the VIA and IWM are initialized; the overlay bit maps ROM at $400000 **and** at 0, with RAM at $600000 | III-42; vOverlay III-39, III-43 | [DOC85] | SPEC-0018 clears the overlay from ROM and drives only screen, sound and overlay bits. No IWM initialization, per its text |
| H2 | The 68000 takes "some critical low-memory vectors" from the ROM image at 0. The table gives reset SSP at $00 and reset PC at $04 | III-42; III-45 vector table | [DOC85] | Covered (own vectors; SSP 0x4000 in SPEC-0018) |
| H3 | A memory test and "several other system tests" run, then the overlay is cleared so RAM is at 0 | III-42 | [DOC85]; test content [OPEN] SQ-13 | Overlay clear covered; no memory test in SPEC-0018 text |
| H4 | Disk startup: the internal drive is tried first, then an external drive with a disk. Otherwise the question-mark disk icon shows until a disk is inserted. On failure, the "sad Macintosh" icon and an endless loop | III-42 | [DOC85] | Not started |
| H5 | The first two sectors (the system startup blocks) are read, then "the normal disk load begins" | III-42 | [DOC85]; the rest of the load is [OPEN] SQ-5 | Not started |
| H6 | The OS sets the VIA data-direction registers at startup | III-39 | [DOC85] | Covered for port A (latch 0x48, mask 0x58) |
| H7 | A word access to an SCC address shifts the high-frequency timing phase by 128 ns; "system software adjusts it correctly during the system startup process" | III-25 | [DOC85]; method [OPEN] SQ-10 | Not started |
| H8 | Keyboard: at power-up the Macintosh is in charge. The first command is Model Number, retried after ½ s of silence; the keyboard is polled with Inquiry every ¼ s | III-30–31 | [DOC85] | Not started (mouse button only) |
| H9 | Clock chip: 20 bytes of parameter RAM plus date and time, read at startup (section 5) over the three VIA port B serial lines | II-369; III-37 | [DOC85] for hardware; startup copy [BOTH] | Not started |
| H10 | Vertical retrace interrupt 60 times a second (60.15 Hz) drives the system VBL tasks | II-349; III-19 | [DOC85]; VR-3 [DOCPE] | VBL flag polled in SPEC-0018 scene loop |

Floppy encoding is not in this table because no eligible source documents it
(III-33–36 give IWM register control only). The
[forward map](system1-forward-map.md) treats it as the leading own-ROM risk.

## 3. Low-memory layout at startup

| Item | Documented value | Locator | Label |
| --- | --- | --- | --- |
| System globals | Lowest 2,816 bytes ($000–$AFF) | II-20; II-19 Figure 9; MM-15 | [BOTH] |
| Trap dispatch table placement | Within the lowest 2,816 bytes ("system globals and the trap dispatch table") | MM-15 | [DOCPE]; 1985 silent; address [OPEN] SQ-3 / TD-003 |
| System heap start | "Immediately following" the 2,816 bytes, so $B00 | II-20; MM-15 | [BOTH] wording; address [INF] |
| RAMBase ($2B2) | Base for RAM trap entries, "the beginning of the system heap" | I-87; III-229 | [BOTH] (PA-6); whether it is the zone header address [OPEN] SQ-4 |
| Exception vectors | $00 reset SSP, $04 reset PC, $08–$2C processor exceptions, $3C uninitialized interrupt | III-45 | [DOC85] |
| System heap size | 16.75K (128K) / 48K (512K, XL) | II-9 | [DIFF] with MM-4 16.5K / 46K |
| Initial application zone | 6K bytes, can grow | II-10; MM-4 | [BOTH] |
| Initial stack allowance | Application heap limit set "to allow 8K bytes for the stack" at the start of each application | II-17; MM-13 Figure label "initial application heap limit (8K bytes)" | [BOTH] (PE wording is a figure label) |
| DefltStack ($322), MinStack ($31E) | Default and minimum stack sizes | II-17; III-228–229 | [DOC85] |
| DefltStack/MinStack source | Loaded from constants dfltStackSize and mnStackSize "when the system starts up"; appZoneSize and minZone are constants | MM-14 | [DOCPE]; 1985 silent on when |
| Screen buffers (128K) | Main $1A700, alternate $12700; add $60000 for 512K | III-19 | [DOC85] |
| Sound buffers (128K) | Main $1FD00, alternate $1A100; add $60000 for 512K | III-21 | [DOC85] |
| MemTop ($108), BufPtr ($10C), ScrnBase ($824) | End of RAM; end of jump table; main screen buffer | III-227, III-229–230 | [DOC85] |

BufPtr per Chain/Launch buffer configuration is derived in the launch draft
(LQ-8) and is not repeated here.

## 4. Trap dispatch table at startup

| Fact | Locator | Label |
| --- | --- | --- |
| Routine locations are stored in compressed form in ROM and expanded into the RAM table "when the system starts up" | I-87; PA-5 | [BOTH] |
| 1,024 bytes, 512 one-word entries; the high bit selects ROM (0) or RAM (1); the other 15 bits are a word offset from ROMBase or RAMBase | I-87; PA-6 | [BOTH] |
| Corrected ROM routines are loaded into RAM at system startup and patched into the table | I-87; PA-6 | [BOTH] |
| Applications must stay free of ROM addresses and reach routines through the table (GetTrapAddress, SetTrapAddress) | I-87 | [BOTH] (PA-6 names the utilities in the OU manual) |

Inferences for ClasSICK:

- **Reach limit** [INF]. The largest offset is 32,767 words, which is 65,534
  bytes. A table entry cannot point more than 64 KB above its base. Every
  ROM-resident trap entry must lie in ROM bytes 0–65,534, and every RAM patch
  installed in the table must lie within 65,534 bytes of RAMBase. A 128 KB
  ClasSICK ROM can still use its upper half, but only through stubs in the
  lower half (SK-4).
- **Compression is invisible to applications** [INF]. Applications observe only
  the expanded table, through Get/SetTrapAddress and the trap dispatcher.
  ClasSICK's ROM may store its table in any form. The compressed format is
  neither documented nor needed.
- SPEC-0017's draft and the SPEC-0020 services already hold the encoding.
  This catalog adds only the startup timing and the reach limit.

## 5. Managers and data initialized at system startup

"Hosted" and "ROM" give ClasSICK's state from the tracked status and specs
read for this draft. "—" means not started. "n/a" means the tier does not need
the item.

### 5.1 Memory, traps and utilities

| # | What the system does | 1985 | PE | Label | Hosted | ROM |
| --- | --- | --- | --- | --- | --- | --- |
| S1 | Initializes the system heap zone to a fixed size | II-9, II-25 | MM-4, MM-23 | [DIFF] sizes | SPEC-0023 fixed-zone profile (engineering) | — |
| S2 | Takes the initial system heap size from the startup information | II-9 note, II-120 | — | [DOC85] | n/a | — |
| S3 | Keeps system heap objects across application launches | II-10 | MM-4 | [BOTH] | SPEC-0030 contract | — |
| S4 | Expands the trap table and sets ROMBase/RAMBase | I-87 | PA-5–6 | [BOTH] | SPEC-0020/0021 services | SPEC-0021 vector-10 bridge observed on Snow |
| S5 | Loads ROM corrections from the System file's data fork into RAM and patches the table | I-87, I-105–106 | PA-6, RM-6 | [BOTH]; format [OPEN] SQ-6 | SPEC-0027 guest patches (application side) | — |
| S6 | Copies 20 bytes of parameter RAM to SysParam ($1F8) | II-369, II-381; III-230 | OU-3, OU-17 | [BOTH] | — | — |
| S7 | Checks the validity byte (not $A8 → write defaults to low memory and the clock chip) | II-370, II-389–390 | OU-5, OU-27 | [BOTH] | — | — |
| S8 | Copies SPKbd into KeyThresh ($18E) and KeyRepThresh ($190) | II-369 | OU-4 | [BOTH] | — | — |
| S9 | Copies date and time into Time ($20C), seconds since 1904, updated every second | II-369; III-231 | OU-4 | [BOTH] | — | — |
| S10 | Calls ReadDateTime and InitUtil | II-378, II-381 | OU-14, OU-17 | [BOTH] | — | — |

### 5.2 Events and interrupts

| # | What the system does | 1985 | PE | Label | Hosted | ROM |
| --- | --- | --- | --- | --- | --- | --- |
| S11 | Builds the event queue: normally 20 events, oldest discarded, capacity configurable in the startup information | I-245–246 | EM-7 | [BOTH] | Event selection drafted (ES labels); not implemented | — |
| S12 | Sets the system event mask to everyEvent − keyUpMask | I-254 | OE-7 | [BOTH] | — | — |
| S13 | Counts Ticks ($16A) from system startup | I-257, II-349 | EM-20, VR-3 | [BOTH] | SPEC-0005 hosted clock (not Ticks) | VBL loop only |
| S14 | Initializes the VBL Manager and installs the system tasks: ticks; stack/heap check; cursor; mouse-button event; keyboard reset (1985 only); disk-inserted event | II-349, II-351 | VR-3–5 | [DIFF] 6 vs 5 tasks | — | — |

### 5.3 Devices and files

| # | What the system does | 1985 | PE | Label | Hosted | ROM |
| --- | --- | --- | --- | --- | --- | --- |
| S15 | Initializes the Device Manager | II-177 | DV-6 | [BOTH] | — | — |
| S16 | Opens the Sound Driver: '.Sound', reference number −4, unit 3 | II-176–177, II-191, II-230 | DV-5, SN-12 | [BOTH] | — | — |
| S17 | Opens the Disk Driver: '.Sony', −5. It allocates system-heap variables, adds drive queue entries for each attached drive and installs a VBL task | II-212–213 | DD-5 | [BOTH] | — | — |
| S18 | Fills the drive queue at DrvQHdr ($308). Status byte 2 is "used internally during system startup" | II-127–128; III-228 | FL-62–63 | [BOTH] | — | — |
| S19 | Builds the unit table at UTableBase ($11C): 32 entries; units 2–8 printer, sound, disk and serial; 12–18 desk accessories | II-191–192 Figure 3; III-231 | DV-22–23 Figure 4 | [DIFF]: unit 1 "hard disk driver (XL only)" and units 9–10 .MPP/.ATP appear in the 1985 figure only; timing caption differs | — | — |
| S20 | Opens .MPP if port B is free and SPConfig allows. On 128K only MPP loads at startup (ATP and NBP later, into the application heap); on 512K/XL all AppleTalk loads into the system heap | II-272–273, II-304–305 | AM-15–16, AM-54 | [BOTH] (PE 1/31/85) | n/a (deferred) | — |
| S21 | Leaves the ROM serial drivers closed: applications Open them | II-176, II-248 | DV-5 | [BOTH] by omission | — | — |
| S22 | Initializes the File Manager | II-86 | FL-12 | [BOTH] | — | — |
| S23 | Makes the startup volume the default volume | II-80 ("used to start up the application") | FL-5 ("used to start up the system") | [DIFF] wording | — | — |
| S24 | Sizes the FCB buffer (FCBSPtr $34E) and open-file count from the startup information | II-126, II-120 | — | [DOC85] | — | — |

### 5.4 Resources, fonts, packages and errors

| # | What the system does | 1985 | PE | Label | Hosted | ROM |
| --- | --- | --- | --- | --- | --- | --- |
| S25 | Calls InitResources: initializes the Resource Manager, opens the system resource file, reads its map and returns the refnum. Applications must not call it | I-103, I-112, I-114 | RM-4, RM-14, RM-16 | [BOTH] | SPEC-0024 reads forks; no manager | — |
| S26 | Records the system file in SysResName ($AD8, ≤19 characters), SysMap ($A58) and SysMapHndl ($A54) | I-114; III-230 | RM-16 | [BOTH] | — | — |
| S27 | Calls InitFonts; ROMFont0 ($980) holds the system font record handle | II-357; I-233; III-229 | EH-3; FM-23 | [BOTH] | — | — |
| S28 | Points DSAlertTab ($2BA) at the startup alert table 'DSAT' 0, then switches to the user table 'INIT' 2 | II-359 | EH-6 (adds programmer table 'INIT' 1) | [DIFF] | — | — |
| S29 | Shows startup alerts through SysError, which needs only a working trap dispatcher, InitFonts, a sane A7 and lightly damaged structures — not the Memory Manager | II-357, II-362, II-365 | EH-3–4, EH-11, EH-13 | [DIFF] list and IDs | — | — |
| S30 | Has already called InitAllPacks "when your application starts up". Whether this happens once at system startup or at each launch is [OPEN] (SQ-12) | I-484 | PK-5 | [BOTH] | Package glue drafted (PG labels) | — |
| S31 | Starts the Finder: implied by error 41 and FinderName; the mechanism is undocumented | II-59, II-365; III-228 | EH-12; SL-9 | [OPEN] SQ-7 | Root-only hosted ExitToShell (SPEC-0029) | — |

## 6. Boot media obligations

| Fact | Locator | Label |
| --- | --- | --- |
| A Macintosh-initialized volume holds system startup information in logical blocks 0 and 1, read at system startup | II-120; FL-52 | [BOTH] |
| Those blocks are "zero if not a startup disk" | II-120 Figure 6; FL-53 Figure 6 | [BOTH]. Whether "zero" covers all 1,024 bytes or one field is [OPEN] (SQ-2) |
| Named contents: event queue capacity, initial system heap size, number of open files. "The development system you're using may include a utility program for modifying the system startup blocks" | II-120 | [DOC85] |
| FCB buffer size comes from the startup information | II-126 | [DOC85] |
| Event queue capacity is configurable there; "No more information is given there yet" | EM-7 | [DOCPE] |
| The block map has no entries for the startup blocks; it starts with allocation block 2 | II-122 | [DOC85]; see the MFS draft |
| Preferred startup drive is misc bit 4 of parameter RAM (0 internal, 1 external); on trouble "the other drive will be used" | II-371; OU-6 | [BOTH]. Reconciling this with III-42's internal-first order is [OPEN] (SQ-9) |
| A desk accessory creating a file should use the system startup volume, found by GetVRefNum on SysMap | II-108 | [DOC85] |
| Error 100 / PE 42: the startup volume can't be mounted or the system resource file can't be read | II-365; EH-12–13 | [DIFF]: PE 42 adds "an attempt to mount the volume in the internal drive failed" |

The startup *disk's* System file name is not given in either edition. SysResName
records it (I-114; RM-16), but no default value is printed [OPEN] (SQ-7).

## 7. Obligations at each application launch

The launch draft's LK decisions cover the A5 world, jump table, segment loading
and Finder information. This table lists only the reset and keep obligations
from other chapters.

| # | Obligation | Locator | Label |
| --- | --- | --- | --- |
| L1 | The application heap is reinitialized and previous contents are lost. Chain keeps it; Launch frees it and "restores the heap to its original size" | II-10, II-59–60; MM-4, SL-9–10 | [BOTH] |
| L2 | RsrcZoneInit runs automatically. It closes every resource file except the system file and replaces with NIL the map handles of system resources that were read into the application heap (resSysHeap = 0) | I-114; RM-16 | [BOTH] |
| L3 | The application's resource file is opened and CurResFile then returns it. CurApRefNum ($900) and CurApName ($910) describe the current application; that launch sets them is [INF] | I-112, I-115–116, II-58; III-227; RM-14, RM-17, RM-19 | [BOTH]; globals [DOC85] |
| L4 | Errors from system startup and application startup can be read with ResError | I-116; RM-19 | [BOTH] |
| L5 | Unlocked RAM drivers in the application heap are lost. Drivers with dNeedGoodBye get a control call (PE: csCode −1) before reinitialization | II-188; DV-20 | [BOTH]; csCode value [DOCPE] |
| L6 | On 128K, ATP and NBP code in the application heap is lost and must be reloaded | II-289, II-299, II-315, II-322 | [DOC85] |
| L7 | InitAllPacks has been called | I-484; PK-5 | [BOTH] |
| L8 | The cursor is a wristwatch, set by the Finder; the application calls InitCursor when ready | I-160 | [DOC85]; not found in the PE |
| L9 | The default volume is the startup volume unless the application changes it | II-80; FL-5 | [DIFF] wording |
| L10 | Applications are told to save and restore the speaker volume around SetSoundVol (Control Panel setting) | II-233 | [DOC85] |
| L11 | The application heap limit is reset to allow 8K of stack | II-17; MM-13 | [BOTH] |
| L12 | DSAlertTab already points at the user alert table; the resume procedure comes later from InitDialogs | II-358–359; EH-6 | [BOTH] |
| L13 | The desk scrap persists across applications. The 1/31/85 Scrap Manager advises copying it at startup if the application shows the Clipboard | SM-6, SM-9 | [DOCPE] |

Whether low memory or the application space is cleared at launch is undocumented
in both editions. The launch draft already records it as open, so it is not
duplicated here.

## 8. What the application must do itself (for completeness)

This list bounds the system's duty. Everything in it is the application's
responsibility, so the system must **not** do it on the application's behalf.

- **QuickDraw first.** InitGraf comes before any other Toolbox
  initialization (I-160).
- **Memory setup.** The main segment calls MaxApplZone and MoreMasters early,
  then initializes QuickDraw and the Window Manager (II-25; MM-23).
- **Finder documents.** The application calls CountAppFiles, GetAppFiles and
  ClrAppFiles (II-57; SL-5).
  - With no documents, it opens an untitled one (II-56; SL-5; ST-9).
  - When printing, it should skip most of its startup sequence (II-56,
    II-157; PR-9; ST-9).

The system's only startup-visible duties toward these calls are:

- Finder information must be in place.
- InitAllPacks must have run.
- The cursor must be set.

## 9. Edition differences that affect startup

| Topic | 1985 book | Promotional Edition | Locators |
| --- | --- | --- | --- |
| System heap size | 16.75K / 48K | 16.5K / 46K (512K or Lisa) | II-9; MM-4 |
| Source of heap size | Startup information | Not stated | II-9; MM-4 |
| Low 2,816 bytes | "system globals" | "system globals and the trap dispatch table" | II-20; MM-15 |
| DefltStack/MinStack | Contain sizes | Loaded from constants at startup | II-17; MM-14 |
| System VBL tasks | Six, including keyboard reset; the stack check calls the System Error Handler | Five; the stack check is phrased as collision | II-349; VR-3–4 |
| VBL task rules | Must not call the Memory Manager; preserve all registers except A0–A3/D0–D3; set A5 if using globals | Must not allocate or release memory; tasks over 1/60 s disturb the mouse | II-349; VR-4 |
| Unit table figure | Standard drivers **and desk accessories installed**; unit 1 XL hard disk; 9–10 AppleTalk | "Just after the system starts up"; unit 1 reserved; 9–11 not used | II-191–192; DV-22–23 |
| Alert tables | 'DSAT' 0, 'INIT' 2 | Adds programmer table 'INIT' 1 | II-359; EH-6 |
| Startup alerts | Welcome, Disassembler installed, MacsBug installed, startup disk not usable; no IDs | IDs −12 RAM-based OS, −11, −10, 40 Welcome, 42 can't mount, 43 not usable; one Eject/Restart alert interrupts execution | II-365; EH-4, EH-13 |
| Parameter RAM record | valid, aTalkA, aTalkB, config bytes | valid: LONGINT | II-370; OU-4, OU-24 |
| SetEventMask | [Not in ROM] | [No trap macro] | II-70; OE-7 |
| Default volume | Volume used to start up the application | Volume used to start up the system | II-80; FL-5 |
| ExitToShell | Launches the application named in FinderName | Starts up the Finder; no global named | II-59; SL-9 |
| Resource types | No 'KEYC' | Lists 'KEYC' keyboard configuration | I-107–108; RM-8 |

## 10. Undocumented gaps

| ID | Question | Why it matters | Next step |
| --- | --- | --- | --- |
| SQ-1 | In what order are the managers initialized? | Own-ROM boot ordering and the failure surface | Choose by dependency (SK-2); never claim Apple's order |
| SQ-2 | What is the startup-block format, and what does "zero" cover? | Volumes ClasSICK creates; refusing foreign startup blocks safely | SK-5; search later eligible publications (forward-map research queue) |
| SQ-3 | Where is the trap dispatch table? (TD-003) | Applications that index the table directly; low-memory map collisions | Engineering placement only (SK-3) |
| SQ-4 | Does RAMBase equal SysZone (zone header) or the first block? | Patch encoding and reach | Engineering choice; test both readings separately |
| SQ-5 | What does "the normal disk load" contain after blocks 0–1? | The whole own-ROM boot after H5 | Engineering design; there is no historical claim |
| SQ-6 | What format do the System file's data-fork patches have, and when do 'INIT' resources run? | Patch and INIT compatibility; 'INIT' 1/2 are data tables | ClasSICK defines its own patch format for its own System file. Keep all 'INIT' resources as data unless a later approved source says otherwise |
| SQ-7 | How is the Finder started, what is FinderName's default, and what is the System file name? | The startup-to-shell handoff | Owner naming decision (asset dossier) plus SK-9 |
| SQ-8 | Do desk-accessory unit entries exist at startup? | Unit table content after boot | SK-11 |
| SQ-9 | How does preferred startup drive (PRAM bit 4) combine with III-42's internal-first rule? | Boot drive selection | SK-6 policy; black-box only if authorized (SO-2) |
| SQ-10 | How is the SCC timing phase adjusted at startup? | Own ROM on real hardware | No eligible source; candidate for Gemini or a later published hardware note |
| SQ-11 | Which mouse/cursor globals does the cursor VBL task maintain? (Only CrsrThresh $8EC is documented, III-227.) | Applications reading undocumented mouse globals; Mini vMac's injection model | Forward-map risk; black-box symptom catalog (R-017) |
| SQ-12 | Does InitAllPacks run once at boot or at every launch? | Package handles after heap reinitialization | SK-12 |
| SQ-13 | What do the startup memory and system tests check? | None for compatibility | ClasSICK-defined self-test; no reproduction |
| SQ-14 | When does DSAlertTab switch from 'DSAT' 0 to 'INIT' 2? | Which table an early error uses | SK-8 |
| SQ-15 | What are the default FCB count and open-file count? | File Manager sizing on 128K | Engineering budget (feasibility study) |
| SQ-16 | Are other startup-information fields hidden behind "certain configurable system parameters, such as"? | Format completeness | Treat the list as non-exhaustive |
| SQ-17 | Which system heap size (16.75K or 16.5K) applied in January 1984? | Fidelity of the 128K budget | Keep it as a profile parameter |

## 11. Proposed engineering decisions

All of these are [ENG] for lead review. None asserts Apple behavior.

- **SK-1. One post-startup state record.** Define a ClasSICK "post-startup
  state" listing, for each row S1–S31, the observable result: global values
  or invariants, queue contents, open refnums and the unit table. Both tiers
  are judged against the same record. Where the manuals give a value (event
  mask, PRAM defaults, '.Sound' −4, '.Sony' −5), the record cites it. Where
  they don't, the record names the value as a ClasSICK choice.
- **SK-2. Dependency-ordered boot.** Proposed order, each step depending only
  on earlier ones:
  1. Vectors, overlay and VIA direction (H1–H2, H6).
  2. ClasSICK self-test (SQ-13).
  3. Parameter RAM and time into low memory (S6–S10).
  4. Trap table (S4).
  5. **Primitive read of startup blocks 0–1 through a minimal ROM disk
     path, before any manager** (SQ-5).
  6. System heap at the configured size (S1–S2).
  7. Event queue and mask (S11–S12).
  8. VBL Manager and system tasks (S14).
  9. Device Manager, unit table, Sound and Disk drivers, drive queue
     (S15–S19).
  10. File Manager and startup-volume mount (S22–S24).
  11. InitResources (S25–S26).
  12. InitFonts (S27).
  13. DSAT and the welcome alert (S28–S29).
  14. Startup patches (S5).
  15. Shell launch (S31).

  A failure before step 13 uses the sad-face path, which needs no resources.
- **SK-3. Low-memory placement.** Reserve $000–$AFF for globals and start the
  system heap at $B00, following the documented 2,816-byte boundary. The lead
  places the 1,024-byte trap table in a range of the low 2,816 bytes that
  [system1-low-memory.md](system1-low-memory.md) shows free of every Appendix D
  global, and records it as a ClasSICK constant. Programs reach it only
  through Get/SetTrapAddress. No Apple address is asserted.
- **SK-4. Trap reach rule.** A build check rejects any ROM trap target above
  ROMBase + 65,534 and any table-installed RAM routine above RAMBase + 65,534.
  ROM code beyond 64 KB is reached only through in-range stubs. This turns the
  TD-001 ROM-size question into a measurable layout constraint and fits
  SPEC-0018's current 64 KB image.
- **SK-5. ClasSICK startup-information format.**
  - **ClasSICK volumes.** ClasSICK-initialized volumes carry a versioned
    ClasSICK block with a signature. It holds event-queue capacity (default
    20, documented), system heap size (profile parameter), open-file count and
    FCB buffer size (budgeted), and optional fields.
  - **Foreign volumes.** Blocks 0–1 are never executed or interpreted beyond
    an all-zero test. All-zero means "not a startup disk", which is the
    conservative reading of the figure. Anything else unrecognized means
    "not a ClasSICK startup disk": mountable as data, refused for boot.
- **SK-6. Parameter RAM model.**
  - **Layout and validity.** Use the 1985 layout, whose Appendix D addresses
    are documented ($1F8–$20B), with validity $A8. An invalid image is
    replaced by the II-389–390 default table and written back.
  - **Storage.** The hosted tier stores the 20 bytes in a host file. The own
    ROM uses the III-37 clock-chip interface.
  - **Boot drive.** Default policy: honor misc bit 4 first and fall back to
    the other drive; with no preference set, try internal first (III-42).
- **SK-7. System VBL tasks.** Adopt the 1985 six-task list as ClasSICK's set.
  The keyboard-reset task is a profile option. Record that VR-3–4 lists five.
  System tasks obey the stricter 1985 register and Memory Manager rules.
- **SK-8. Startup alerts.**
  - **Tables.** Build ClasSICK's own 'DSAT' 0 and 'INIT' 2 tables in the
    documented table format (II-359–362), with original wording and artwork
    chosen in the asset-replacement record.
  - **Switch point.** DSAlertTab switches to the user table at the end of step
    13.
  - **No programmer table.** Treat the PE programmer table 'INIT' 1 as absent
    unless the lead adopts it.
- **SK-9. Shell handoff.** Startup ends by launching the file named in
  FinderName from the startup volume. The default name is an owner decision.
  Absence raises system error 41.
- **SK-10. Shared launch-reset procedure.** Launch, Chain and ExitToShell call
  one ordered reset built from L1–L12:
  1. dNeedGoodBye calls.
  2. Heap retirement (SPEC-0030).
  3. RsrcZoneInit.
  4. Open the application resource file.
  5. InitAllPacks (SK-12).
  6. Stack limit.
  7. Cursor.

  Chain skips the heap step.
- **SK-11. Desk-accessory unit entries.** Create desk-accessory unit entries
  only when a desk accessory is opened. Pending SQ-8, the post-startup record
  shows units 12–18 empty.
- **SK-12. Packages.** Run InitAllPacks at every launch, after RsrcZoneInit,
  because package handles may refer to application-heap copies [INF from L1–L2].

## 12. Acceptance checks (described only)

These checks would run against the SK-1 record. Nothing here is a test or
fixture.

- **AC-1 (hosted).** After a synthetic launch:
  - SysEvtMask = everyEvent − keyUpMask;
  - the event queue is empty with capacity 20;
  - CurResFile = the application file and SysMap = the system file;
  - DSAlertTab points at the user table;
  - the cursor state is "watch until InitCursor".
- **AC-2 (hosted).** A launch after a launch:
  - system-heap objects persist;
  - application-heap system resources read NIL in the map;
  - a dNeedGoodBye driver sees one good-bye call.
- **AC-3 (both).** A PRAM image with validity ≠ $A8 yields exactly the default
  table, and the write-back is observed.
- **AC-4 (ROM).** Every trap entry decodes to an address within the SK-4
  reach. A deliberately out-of-range link fails the build.
- **AC-5 (ROM).** Blocks 0–1 all zero → "not a startup disk" path. Foreign
  non-zero blocks → refused for boot, nothing executed.
- **AC-6 (ROM).** Failure at each SK-2 step before 13 → the sad-face path, with
  no resource access. Failure after 13 → an alert from 'DSAT' 0 or 'INIT' 2.
- **AC-7 (both).** The unit table after startup shows '.Sound' at unit 3 and
  '.Sony' at unit 4, with no desk-accessory entries (SK-11).

Observation probes that would need separate authorization, which is not
granted here:

- **SO-1.** On the owner's own Macintosh, record the visible startup sequence
  (icons, alerts, timing) without inspecting any binary.
- **SO-2.** Same machine: boot-drive choice with PRAM bit 4 set and two disks
  inserted.
- **SO-3.** Same machine: the event-queue overflow symptom with a typed burst.

## Appendix A. Locator index

Generated from the citations above. Each entry gives the printed page, its PDF
page and the running head or footer printed on that page (for SRC-0068, the
chapter footer date is in parentheses). Ranges longer than seven pages list
their end pages only.

| Printed page | PDF page | Running head or footer printed on that page |
| --- | --- | --- |
| SRC-0071 I-87 | 97 | The Trap Dispatch Table |
| SRC-0071 I-103 | 113 | About the Resource Manager |
| SRC-0071 I-105 | 115 | Overview of Resource Files |
| SRC-0071 I-106 | 116 | Overview of Resource Files |
| SRC-0071 I-107 | 117 | Resource Specification |
| SRC-0071 I-108 | 118 | Resource Specification |
| SRC-0071 I-112 | 122 | Resource References |
| SRC-0071 I-114 | 124 | Resource Manager Routines |
| SRC-0071 I-115 | 125 | Resource Manager Routines |
| SRC-0071 I-116 | 126 | Resource Manager Routines |
| SRC-0071 I-160 | 170 | Pictures and Polygons |
| SRC-0071 I-233 | 243 | Format of a Font |
| SRC-0071 I-245 | 255 | Priority of Events |
| SRC-0071 I-246 | 256 | Priority of Events |
| SRC-0071 I-254 | 264 | Event Masks |
| SRC-0071 I-257 | 267 | Toolbox Event Manager Routines |
| SRC-0071 I-484 | 494 | About Packages |
| SRC-0071 II-9 | 577 | About the Memory Manager |
| SRC-0071 II-10 | 578 | About the Memory Manager |
| SRC-0071 II-17 | 585 | The Stack and the Heap |
| SRC-0071 II-19 | 587 | Memory Organization |
| SRC-0071 II-20 | 588 | Memory Organization |
| SRC-0071 II-25 | 593 | Using the Memory Manager |
| SRC-0071 II-56 | 624 | Finder Information |
| SRC-0071 II-57 | 625 | Segment Loader Routines |
| SRC-0071 II-58 | 626 | Segment Loader Routines |
| SRC-0071 II-59 | 627 | Segment Loader Routines |
| SRC-0071 II-60 | 628 | Segment Loader Routines |
| SRC-0071 II-70 | 638 | Operating System Event Manager Routines |
| SRC-0071 II-80 | 648 | About the File Manager |
| SRC-0071 II-86 | 654 | Using the File Manager |
| SRC-0071 II-108 | 676 | Low-Level File Manager Routines |
| SRC-0071 II-120 | 688 | Data Organization on Volumes |
| SRC-0071 II-122 | 690 | Data Organization on Volumes |
| SRC-0071 II-126 | 694 | Data Structures in Memory |
| SRC-0071 II-127 | 695 | Data Structures in Memory |
| SRC-0071 II-128 | 696 | Data Structures in Memory |
| SRC-0071 II-157 | 725 | Printing Manager Routines |
| SRC-0071 II-176 | 744 | About the Device Manager |
| SRC-0071 II-177 | 745 | Device Manager Routines |
| SRC-0071 II-188 | 756 | The Structure of a Device Driver |
| SRC-0071 II-191 | 759 | The Structure of a Device Driver |
| SRC-0071 II-192 | 760 | The Structure of a Device Driver |
| SRC-0071 II-212 | 780 | About the Disk Driver |
| SRC-0071 II-213 | 781 | Using the Disk Driver |
| SRC-0071 II-230 | 798 | Sound Driver Synthesizers |
| SRC-0071 II-233 | 801 | Sound Driver Hardware |
| SRC-0071 II-248 | 816 | Using the Serial Drivers |
| SRC-0071 II-272 | 840 | About the AppleTalk Manager |
| SRC-0071 II-273 | 841 | Calling the AppleTalk Manager from Pascal |
| SRC-0071 II-289 | 857 | Calling the AppleTalk Manager from Pascal |
| SRC-0071 II-299 | 867 | Calling the AppleTalk Manager from Pascal |
| SRC-0071 II-304 | 872 | Calling the AppleTalk Manager from Pascal |
| SRC-0071 II-305 | 873 | Calling the AppleTalk Manager from Assembly Language |
| SRC-0071 II-315 | 883 | Calling the AppleTalk Manager from Assembly Language |
| SRC-0071 II-322 | 890 | Calling the AppleTalk Manager from Assembly Language |
| SRC-0071 II-349 | 917 | About the Vertical Retrace Manager |
| SRC-0071 II-351 | 919 | Vertical Retrace Manager Routines |
| SRC-0071 II-357 | 925 | About the System Error Handler |
| SRC-0071 II-358 | 926 | About the System Error Handler |
| SRC-0071 II-359 | 927 | System Error Alert Tables |
| SRC-0071 II-360 | 928 | System Error Alert Tables |
| SRC-0071 II-361 | 929 | System Error Alert Tables |
| SRC-0071 II-362 | 930 | System Error Alert Tables |
| SRC-0071 II-365 | 933 | Summary of the System Error Handler |
| SRC-0071 II-369 | 937 | Parameter RAM |
| SRC-0071 II-370 | 938 | Parameter RAM |
| SRC-0071 II-371 | 939 | Parameter RAM |
| SRC-0071 II-378 | 946 | Operating System Utility Routines |
| SRC-0071 II-381 | 949 | Operating System Utility Routines |
| SRC-0071 II-389 | 957 | Summary of the Operating System Utilities |
| SRC-0071 II-390 | 958 | Summary of the Operating System Utilities |
| SRC-0071 III-15 | 1018 | Chapter contents page: 2 THE MACINTOSH HARDWARE |
| SRC-0071 III-19 | 1022 | The Video Interface |
| SRC-0071 III-21 | 1024 | The Sound Generator |
| SRC-0071 III-25 | 1028 | The Mouse |
| SRC-0071 III-30 | 1033 | The Keyboard and Keypad |
| SRC-0071 III-31 | 1034 | The Keyboard and Keypad |
| SRC-0071 III-33 | 1036 | The Disk Interface |
| SRC-0071 III-34 | 1037 | The Disk Interface |
| SRC-0071 III-35 | 1038 | The Disk Interface |
| SRC-0071 III-36 | 1039 | The Disk Interface |
| SRC-0071 III-37 | 1040 | The Real-Time Clock |
| SRC-0071 III-39 | 1042 | The VIA |
| SRC-0071 III-42 | 1045 | The VIA |
| SRC-0071 III-43 | 1046 | Summary |
| SRC-0071 III-45 | 1048 | Summary |
| SRC-0071 III-227 | 1230 | Global Variables |
| SRC-0071 III-228 | 1231 | Global Variables |
| SRC-0071 III-229 | 1232 | Global Variables |
| SRC-0071 III-230 | 1233 | Global Variables |
| SRC-0071 III-231 | 1234 | Global Variables |
| SRC-0068 AM-15 (1/31/85) | 1044 | ABOUT THE APPLETALK MANAGER |
| SRC-0068 AM-16 (1/31/85) | 1045 | AppleTalk Manager Programmer's Guide |
| SRC-0068 AM-54 (1/31/85) | 1083 | AppleTalk Manager Programmer's Guide |
| SRC-0068 DD-5 (9/18/84) | 977 | ABOUT THE DISK DRIVER |
| SRC-0068 DV-5 (6/15/84) | 935 | ABOUT THE DEVICE MANAGER |
| SRC-0068 DV-6 (6/15/84) | 936 | Device Manager Programmer's Guide |
| SRC-0068 DV-20 (6/15/84) | 950 | Device Manager Programmer's Guide |
| SRC-0068 DV-22 (6/15/84) | 952 | Device Manager Programmer's Guide |
| SRC-0068 DV-23 (6/15/84) | 953 | THE STRUCTURE OF A DEVICE DRIVER |
| SRC-0068 EH-3 (9/26/84) | 1145 | ABOUT THIS MANUAL |
| SRC-0068 EH-4 (9/26/84) | 1146 | System Error Handler Programmer's Guide |
| SRC-0068 EH-6 (9/26/84) | 1148 | System Error Handler Programmer's Guide |
| SRC-0068 EH-11 (9/26/84) | 1153 | SYSTEM ERROR HANDLER ROUTINE |
| SRC-0068 EH-12 (9/26/84) | 1154 | System Error Handler Programmer's Guide |
| SRC-0068 EH-13 (9/26/84) | 1155 | SUMMARY OF THE SYSTEM ERROR HANDLER |
| SRC-0068 EM-7 (11/19/84) | 382 | PRIORITY OF EVENTS |
| SRC-0068 EM-20 (11/19/84) | 395 | Toolbox Event Manager Programmer's Guide |
| SRC-0068 FL-5 (5/21/84) | 811 | ABOUT THE FILE MANAGER |
| SRC-0068 FL-12 (5/21/84) | 818 | File Manager Programmer's Guide |
| SRC-0068 FL-52 (5/21/84) | 858 | File Manager Programmer's Guide |
| SRC-0068 FL-53 (5/21/84) | 859 | DATA ORGANIZATION ON VOLUMES |
| SRC-0068 FL-62 (5/21/84) | 868 | File Manager Programmer's Guide |
| SRC-0068 FL-63 (5/21/84) | 869 | DATA STRUCTURES IN MEMORY |
| SRC-0068 FM-23 (6/11/84) | 366 | FORMAT OF A FONT |
| SRC-0068 MM-4 (10/9/84) | 718 | Memory Manager Programmer's Guide |
| SRC-0068 MM-13 (10/9/84) | 727 | THE STACK AND THE HEAP |
| SRC-0068 MM-14 (10/9/84) | 728 | Memory Manager Programmer's Guide |
| SRC-0068 MM-15 (10/9/84) | 729 | GENERAL-PURPOSE DATA TYPES |
| SRC-0068 MM-23 (10/9/84) | 737 | MEMORY MANAGER DATA STRUCTURES |
| SRC-0068 OE-7 (11/19/84) | 799 | OPERATING SYSTEM EVENT MANAGER ROUTINES |
| SRC-0068 OU-3 (1/11/85) | 1160 | ABOUT THIS MANUAL |
| SRC-0068 OU-4 (1/11/85) | 1161 | Operating System Utilities Programmer's Guide |
| SRC-0068 OU-5 (1/11/85) | 1162 | PARAMETER RAM |
| SRC-0068 OU-6 (1/11/85) | 1163 | Operating System Utilities Programmer's Guide |
| SRC-0068 OU-14 (1/11/85) | 1171 | Operating System Utilities Programmer's Guide |
| SRC-0068 OU-17 (1/11/85) | 1174 | OPERATING SYSTEM UTILITY ROUTINES |
| SRC-0068 OU-24 (1/11/85) | 1181 | Operating System Utilities Programmer's Guide |
| SRC-0068 OU-27 (1/11/85) | 1184 | SUMMARY OF THE OPERATING SYSTEM UTILITIES |
| SRC-0068 PA-5 (1/22/85) | 103 | PASCAL DATA TYPES |
| SRC-0068 PA-6 (1/22/85) | 104 | Programming in Assembly Language |
| SRC-0068 PA-17 (1/22/85) | 115 | MIXING PASCAL AND ASSEMBLY LANGUAGE |
| SRC-0068 PA-18 (1/22/85) | 116 | Programming in Assembly Language |
| SRC-0068 PA-19 (1/22/85) | 117 | SUMMARY |
| SRC-0068 PK-5 (5/7/84) | 667 | THE PACKAGE MANAGER |
| SRC-0068 PR-9 (6/11/84) | 896 | PRINTING FROM THE FINDER |
| SRC-0068 RM-4 (11/28/84) | 122 | Resource Manager Programmer's Guide |
| SRC-0068 RM-6 (11/28/84) | 124 | Resource Manager Programmer's Gu~de |
| SRC-0068 RM-8 (11/28/84) | 126 | Resource Manager Programmer's Guide |
| SRC-0068 RM-14 (11/28/84) | 132 | Resource Manager Programmer's Guide |
| SRC-0068 RM-16 (11/28/84) | 134 | Resource Manager Programmer's Guide |
| SRC-0068 RM-17 (11/28/84) | 135 | RESOURCE MANAGER ROUTINES |
| SRC-0068 RM-19 (11/28/84) | 137 | RESOURCE MANAGER ROUTINES |
| SRC-0068 SL-5 (8/24/84) | 781 | APPLICATION PARAMETERS |
| SRC-0068 SL-9 (8/24/84) | 785 | SEGMENT LOADER ROUTINES |
| SRC-0068 SL-10 (8/24/84) | 786 | Segment Loader Programmer's Guide |
| SRC-0068 SM-6 (1/31/85) | 633 | Scrap Manager Programmer's Guide |
| SRC-0068 SM-9 (1/31/85) | 636 | DESK SCRAP DATA TYPES |
| SRC-0068 SN-12 (11/15/84) | 998 | Sound Driver Programmer's Guide |
| SRC-0068 ST-9 (2/8/84) | 1211 | OPENING AND PRINTING DOCUMENTS FROM THE FINDER |
| SRC-0068 VR-3 (6/15/84) | 1135 | ABOUT THIS MANUAL |
| SRC-0068 VR-4 (6/15/84) | 1136 | Vertical Retrace Manager Programmer's Guide |
| SRC-0068 VR-5 (6/15/84) | 1137 | ABOUT THE VERTICAL RETRACE MANAGER |
