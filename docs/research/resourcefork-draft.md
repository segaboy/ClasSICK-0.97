# Resource fork reader — research draft, 2026-10-12

Research draft prepared by Claude for the implementation lead. It is not a
specification and assigns no stable identifiers. It changes no code and no
other file. It proposes a minimal, bounded, read-only parser over a
caller-supplied byte buffer holding one resource fork, with lookup by resource
type and ID. It serves step 5 of the
[68000 application runtime plan](../development/m68k-runtime-plan.md) and
refines section 2 of [application loading](application-loading.md). Its
companion is the [test plan](resourcefork-test-plan.md).

## Sources, identity checks and labels

Only eligible published manuals are used. No manual sample code, Apple
resource, application, disk image, ROM or emulator source is an input.

| Source | Identity verified 2026-10-12 | Page mapping used, and how it was checked |
| --- | --- | --- |
| **SRC-0071**, *Inside Macintosh* I–III (Addison-Wesley, 1985), owner's PDF | 19,245,372 bytes; SHA-256 `b65fe8efe782799a333a0b59b225e2bbaf9e2e150dc949dd555571971b331d97`; 1,284 pages; producer ABBYY FineReader 9.0, created 2008-11-18. Matches the SRC-0071 record. | Volume I printed page = PDF − 10; Volume III = PDF − 1003. Checked against the printed footer of every page cited (I-4, I-86, I-104 to I-135, III-25, III-39). |
| **SRC-0068**, *Inside Macintosh* Promotional Edition (Apple, March 1985), local scan | 53,888,388 bytes; SHA-1 `4ed5b3c20289835996b160d7ab3a628f497f13c5` (matches SRC-0068's archive.org record); SHA-256 `924902074a9798457949c46f83ac016c98b10f50258ef36c277dcd0f8278b237` (matches the local scan in SRC-0089); 1,326 pages. | Resource Manager chapter, running footer "11/28/84 Rose-Anders /RMGR/…". Chapter page n = PDF n + 118, checked against the printed header of every page cited (8–14, 17, 30, 34–41, 46). |
| **SRC-0097**, Motorola *M68000 Family Programmer's Reference Manual* (1992) | As recorded by the project: read through web parsing, no local PDF hash. | §1.7.2, printed 1-27, for memory byte order only. |

Text came from poppler `pdftotext -layout` 24.02.0. Page images were checked for
Figure 6 and Figure 10 in SRC-0071 (I-111, I-131) and Figure 6 in SRC-0068
(RM-13). Citations are printed pages: **I-129** is SRC-0071 Volume I page 129;
**RM-35** is page 35 of the SRC-0068 Resource Manager chapter.

Labels:

- **[BOTH]** documented in SRC-0071 and SRC-0068 with the same meaning.
- **[DOC85]** documented in SRC-0071 only. **[DOCPE]** documented in SRC-0068
  only.
- **[DIFF]** the two editions disagree; both readings are kept.
- **[INF]** inferred from documented facts; the reasoning is stated.
- **[ENG]** original engineering proposal for ClasSICK.
- **[OPEN]** undocumented or unresolved (section 7).

**January 1984.** Neither source shows January 1984 behavior. SRC-0071
describes ROM version 105 and the System file of May 2, 1984 (I-4). The
SRC-0068 chapter is dated 11/28/84. The format may have differed in January
1984; RF-8 tracks this.

## 1. Scope

In scope **[ENG]**:

- Validate the structure of one whole resource fork held in a caller-supplied,
  read-only byte buffer of known length.
- Find one resource by its four-byte type and signed 16-bit ID. Return its
  attribute byte, the position and length of its data within the buffer, and
  the position and length of its name, if it has one.
- Optionally audit a fork for documented-format conformance, for fixtures and
  compatibility reports (section 5.4).

Out of scope: the Resource Manager's behavior (search order, current file,
handles, loading into a heap, preloading, purging, result codes and
`ResError`); lookup by name; writing, updating or compaction; the meaning of
any resource's contents; the meaning of file attributes; getting the fork's
bytes from a disk (the caller supplies them).

## 2. Published facts: the format

All offsets below are from the start of the structure named. All fields are
unsigned binary numbers unless the source says otherwise; byte order is in
section 3.

### 2.1 File layout

| Bytes at | Width | Contents | Source |
| --- | --- | --- | --- |
| 0 | 4 | Offset from beginning of resource file to resource data | [BOTH] I-129; RM-34 |
| 4 | 4 | Offset from beginning of resource file to resource map | [BOTH] I-129; RM-34 |
| 8 | 4 | Length of resource data | [BOTH] I-129; RM-34 |
| 12 | 4 | Length of resource map | [BOTH] I-129; RM-34 |
| 16 | 112 | 1985: "Reserved for system use". 11/28/84: "Partial copy of directory entry for this file", "used by the Finder" | [DIFF] I-129; RM-34 |
| 128 | 128 | Available for application data; "may be whatever you want" | [BOTH] I-129; RM-34 |

- "All offsets and lengths in the resource file are given in bytes."
  [BOTH] I-129; RM-34.
- Figure 9 labels the header, the 112 bytes and the 128 bytes together as 256
  bytes, followed by the resource data and then the resource map [BOTH] I-128;
  RM-34. The resource data follows the application-data space (I-129; RM-35),
  and the map begins after the resource data (I-129; RM-35).
- Neither edition says whether a reader must reject a file whose header points
  elsewhere, leaves gaps, or has bytes after the map [OPEN, RF-5].

### 2.2 Resource data

For each resource: 4 bytes, the length of the following resource data; then
that many bytes of data [BOTH] I-129; RM-35. A reference locates the 4-byte
length, not the first data byte (section 2.5).

### 2.3 Resource map, fixed part

| Map bytes at | Width | Contents | Source |
| --- | --- | --- | --- |
| 0 | 16 | "0 (reserved for copy of resource header)" | [BOTH] I-129; RM-35 |
| 16 | 4 | "0 (reserved for handle to next resource map to be searched)" | [BOTH] I-129; RM-35 |
| 20 | 2 | "0 (reserved for file reference number)" | [BOTH] I-129; RM-35 |
| 22 | 2 | Resource file attributes | [BOTH] I-129; RM-35 |
| 24 | 2 | Offset from beginning of resource map to type list | [BOTH] I-129; RM-35 |
| 26 | 2 | Offset from beginning of resource map to resource name list | [BOTH] I-129; RM-35 |

- The three reserved fields are documented as 0 in the file. After reading the
  map into memory, the Resource Manager stores its own information there
  [BOTH] I-129; RM-35.
- File-attribute masks: `mapReadOnly` 128, `mapCompact` 64, `mapChanged` 32,
  "bits in the low-order byte of a word" [DOC85] I-126. Whether the 2-byte file
  field holds that word exactly is not stated [OPEN, RF-9]. The reader reports
  the raw field and interprets nothing.
- "The resource map continues with a type list, reference lists, and a
  resource name list" [BOTH] I-129; RM-35.

### 2.4 Type list

| Type-list bytes at | Width | Contents | Source |
| --- | --- | --- | --- |
| 0 | 2 | Number of resource types in the map minus 1 | [BOTH] I-130; RM-35 |
| 2 + 8i | 4 | Resource type | [BOTH] I-130; RM-35 |
| 6 + 8i | 2 | Number of resources of this type in the map minus 1 | [BOTH] I-130; RM-35 |
| 8 + 8i | 2 | Offset from beginning of type list to reference list for resources of this type | [BOTH] I-130; RM-35 |

- The count word is the first row of the type list's own table, so the map's
  type-list offset and every reference-list offset are measured from that count
  word [BOTH] I-130; RM-35. Figure 10 is consistent (I-131; RM-37).
- "The reference lists are contiguous and in the same order as the types in the
  type list" [BOTH] I-130; RM-35; the 11/28/84 summary repeats "contiguous, same
  order as in type list" (RM-46).
- The type list "is followed by the reference list for each type" [BOTH]
  I-130; RM-35.

### 2.5 Reference list entry (12 bytes)

| Entry bytes at | Width | Contents | Source |
| --- | --- | --- | --- |
| 0 | 2 | Resource ID | [BOTH] I-130; RM-36 |
| 2 | 2 | Offset from beginning of resource name list to length of resource name, or −1 if none | [BOTH] I-130; RM-36 |
| 4 | 1 | Resource attributes | [BOTH] I-130; RM-36 |
| 5 | 3 | Offset from beginning of resource data to length of data for this resource | [BOTH] I-130; RM-36 |
| 8 | 4 | "0 (reserved for handle to resource)" | [BOTH] I-130; RM-36 |

**System references [DIFF].** The 11/28/84 chapter describes a second kind of
entry, "of historical interest only" because the Finder never used it (RM-37).
Attribute bit 7 marks it (`resSysRef` = 128, RM-39). In such an entry the 3-byte
field is "0 (ignored)", and the 4-byte field holds a resource specification:
the ID in the high-order word, and a name-list offset or −1 in the low-order word
(RM-41). SRC-0071 has no system references. Its Figure 6 marks bits 7 and 0
"reserved for use by the Resource Manager" (I-111). A naive reader would take a
system reference's zero data offset as a real one and return another resource's
data; section 5.3 avoids that.

### 2.6 Resource name list

For each name: 1 byte, the length of the name; then that many characters
[BOTH] I-130; RM-36. The name list "follows the reference list" [BOTH] I-130;
RM-36. **[INF]** Being last in the map (I-129; RM-35), it runs from its offset
to the map's end; no field gives its length.

### 2.7 Types, IDs, names and attributes

- **Type.** Four characters; uppercase and lowercase are distinguished
  [BOTH] I-107–108; RM-8–9. SRC-0071 adds "printing or nonprinting" (I-107);
  SRC-0068 says "a sequence of four characters" (RM-8).
- **ID.** A Pascal INTEGER: 2 bytes, two's complement (I-86). Ranges by
  convention: −32768 to −16385 reserved; −16384 to −1 for system resources owned
  by other system resources; 0 to 127 for other system resources; 128 to 32767
  for applications [BOTH] I-108–109; RM-9–10. These are conventions, not
  validity rules.
- **Duplicate IDs [DIFF].** 1985: the ID "should be unique within each resource
  type"; if the same ID is assigned twice, "the second assignment of the ID will
  override the first", making the first "inaccessible by ID" (I-108). 11/28/84:
  "must be unique", and the first becomes "inaccessible" (RM-9). Both describe
  assignment through the Resource Manager, not what a reader should do with a
  file that already holds duplicates [OPEN, RF-6].
- **Names [DIFF].** 1985: "should be unique within each type" (I-110). 11/28/84:
  "must be unique within each type" (RM-11). Comparison ignores case but not
  diacritical marks [BOTH] I-110; RM-11. Name lookup is out of scope.
- **Attributes.** `resSysHeap` 64, `resPurgeable` 32, `resLocked` 16,
  `resProtected` 8, `resPreload` 4, `resChanged` 2 [BOTH] I-111; RM-13.
  Applications should not change bit 0 or 7 [BOTH] I-112; RM-13. `resChanged`
  "must be 0 in the resource file" [BOTH] I-112; RM-14. Bit 7: see 2.5.
- **Writer limit.** "The maximum size for a resource to be written to a resource
  file is 32K bytes" (I-125); RM-30 says the same for resources. What a reader
  should do with a larger resource is not stated [OPEN, RF-7].
- **Empty file.** CreateResFile creates a resource file "containing no resource
  data" (I-114); 11/28/84 adds "or copy of the file's directory entry" (RM-17).
  Neither shows the empty map's bytes [OPEN, RF-3].

## 3. Byte order and number encodings

- **Byte order is not stated** in either edition's format sections.
- **[INF] Most significant byte first** for every 2-, 3- and 4-byte field.
  Reasoning: the 68000 stores the most significant byte of a word or long word at
  the lower address (SRC-0097 §1.7.2, 1-27); the Resource Manager reads the map
  into memory and works on it there (I-129; RM-35); Volume III ties
  even-addressed bytes to the upper byte of the data bus (III-25, III-39). The
  3-byte data offset's position after the attribute byte is documented (I-130);
  its byte order is part of this inference. RF-1 tracks confirmation.
- **Counts** are stored as "number … minus 1" [BOTH] I-130; RM-35.
- **[INF] Zero types.** Under the minus-one rule, a map with no types stores −1
  (`$FFFF`). Reading `$FFFF` as 65,536 types is structurally impossible: the type
  list alone would be 524,290 bytes, beyond the 16-bit offset that must reach
  the first reference list. So `$FFFF` in the type count means zero types.
- **Zero resources of a type** would also store `$FFFF`, but here 65,536
  resources is not structurally impossible, so the reading is ambiguous
  [OPEN, RF-3]; decision L-2.
- **Signedness.** IDs are signed (I-86, I-108). The name offset uses −1 as "none"
  (I-130). Whether other 2-byte offsets, the 3-byte offset and the 4-byte
  lengths are signed is not stated [OPEN, RF-2]; decision L-8.

**[INF] Reach limits** that follow from field widths: the type list and name
list must start within 65,535 bytes of the map's start; each reference list
within 65,535 bytes of the type list's start; each name within 65,534 bytes of
the name list's start (`$FFFF` is "none"); each resource's length field within
16,777,215 bytes of the data's start. A name has at most 255 characters.

## 4. What this draft does not infer

No alignment requirement for any field or resource data; none is documented.
No ordering of entries within a reference list, such as sorted IDs. No meaning
for the 112-byte and 128-byte areas. No validity rule from the ID ranges. No
case folding of types. Nothing about how Apple's Resource Manager stored or
searched maps internally.

## 5. Proposed reader [ENG]

### 5.1 Interface sketch

Names and types are placeholders for the lead. Freestanding C11; no
allocation, no global state, no host I/O.

- `open(bytes, length, view, report)` validates the fork (5.2). On success the
  view borrows the buffer and records the decoded positions. On failure the view
  is unchanged.
- `find(view, type[4], id, entry, report)` looks up one resource (5.3). The entry
  gives: the attribute byte; the absolute offset and length of the data, not
  counting the 4-byte length field; whether a name exists, and its absolute
  offset and length; the absolute offset of the 12-byte reference entry, for
  diagnostics.
- `audit(view, scratch, scratch_length, report)` is optional (5.4).
- **Results:** `OK`, `NOT_FOUND`, `ARGUMENT`, `TRUNCATED` (a structure the
  header declares runs past the buffer), `OUT_OF_RANGE` (a structure lies
  inside the buffer but outside the region that should contain it), `OVERLAP`,
  `OVERFLOW` (a position cannot be represented as a 32-bit file offset),
  `NAME`, `DUPLICATE_TYPE`, `DUPLICATE_ID`, `SYSTEM_REFERENCE`, and, in audit
  only, `NONCONFORMANT`.
- The report names the result, the field, and the absolute offset of the field
  that failed.
- The reader works on host buffer offsets, never guest addresses. A later
  Resource Manager contract decides how fork bytes in guest memory reach it.

### 5.2 Validation at open

Checks run in this order and the first failure is reported (decision L-10).
"Region" means a half-open byte range; overlap checks apply only to non-empty
regions. Every sum is checked: a carry out of 32 bits is `OVERFLOW` (L-9).

1. **Arguments.** A null buffer, view or report is `ARGUMENT`. A length below
   16 is `TRUNCATED`.
2. **Header.** Read the four fields. The data end (data offset + data length)
   and map end (map offset + map length) must not overflow, and must not exceed
   the buffer length (`TRUNCATED`).
3. **Regions.** Header region [0, 16), data region and map region must not
   overlap one another (`OVERLAP`). The 240 bytes after the header and the
   documented order of data then map are audit checks under the tolerant policy
   (L-1).
4. **Map fixed part.** Map length at least 30: 28 fixed bytes plus the 2-byte
   type count (`OUT_OF_RANGE`).
5. **List positions.** The type-list offset must be at least 28, so the list
   does not overlap the fixed part (`OVERLAP`), and offset + 2 must not exceed
   the map length (`OUT_OF_RANGE`). The name-list offset must be at least 28 and
   at most the map length (`OUT_OF_RANGE`); it may equal the map length, which
   is an empty name list.
6. **Type list.** N = 0 when the count field is `$FFFF`, otherwise field + 1.
   The list's 2 + 8N bytes must end within the map (`OUT_OF_RANGE`) and at or
   before the name list (`OVERLAP`). The documented order is type list,
   reference lists, name list.
7. **Reference lists, in type-list order.** For type i, M = field + 1, or the L-2
   rule for `$FFFF`. The list must start at or after the end of the type list,
   must start at or after the end of the previous type's list, and must end at or
   before the name list (`OVERLAP`). This enforces the documented "contiguous and
   in the same order" (2.4) as non-overlapping order; exact contiguity, with no
   gaps, is an audit check (L-1).
8. **Each entry.**
   - **Name.** If the offset is not `$FFFF`: name list start + offset + 1 must
     not exceed the map end, and neither may the end of the name's characters
     (`NAME`).
   - **Data.** If attribute bit 7 is clear: offset + 4 must not exceed the data
     length, and neither may offset + 4 + resource length (`OUT_OF_RANGE`, or
     `OVERFLOW` on carry). If bit 7 is set, data is not validated (L-4).

**Bounded work.** Step 7 forbids reference lists from overlapping, so the total
number of type and reference entries is at most map length ÷ 8. Open reads each
entry once: time linear in map length, constant memory.

### 5.3 Lookup

1. Scan the whole type list and count entries equal to the requested four bytes,
   compared exactly with no case folding (I-108). None: `NOT_FOUND`. More than
   one: `DUPLICATE_TYPE`; no entry is chosen (L-3).
2. Scan that type's whole reference list and count exact signed 16-bit ID
   matches. None: `NOT_FOUND`. More than one: `DUPLICATE_ID` (L-3).
3. One match with bit 7 set: `SYSTEM_REFERENCE`, returning the attribute byte
   and the raw 4-byte field but no data (L-4).
4. Otherwise `OK` with the spans that open already validated.

Lookup is O(N + M), changes no state, and returns only positions already shown
to be inside the buffer and their regions. Duplicates elsewhere in the fork do
not affect lookups of other keys; finding them is audit work.

### 5.4 Audit (optional)

The audit reports each departure from the documented format as `NONCONFORMANT`,
with field and offset. It does not stop at the first. It is for our generator,
the fixtures and compatibility reports, not for lookups.

- **Layout.** Data region not at offset 256; map not immediately after
  the data; type list not at map offset 28; reference lists not exactly
  contiguous from the end of the type list; name list not immediately after the
  last reference list; bytes after the map end.
- **Documented zero values.** Nonzero bytes in the map's 22 reserved bytes or in
  any handle field; `resChanged` set in any entry.
- **Bits and counts.** Bit 0 set; bit 7 set; a `$FFFF` per-type count.
- **Unique keys.** Duplicate types, or duplicate IDs within a type.
- **Shared spans.** Data spans of different resources that overlap; shared or
  overlapping names.
- **Writer limit.** A resource longer than 32,768 bytes.

Duplicate and overlap detection needs a sort or bitmap, so the caller supplies
scratch memory sized from the counts open returns; without enough, the audit
returns `ARGUMENT` before reading anything.

### 5.5 Arithmetic and portability

- Use one checked 32-bit addition helper for every position. Do not multiply by
  12 or 8 through a general 32-bit multiply: on the 68000 that may pull in a
  runtime helper the project audits. Shifts and adds suffice.
- The reader must give identical results on hosted x64 and x86, Clang and GCC,
  and the 68000 build, under the project's existing compiler and helper audits.

## 6. Decisions for the implementation lead

| ID | Decision | Options | Recommendation |
| --- | --- | --- | --- |
| L-1 | Layout strictness at open | Tolerant (in bounds, no overlaps, documented order as non-overlap) or strict (every 5.4 layout rule) | Tolerant reader; strict rules in audit |
| L-2 | Per-type count `$FFFF` | Zero resources, or reject | Zero, flagged by audit |
| L-3 | Duplicate types or IDs | Error with no winner, first match, or last match | Error; the "second assignment overrides" text describes assignment, not file order |
| L-4 | Attribute bit 7 | 11/28/84 reading: system reference, no data returned, data not validated; or 1985 reading: reserved bit, entry treated as ordinary | 11/28/84 reading; safe under both editions |
| L-5 | Documented-zero fields nonzero, `resChanged` set | Accept and flag in audit, or reject | Accept and flag |
| L-6 | Overlapping data spans or shared names between resources | Accept and flag, or reject at open (needs scratch) | Accept and flag |
| L-7 | Resource longer than the 32K writer limit | Accept, or reject | Accept; flag in audit |
| L-8 | Signedness of 2-byte offsets, 3-byte offset and 4-byte lengths | Unsigned (−1 only as the name sentinel), or signed | Unsigned |
| L-9 | Overflow arithmetic | Checked 32-bit, or 64-bit intermediates | Checked 32-bit; `OVERFLOW` means the position needs more than 32 bits |
| L-10 | Error precedence | Fixed check order in 5.2, first failure reported | Fixed order |
| L-11 | API names, result codes, where the module lives (`formats/resourcefork/` is reserved) | Lead's choice | — |
| L-12 | Whether the reader records the 112- and 128-byte areas for diagnostics | Ignore, or expose raw spans | Expose raw spans only |

## 7. Open questions

| ID | Question | How it might be resolved |
| --- | --- | --- |
| RF-1 | Byte order is inferred, not stated in the format sections | Locally hashed SRC-0097 §1.7.2; later owner observation |
| RF-2 | Signedness of offsets and lengths | Further published sources; observation |
| RF-3 | Bytes of an empty map, and whether a type with zero resources can exist on disk | Observation of files from the period |
| RF-4 | What January 1984 files hold in the 112 bytes, and whether system references (bit 7) occur in them | Observation; RM-37 calls them historical as of 11/28/84 |
| RF-5 | Whether period software accepted gaps, trailing bytes, data before byte 256, map before data, or nonzero reserved fields | Observation |
| RF-6 | Which entry the Resource Manager returned when a file held duplicate types or IDs | Observation; the manuals describe assignment only |
| RF-7 | Whether files can hold resources over 32K bytes, and how they were read | Observation |
| RF-8 | Whether the format was identical in January 1984 | Owner-held January 1984 reference media |
| RF-9 | Whether the 2-byte file-attributes field is the word that GetResFileAttrs returns (I-126) | Further sources; observation |

Observation means the owner's own legally held reference systems, under an
approved local protocol and only with his go-ahead.

## 8. Notes on the existing application-loading record

Section 2 of [application loading](application-loading.md) is accurate in
summary but omits three documented points: the map's reserved fields and the
handle fields are documented as 0 in the file (I-129, I-130); `resChanged` must
be 0 in the file (I-112); and the 11/28/84 system-reference format (RM-37–41).
This draft does not edit that file.

Claude (Anthropic; session configured as `claude-opus-5-5`) prepared this draft;
human provenance review pending.
