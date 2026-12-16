# MFS volume format for a bounded read-only reader — research draft, 2026-10-14

Research draft prepared by Claude at the owner's request, for lead review. It is
not a specification, assigns no stable identifiers, changes no code and is not
committed. Temporary labels: MQ-n for open questions and MK-n for proposed
engineering decisions. The companion [test plan](mfs-format-test-plan.md)
describes cases only.

It answers the lead's request in the [first MFS review](mfs-gemini-lead-review.md):
"define a flat sequence of 512-byte logical data blocks separately from
physical/tagged/floppy formats, bounded caller-owned state and explicit
assurance scope", finalizing header and directory facts while the packing gate
stays open. It also does what that review did not: a field-by-field comparison
with the Promotional Edition. It follows the filename decisions in the
[filename review](mfs-filenames-lead-review.md) and does not reopen them.

Checked repository state: `C:\Repos\ClasSICK-0.97` at HEAD
`33e203f` (2026-10-14). No MFS specification, test record or implementation
exists at that revision.

## Sources, identity and labels

| Source | Identity | Pages used |
| --- | --- | --- |
| **SRC-0071**, *Inside Macintosh* I–III (1985), owner's PDF | 19,245,372 bytes; SHA-256 `b65fe8ef…1d97`; 1,284 pages | II-79, II-81–82, II-84, II-119–123, II-125–126, II-212, II-399, III-109–110. Book page = PDF − 568 for Volume II and − 1003 for Volume III. |
| **SRC-0068**, Promotional Edition (March 1985) | 53,888,388 bytes; SHA-256 `92490207…b237`; 1,326 pages | File Manager chapter, footer "5/21/84 Hacker /OS/FS.D": FL-4, FL-6–7, FL-52–57, FL-59. FL-n = PDF n + 806 (FL-55 = PDF 861). |

Checked as page images this session: II-121 (Figure 7), FL-54 (Figure 7),
FL-55 (the 591-byte example and the map-entry table), FL-56 (Figure 8) and
FL-57 (Figure 9). Other pages were read in `pdftotext -layout` text with their
printed headers or footers matched to the mapping.

Labels: **[BOTH]** both editions agree; **[DOC85]** 1985 only; **[DOCPE]**
Promotional Edition only (5/21/84 chapter); **[DIFF]** they disagree; **[INF]**
inferred, with the reasoning stated; **[ENG]** ClasSICK proposal; **[OPEN]**
undocumented or unresolved.

Neither source shows January 1984 behavior. The PE chapter is dated 5/21/84
and the 1985 book describes the May 1984 System file. No disk image, boot
block, file-system source code, utility, emulator source or excluded draft was
used. No manual example becomes a fixture.

## 1. Findings in short

1. **The volume header and directory entry are fully specified in both
   editions** [BOTH]. Field offsets and widths match exactly (II-121, II-123;
   FL-54, FL-56). The 64-byte volume information is also the source of the
   in-memory volume control block's bytes 8–72 (FL-59).
2. **Dense 12-bit packing has published support** [DOCPE, INF]. FL-55 gives a
   worked example missing from 1985: "a 400K-byte volume with a 10-block file
   directory and 1K-byte allocation blocks would have a 591-byte block map".
   That volume has about 393–394 allocation blocks. At 1.5 bytes per entry the
   map is 590–591 bytes; with 2 bytes per entry it would be 786–788. Only
   dense packing fits.
3. **The order of the nibbles is still undocumented** [OPEN]. No page in either
   edition shows how two 12-bit entries share three bytes. The lead's R9 gate
   stays closed; this draft proposes a named policy constant (MK-5), like the
   routine-offset base for segments.
4. **The block map is bounded by the two-block master directory** [BOTH, INF].
   "The master directory 'block' always occupies two blocks — the Disk
   Initialization Package varies the allocation block size as necessary to
   achieve this constraint" (II-120; FL-53). That leaves 1024 − 64 = 960 bytes,
   so at most 640 dense entries. The same pages also say the map "continues for
   as many logical blocks as needed" (MQ-3).
5. **drAlBlSt is described differently** [DIFF]. FL-54: "logical block number
   of first allocation block". 1985 (II-121, III-109–110): "first allocation
   block in block map". II-126 adds "the number of the first logical block in
   the block map". Figure 6 in both editions places allocation block 2 at a
   logical block after the directory, which supports the PE reading.
6. **The 400K directory length differs inside the PE itself** [DIFF]. FL-55's
   example uses a 10-block directory; the same page says a 400K volume's
   directory "occupies 12 logical blocks". 1985 keeps only the 12-block
   statement (II-122) and drops the 591-byte example.
7. **The directory can sit inside the allocation blocks** [BOTH]. Its blocks are
   then marked $FFF in the map (II-122–123; FL-55–56). A reader must use
   drDirSt and drBlLen, not assume the directory starts at logical block 4.
8. **The volume tolerates count inconsistencies at mount** [DOC85, INF].
   II-126 documents volume-attribute bits 0–2 "set if inconsistencies were found
   between the volume information and the file directory when the volume was
   mounted". The system records such inconsistencies rather than refusing the
   volume, so count mismatches should be warnings, not refusals (MK-12).
9. **File tags are outside a flat reader and differ by edition** [DIFF]. FL-57
   puts the 12 tag bytes before the 512 data bytes and splits a fork-type byte
   from an attributes byte. II-212 describes a flags word and moves the topic to
   the Disk Driver chapter. A flat 512-byte reader never sees tags.
10. **File size limits differ** [DIFF]. FL-6: "A file can contain anywhere from
    0 to 16,777,216 bytes (16 megabytes)". II-81: "The size of a file is limited
    only by the size of the volume it's on."

## 2. Verified format

### 2.1 Volume layout [BOTH]

From II-119–120 and FL-52–53 (Figure 6, "A 400K-Byte Volume with 1K-Byte
Allocation Blocks"):

| Logical blocks | Content |
| --- | --- |
| 0–1 | System startup information; "zero if not a startup disk" |
| 2–3 | Master directory block: 64 bytes of volume information, then the block map, then unused space |
| 4 … n | File directory (conventional position) |
| n + 1 … | Allocation block 2 onward; the last logical block of a 400K volume is 799 |

- Logical blocks hold 512 bytes of standard information; on Macintosh-
  initialized volumes a sector also carries 12 bytes for the Disk Driver
  (II-119–120; FL-52).
- Allocation blocks are "any integral number of logical blocks" (II-120;
  FL-52) and "occupy multiples of 512 bytes" (II-79; FL-4).
- "In the next logical block following the block map begins the file
  directory" (II-120; FL-53). II-123 and FL-56 then allow it anywhere in the
  allocation blocks if marked $FFF.
- **[DOC85]** II-120 adds that "the information may be different in future
  versions of Macintosh system software", and II-122 and II-123 repeat that
  warning for the volume information and directory. The PE pages have no such
  warnings.

### 2.2 Volume information (master directory block bytes 0–63) [BOTH]

Byte order is the 68000's, most significant byte first, as SPEC-0024 already
decodes. Widths are from Figure 7 (II-121; FL-54, both checked as images).

| Offset | Field | Width | 1985 description (II-121) | PE description (FL-54) |
| --- | --- | --- | --- | --- |
| 0 | drSigWord | word | always $D2D7 | always $D2D7 |
| 2 | drCrDate | long | date and time of initialization | same |
| 6 | drLsBkUp | long | date and time of last backup | same |
| 10 | drAtrb | word | volume attributes | same |
| 12 | drNmFls | word | number of files in directory | number of files in file directory |
| 14 | drDirSt | word | first block of directory | **first logical block** of file directory |
| 16 | drBlLen | word | length of directory in blocks | number of **logical blocks** in file directory |
| 18 | drNmAlBlks | word | number of allocation blocks on volume | same |
| 20 | drAlBlkSiz | long | size of allocation blocks | same |
| 24 | drClpSiz | long | number of bytes to allocate | same |
| 28 | drAlBlSt | word | first allocation block in block map | **logical block number of first allocation block** |
| 30 | drNxtFNum | long | next unused file number | same |
| 34 | drFreeBks | word | number of unused allocation blocks | same |
| 36 | drVN | byte | length of volume name | same |
| 37 | drVN + 1 | bytes | characters of volume name | same |

Further facts:

- drAtrb bit 7: volume locked by hardware; bit 15: locked by software (II-121;
  FL-54). The 1985 in-memory attributes add bits 0–2 and 6 (II-126); those are
  not on-disk facts.
- drClpSiz "is always a multiple of the allocation block size" (II-122; FL-54).
- The volume name is 1–27 printing characters (II-79; FL-4). III-110 gives
  drVN as "volume name preceded by length byte (28 bytes)"; the in-memory copy
  is STRING[27] (II-125; FL-59). 37 + 27 = 64, so the name ends exactly at the
  end of the volume information **[INF]**.
- Dates are seconds since midnight, January 1, 1904 (II-123; FL-56, for the
  file dates; the volume dates use the same wording "date and time").
  Signedness is not stated **[OPEN]**; a reader returns raw 32-bit values.

### 2.3 Volume allocation block map

| Fact | Source |
| --- | --- |
| One 12-bit entry per allocation block | II-122; FL-55 [BOTH] |
| Starts in the master directory block at the byte after the volume information, so at byte 64 of logical block 2 [INF from section 2.2] | II-122; FL-55 [BOTH] |
| "Continues for as many logical blocks as needed" | II-122; FL-55 [BOTH], but see MQ-3 |
| First entry is for allocation block 2; no entries for the startup blocks | II-122; FL-55 [BOTH] |
| Entry 0 = unused; 1 = last block of the file; 2–4095 = number of the next block | II-122; FL-55 [BOTH] |
| Directory blocks inside the allocation area are marked $FFF | II-122–123; FL-55–56 [BOTH] |
| A 400K volume with a 10-block directory and 1K allocation blocks has a 591-byte map | FL-55 [DOCPE], image checked |

**Entry indexing [INF].** Entry i (counting from 0) describes allocation block
i + 2. The manual's own chain example confirms it: a file in blocks 8, 11, 12
and 17 gives entries "0 0 0 0 0 0 11 0 0 12 17 0 0 0 0 1", so entry 6
(block 8) holds 11 and entry 15 (block 17) holds 1. That example is used only to
confirm indexing; it is not a fixture.

**Packing arithmetic [INF].** On an 800-block volume with blocks 0–1 for startup
and a 10-block directory:

- if the master directory's blocks 2–3 are excluded too, 786 logical blocks
  remain, giving 393 allocation blocks and 589.5 → 590 bytes at 1.5 bytes each;
- if only the startup blocks are excluded, 394 allocation blocks give exactly
  591 bytes.

Either way the printed 591 matches 12 bits per entry stored densely. Sixteen
bits per entry would need 786–788 bytes. The one-byte gap is unexplained (MQ-2).

**Packing order [OPEN].** Neither edition shows which bits of the three bytes
belong to which entry. Section 6 (MK-5) lists the candidates.

**Number of entries.** drNmAlBlks gives the count. The map length is then
ceil(12 × drNmAlBlks / 8) bytes under dense packing **[INF]**. Entry values 2–
4095 name a next block, so allocation block numbers run at most to 4095 and
drNmAlBlks is at most 4094 **[INF]**. Within the two-block master directory, at
most 640 dense entries fit **[INF]**.

### 2.4 File directory and entries

Facts [BOTH] (II-122–123; FL-55–56, Figure 8 checked as an image in both):

| Offset | Field | Width | Meaning |
| --- | --- | --- | --- |
| 0 | flFlags | byte | bit 7 = 1 if entry used; bit 0 = 1 if file locked |
| 1 | flTyp | byte | version number |
| 2 | flUsrWds | 16 bytes | information used by the Finder |
| 18 | flFlNum | long | file number |
| 22 | flStBlk | word | first allocation block of data fork |
| 24 | flLgLen | long | logical end-of-file of data fork |
| 28 | flPyLen | long | physical end-of-file of data fork |
| 32 | flRStBlk | word | first allocation block of resource fork |
| 34 | flRLgLen | long | logical end-of-file of resource fork |
| 38 | flRPyLen | long | physical end-of-file of resource fork |
| 42 | flCrDat | long | creation date and time |
| 46 | flMdDat | long | modification date and time |
| 50 | flNam | byte | length of file name (the PE labels it flName) |
| 51 | flNam + 1 | bytes | characters of file name |

Rules stated in the text:

- An entry is 51 bytes plus one per name character; "Entries are always an
  integral number of words and don't cross logical block boundaries"
  (II-122; FL-55). An entry's extent is therefore 51 + length, rounded up to
  even **[INF]**, as the filename review already recorded.
- flStBlk and flRStBlk are 0 if the fork doesn't exist (II-123; FL-56).
- When a file is deleted, "its entry in the file directory is cleared, and all
  blocks used by that file on the volume are released" (II-123; FL-56). Whether
  later entries in the block move up is not stated (MQ-5).
- flUsrWds is "information used by the Finder", 16 bytes. II-84 defines FInfo
  (fdType, fdCreator, fdFlags, fdLocation, fdFldr), which is also 16 bytes. The
  field most likely holds an FInfo record **[INF]**; a reader should return the
  raw 16 bytes and let a later layer interpret them.
- File names are 1–255 printing characters excluding colons, compared without
  case but with diacritics; version numbers are 0–255 (II-81; FL-6). The
  filename review's carry-forward choices apply unchanged.
- Directory size example: average 20-character names give seven entries per
  logical block (II-122; FL-55) **[BOTH]**; 51 + 20 = 71 → 72 bytes, and
  7 × 72 = 504 ≤ 512 **[INF]**.

### 2.5 Forks and end-of-file

- A file has a data fork and a resource fork (II-81; FL-6).
- "A file's maximum size is defined by its physical end-of-file, which is 1
  greater than the number of the last byte in its last allocation block"; the
  logical end-of-file is the number of bytes in the file (II-81; FL-7).
  Physical EOF is therefore the number of allocation blocks in the fork times
  the allocation block size **[INF]**.
- "The physical end-of-file is always greater than the logical end-of-file"
  (II-81; FL-7) **[BOTH]**, with the example of an empty file in a 1K block:
  logical 0, physical 1024. An allocated empty fork is therefore valid. Whether
  a fork whose data exactly fills its blocks (logical = physical) can occur is
  not stated (MQ-6).
- **[DIFF]** FL-6 limits a file to 16,777,216 bytes; II-81 says only the
  volume limits it.

### 2.6 Neighboring facts, outside a flat reader

- **File tags [DIFF].**
  - FL-57 (Figure 9, image checked): 12 bytes "preceding" the 512: file
    number (long), fork type (byte, bit 1 = resource fork), file attributes
    (byte, bit 7 = open, bit 0 = locked), file sequence (word, logical block
    sequence number from 0) and modification date (long).
  - II-212: tags held in a low-memory buffer by the Disk Driver: file number
    (long), flags (word, bit 1 = resource fork), logical block number (word)
    and date (long).

  The two layouts disagree on whether the resource-fork flag is bit 1 of byte 4
  or bit 1 of the word at byte 4 (byte 5). This matters only to a future tag-
  aware recovery tool.
- **In-memory structures.** The VCB, file control blocks and the in-memory map
  copy (II-124–126; FL-58–60) describe the File Manager's memory, not the disk.
  They are cited only for the drVN width and the mount-time inconsistency bits.
- **Initialization.** DIZero "writes the volume information, a block map, and a
  file directory as for a volume with no files" (II-399). How the package chose
  directory length or allocation size is not documented.

## 3. Edition differences

| Item | 1985 (SRC-0071) | Promotional Edition (FL, 5/21/84) | Source |
| --- | --- | --- | --- |
| drDirSt, drBlLen wording | "first block", "length in blocks" | "first logical block", "number of logical blocks" | II-121; FL-54 |
| drAlBlSt wording | "first allocation block in block map"; VCB prose "first logical block in the block map" | "logical block number of first allocation block"; VCB comment "first block in block map" | II-121, II-126, III-110; FL-54, FL-59 |
| 591-byte map example with a 10-block directory | Absent | Present | FL-55 |
| 400K directory length | 12 logical blocks | 12 logical blocks (and 10 in the example on the same page) | II-122; FL-55 |
| Future-format warnings | Present (II-120, II-122, II-123) | Absent on the checked pages | — |
| File tags | Disk Driver chapter; flags word; "In addition to the 512 bytes" | File Manager chapter; fork-type byte plus attributes byte; tags "preceded" the data | II-212; FL-57 |
| File size limit | Volume size only | 16,777,216 bytes | II-81; FL-6 |
| Version-number advice | Resource Manager, Segment Loader and Standard File "won't operate on files with nonzero version numbers" | Resource Manager and Segment Loader won't (printed "file numbers"); "the Standard File Package clears version numbers" | II-81; FL-6 |
| Name of byte 50 | flNam | flName | II-123; FL-56 |

## 4. Open questions

| ID | Question | Notes |
| --- | --- | --- |
| MQ-1 | Bit and nibble order of two 12-bit entries in three bytes (the lead's R9) | Dense packing is supported by FL-55; the order isn't. Settle by eligible documentation or an approved observation (test plan probe MO-1). |
| MQ-2 | Why the FL-55 example gives 591 bytes rather than 590 | Counting 394 blocks (master directory not subtracted) gives 591 exactly. Doesn't affect the dense-versus-16-bit conclusion. |
| MQ-3 | Whether the map may extend past logical block 3 | "Always occupies two blocks" against "as many logical blocks as needed". A volume prepared by another initializer may differ. |
| MQ-4 | Exact meaning of drAlBlSt | PE wording and both Figure 6 versions support "logical block of allocation block 2"; 1985 wording is ambiguous. |
| MQ-5 | Whether a deleted entry leaves a hole followed by live entries in the same logical block, and what fills the tail of a block | "Cleared" doesn't say whether bytes are zeroed or entries compacted |
| MQ-6 | Whether logical EOF can equal physical EOF | II-81 and FL-7 say physical is "always greater"; an exactly full fork contradicts that unless an extra block is always allocated |
| MQ-7 | Logical and physical EOF values of an absent fork | Only the start block 0 is documented |
| MQ-8 | Meaning of $FFF if a volume had 4094 allocation blocks, so that 4095 is also a valid block number | Practically excluded by the 640-entry master directory limit, if MQ-3 holds |
| MQ-9 | Whether a directory inside the allocation area must cover whole allocation blocks | Undocumented |
| MQ-10 | Signedness of dates and file numbers; meaning of flFlags bits 1–6 | Undocumented |
| MQ-11 | Which files the File Manager checks for consistency at mount, and which inconsistencies it detects | II-126 records only that some are detected |
| MQ-12 | January 1984 applicability of every fact above | Needs owner-approved observation |

## 5. Assurance scope

A reader can make three different promises. The draft keeps them separate so
that no case claims more than its scope:

1. **Header safety.** All regions lie inside the image and don't overlap.
2. **Fork safety.** One fork's chain is well formed and its bytes come from
   allocation blocks inside the image.
3. **Volume audit.** Every live fork is checked together: no block belongs to
   two chains or twice to one chain, no chain enters a free or directory-marked
   block, and counts agree with the map and directory.

The filename review's duplicate-identity reporting belongs to the volume audit.

## 6. Proposed engineering decisions (for lead review)

| ID | Decision | Recommendation |
| --- | --- | --- |
| MK-1 | Input | One immutable, caller-supplied flat image of whole 512-byte logical blocks: length a positive multiple of 512 and at least 4 blocks. No tags, sector interleave, GCR or floppy geometry; a separate adapter produces this image. The image length must be representable in 32 bits. |
| MK-2 | Decoding | Most significant byte first; words and longs unsigned; dates and file numbers returned as raw 32-bit values. Every sum and product checked before use. |
| MK-3 | Header acceptance | Refuse unless: signature $D2D7; drAlBlkSiz a nonzero multiple of 512; drNmAlBlks from 1 to 4094; drVN length at most 27; directory and allocation regions inside the image. A drVN length of 0 is reported as anomalous, not refused. |
| MK-4 | Map extent | Map starts at image byte 1088 (block 2, byte 64) and is ceil(12n/8) bytes. Strict default: it ends by byte 2048, the end of block 3. A named relaxed policy may let it run on, provided it ends before the directory and the first allocation block. |
| MK-5 | Packing order (MQ-1) | One named profile constant, like the segment routine-offset base. Candidates for entries 2j and 2j+1 in bytes b0, b1, b2: **P-A** (bit stream, most significant first) e₂ⱼ = b0·16 + b1 div 16, e₂ⱼ₊₁ = (b1 mod 16)·256 + b2; **P-B** (least significant first) e₂ⱼ = b0 + (b1 mod 16)·256, e₂ⱼ₊₁ = b1 div 16 + b2·16. Default P-A as the plain reading for a most-significant-first machine, flagged as unverified. Refuse 16-bit entries as contrary to FL-55. No compatibility claim for fork extraction until MQ-1 is settled. |
| MK-6 | Regions | Startup [0,2), master directory [2,4), directory [drDirSt, drDirSt + drBlLen) and allocation area [drAlBlSt, drAlBlSt + n·k) with k = drAlBlkSiz/512. Directory and allocation area must not overlap blocks 0–3. The directory either lies wholly before the allocation area, or every allocation block it touches is $FFF in the map; otherwise refuse. |
| MK-7 | Directory traversal | Scan each directory block from offset 0. If flFlags bit 7 is set, require 51 + length ≤ 512 − offset, then advance by the even-rounded extent. If bit 7 is clear, stop scanning that block, continue with the next block, and report any nonzero bytes after the stop point as "unexamined residue". Never end the whole directory early. Keep version and raw name bytes (filename review). |
| MK-8 | Chain validation | Start block in [2, n + 1]. Each entry followed must be 1 (end) or in [2, n + 1]; 0 or $FFF inside a chain is corruption. Stop with a cycle error after n steps. Physical EOF must equal chain length × drAlBlkSiz; logical EOF ≤ physical. Logical = physical is accepted without a diagnostic (MQ-6). |
| MK-9 | Absent fork | Start 0 requires logical and physical EOF of 0; otherwise report an inconsistency and refuse that fork. An allocated fork with logical EOF 0 is valid (II-81). |
| MK-10 | Validation scope | Fork read: validates only its chain (scope 2). Volume audit: validates all live forks with a caller-supplied visited bitmap of ceil(n/8) bytes, at most 512 (scope 3), and reports cross-links, chains entering $FFF blocks, allocated blocks reached by no chain, and duplicate identities. |
| MK-11 | Failure contract | Preflight the whole chain before any output. A fork copy needs caller capacity ≥ logical EOF and writes nothing on failure. An extent iterator alternative returns image spans with no copy. Reports are bounded and say which field or block failed. No heap allocation or recursion. |
| MK-12 | Count mismatches | drNmFls, drFreeBks and drNxtFNum mismatches are warnings, following II-126's mount-time inconsistency bits. |
| MK-13 | Size limits | Accept any fork whose blocks fit the volume. Warn above 16,777,216 bytes (FL-6). |
| MK-14 | Flags | Return lock bits, flFlags, flTyp and flUsrWds raw. The reader never writes. |
| MK-15 | Out of scope | Tags, startup-block content, writing and allocation, Finder interpretation, name comparison beyond the filename review's modes, mounting and any File Manager trap. |

## 7. Dependencies

| Need | State |
| --- | --- |
| Flat image from a disk | None; a separate physical-format adapter |
| Name comparison and duplicate reporting | Filename review choices (SRC-0109) |
| Feeding an application's resource fork to SPEC-0024 | Copy-out (MK-11) produces the immutable buffer SPEC-0024 reads |
| Application selection | flUsrWds file type, if a launch contract chooses to use it |
| Packing order | MQ-1; probe MO-1 is not authorized |

## 8. Citation record

- Page images viewed this session: II-121, FL-54, FL-55, FL-56, FL-57.
- Read in text with printed headers or footers checked: II-79, II-81–82,
  II-84, II-119–120, II-122–123, II-125–126, II-212, II-399, III-109–110,
  FL-4, FL-6–7, FL-52–53, FL-59.
- The FL mapping (n + 806) was confirmed on FL-4, FL-6, FL-52 to FL-58 and
  FL-59 by their printed page numbers and the 5/21/84 footer.
- The packing arithmetic in 2.3 and the entry-size example in 2.4 were
  recomputed by script.
- Exposure: the File Manager chapters also show Pascal record declarations
  (VCB, FInfo) and routine parameter tables. Only field names, widths and
  meanings were used; no sample code or equate text was copied.
