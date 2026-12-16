# MFS read-only volume reader — test plan draft, 2026-10-14

Research draft prepared by Claude at the owner's request, companion to the
[format draft](mfs-format-draft.md). It describes fixtures and expected results
only. It contains no generator, fixture bytes for a real volume, code or
executed test, assigns no stable identifiers and is not committed.

Checked repository state: `C:\Repos\ClasSICK-0.97` at HEAD `33e203f`.

## 1. Ground rules

- Every expected result cites a published fact or inference in the format draft,
  or a proposed decision MK-n. A case tied to an MK decision tests ClasSICK's
  chosen policy, not Apple's behavior.
- Fixtures are synthetic flat images built by an independently written
  generator from the values below. No disk image, Apple-initialized volume,
  boot block, manual example or file-system source code is an input. The
  manual's own chain example (blocks 8, 11, 12, 17) is deliberately not reused.
- **Packing (MQ-1) is not settled here.** Every fixture exists in two encodings,
  one per packing policy (P-A and P-B in MK-5). A fixture is valid only under
  its own policy. Passing shows that ClasSICK honors its selected policy, not
  that the policy matches real disks.
- The oracle computes expected values from the declared fixture fields with the
  formulas in the format draft, never from the reader's output.
- No observation is authorized; section 9 lists gated probes for the record.
- Labels are temporary: group letter plus number.

## 2. Observables

- **Result:** success, or refusal with a category (argument, truncated,
  overlap, out of range, format, corrupt chain, cycle, capacity) and the field
  or block where it was found.
- **Warnings:** a set of named conditions (count mismatch, unexamined residue,
  anomalous empty name, size above 16 MB, noncanonical map extent, ambiguity).
- **Outputs:** volume summary, directory entries as raw fields plus name span,
  fork extents or copied bytes.
- **Preservation:** on any failure, caller outputs and the input image are
  byte-identical to their state before the call.

## 3. Fixtures

All fixtures have logical blocks 0–1 filled with zero bytes and the volume
information at the start of block 2.

### 3.1 Fixture S (small; 64 logical blocks, 32,768 bytes)

| Field | Value | Derived |
| --- | --- | --- |
| drSigWord | $D2D7 | |
| drDirSt, drBlLen | 4, 2 | Directory = blocks 4–5 |
| drAlBlSt | 6 | Allocation block 2 = logical block 6 |
| drAlBlkSiz | 512 | k = 1 logical block per allocation block |
| drNmAlBlks | 58 | Blocks 2–59; map 87 bytes, ending at image byte 1175 |
| drClpSiz | 512 | |
| drNmFls | 3 | |
| drFreeBks | 52 | 58 − 6 used blocks |
| drNxtFNum | 4 | |
| drVN | 7, "Fixture" | |
| drAtrb | 0 | |

Directory block 4 holds three entries, then zero bytes:

| Entry | Offset | Name (length) | Version | File number | Data fork | Resource fork | Extent |
| --- | --- | --- | --- | --- | --- | --- | --- |
| A | 0 | "Alpha" (5) | 0 | 1 | Blocks 2→3; logical 700, physical 1024 | Absent: start 0, 0, 0 | 56 |
| B | 56 | "Beta file" (9) | 0 | 2 | Block 4; logical 0, physical 512 (allocated, empty) | Blocks 7→5→9; logical 1300, physical 1536 | 60 |
| C | 116 | "C" (1) | 0 | 3 | Absent | Absent | 52 |

Directory block 5 is all zeros.

Map entries (index i describes allocation block i + 2) for blocks 2–9:
3, 1, 1, 9, 0, 5, 0, 1. All later entries are 0.

Encoded oracle for those eight entries, per policy:

| Policy | Bytes 0–11 of the map |
| --- | --- |
| P-A | 00 30 01  00 10 09  00 00 05  00 00 01 |
| P-B | 03 10 00  01 90 00  00 50 00  00 10 00 |

The fork data bytes are generator-chosen patterns that encode each byte's
file, fork and position, so that misordered or misplaced blocks are visible.

### 3.2 Fixture L (400K geometry; 800 logical blocks, 409,600 bytes)

- drDirSt 4, drBlLen 12, drAlBlSt 16, drAlBlkSiz 1024 (k = 2).
- drNmAlBlks 392 (blocks 2–393; logical blocks 16–799); map 588 bytes, ending
  at image byte 1676.
- One file "Long" with a data fork over blocks 2–10 and 393 in that order;
  logical 9,000, physical 10,240.

This checks k = 2 addressing and the last allocation block, not a historical
layout. Its directory length follows II-122's 12-block statement.

### 3.3 Fixture D (directory inside the allocation area)

Like Fixture S, but drAlBlSt 4 and drNmAlBlks 60. The directory (blocks 4–5) is
allocation blocks 2–3, whose map entries are $FFF. Files use blocks 4 onward.

### 3.4 Fixture M (maximum map in the master directory)

drNmAlBlks 640, k = 1, a volume of 4 + 2 + 640 = 646 logical blocks with the
directory at blocks 4–5 and drAlBlSt 6. The map is exactly 960 bytes, ending at
image byte 2048.

## 4. Header and region cases (H)

Base: Fixture S. Expected for every refusal: no output written (R1).

| Case | Change | Expected | Basis |
| --- | --- | --- | --- |
| H1 | None | Success; summary matches 3.1 | 2.2 |
| H2 | drSigWord $D2D6 | Refuse, format | II-121; MK-3 |
| H3 | Image of 32,767 bytes | Refuse, argument (not a whole number of blocks) | MK-1 |
| H4 | Image of 3 blocks | Refuse, truncated | MK-1 |
| H5 | drAlBlkSiz 0; 256; 513 | Refuse, out of range | II-79, II-120; MK-3 |
| H6 | drAlBlkSiz 1536 and drNmAlBlks 19 (57 blocks from block 6; block 63 unused) | Success; k = 3 | II-120 |
| H7 | drNmAlBlks 0 | Refuse, out of range | MK-3 |
| H8 | drNmAlBlks 4095 | Refuse, out of range | 2.3 [INF]; MK-3 |
| H9 | drVN length 28 | Refuse, overlap with the map | II-79, III-110; MK-3 |
| H10 | drVN length 0 | Success; anomalous-name warning | MK-3 |
| H11 | drDirSt 3 | Refuse, overlap with the master directory | MK-6 |
| H12 | Directory end beyond the image | Refuse, truncated | MK-6 |
| H13 | drAlBlSt + n·k beyond the image by one block | Refuse, truncated | MK-6 |
| H14 | Directory overlapping the allocation area without $FFF marks | Refuse, overlap | II-123; MK-6 |
| H15 | drAlBlkSiz $FFFFFE00 with n = 2 | Refuse, arithmetic overflow, before any region check reads data | MK-2 |
| H16 | drAtrb bits 7 and 15 set separately | Success; each lock reported separately | II-121; MK-14 |

## 5. Map cases (P)

| Case | Setup | Expected | Basis |
| --- | --- | --- | --- |
| P1 | Fixture M under strict policy | Success; map ends exactly at byte 2048 | MK-4 |
| P2 | Fixture M with n = 641, the directory moved to blocks 5–6 and drAlBlSt 7, so the map's last two bytes fall in otherwise unused block 4 | Strict: refuse, out of range. Relaxed: accepted with a noncanonical-extent warning. | MK-4; MQ-3 |
| P3 | Fixture S, n = 57 (odd entry count; logical block 63 lies outside every region) | Success; the final half-byte is ignored and reported as padding if nonzero | 2.3 [INF] |
| P4 | Raw bytes 12 34 56 as entries 0 and 1 | P-A: $123, $456. P-B: $412, $563. | MK-5 (policy discriminator only) |
| P5 | Fixture S encoded for P-A, read with P-B | Refuse or corrupt chains are expected. The case asserts only that the two policies decode differently and that the active policy is named in the summary. | MK-5 |
| P6 | Fixture D | Success; blocks 2–3 reported as directory-reserved | II-122–123; MK-6 |

## 6. Directory cases (D)

| Case | Change to Fixture S | Expected | Basis |
| --- | --- | --- | --- |
| D1 | None | Entries A, B, C in order, with raw fields; block 5 yields nothing | 2.4; MK-7 |
| D2 | Entry with a 255-character name at offset 0 of block 5 | Success; extent 306 | 2.4 [INF] |
| D3 | Block 5 holds six entries with 25-character names (extent 76 each, offsets 0–455), then one with a 5-character name at offset 456, ending at 512 | Success: all seven returned; exact fit | II-122; MK-7 |
| D4 | As D3, but the six entries have 26-character names (extent 78, ending at 468) and the last entry starts at 468 with a 41-character name (extent 92, ending at 560) | Refuse, entry crosses a block boundary | II-122; MK-7 |
| D5 | Entry B's flFlags bit 7 cleared, its bytes left in place | A returned. Scanning of block 4 stops at offset 56; C is not returned; unexamined-residue warning. | MK-7; MQ-5 |
| D6 | Entry B zeroed entirely | Same as D5 | MK-7; MQ-5 |
| D7 | Block 4 all zeros, entries A–C moved to block 5 | A–C returned from block 5 | MK-7 (lead's R4) |
| D8 | Active entry with name length 0 | Returned with an anomalous-name warning; traversal continues after its 52-byte extent | Filename review; MK-7 |
| D9 | flFlags bits 1–6 set on entry A | Returned raw; no refusal | MQ-10; MK-14 |
| D10 | Two active entries "Alpha", version 0 | Volume audit reports ambiguity for that name and version | Filename review |
| D11 | "Alpha" versions 0 and 1 | Two distinct identities; no ambiguity | II-81; filename review |
| D12 | drNmFls 4 | Success with a count-mismatch warning | II-126; MK-12 |

## 7. Fork and chain cases (C)

Fork reads use Fixture S unless stated.

| Case | Setup | Expected | Basis |
| --- | --- | --- | --- |
| C1 | Read A's data fork | 700 bytes from blocks 2 then 3 | 2.3–2.5 |
| C2 | Read B's resource fork | 1,300 bytes from blocks 7, 5, 9 in that order | 2.3 |
| C3 | Read B's data fork | 0 bytes; the chain (block 4) is still validated | II-81; MK-9 |
| C4 | Read A's resource fork (absent) | 0 bytes, no chain | II-123; MK-9 |
| C5 | Absent fork with physical EOF 512 | Refuse that fork, inconsistency | MK-9; MQ-7 |
| C6 | A's start block 1; then n + 2 | Refuse, out of range | MK-8 |
| C7 | Entry for block 2 changed to 0 | Refuse, corrupt chain | II-122; MK-8 |
| C8 | Entry for block 2 changed to $FFF | Refuse, corrupt chain | MK-8 |
| C9 | Entry for block 3 changed to 2 (cycle 2→3→2) | Refuse, cycle, after at most n steps | MK-8 |
| C10 | Entry for block 2 changed to 2 (self-loop) | Refuse, cycle | MK-8 |
| C11 | A's physical EOF 512 (one block) while the chain has two blocks | Refuse, length mismatch: the two-block counterexample from the lead's R8 | MK-8 |
| C12 | A's physical EOF 1536 while the chain has two blocks | Refuse, length mismatch | MK-8 |
| C13 | A's logical EOF 1025 | Refuse, logical above physical | II-81; MK-8 |
| C14 | A's logical EOF 1024 (exactly full) | Success; no diagnostic | MK-8; MQ-6 |
| C15 | Fixture L, read "Long" | 9,000 bytes from blocks 2–10 then 393, two logical blocks each | 2.3; MK-6 |
| C16 | A's physical EOF 1000 (not a multiple of the block size) | Refuse, length mismatch | 2.5 [INF] |

## 8. Volume audit and failure-contract cases (A, R)

| Case | Setup | Expected | Basis |
| --- | --- | --- | --- |
| A1 | Fixture S | Clean audit | MK-10 |
| A2 | Entry for block 7 set to 3, B's resource physical EOF 1024 and logical 1000, so B's resource chain is 7→3 and shares block 3 with A's data chain | Cross-link reported, naming both forks; blocks 5 and 9 reported as orphans | MK-10 |
| A3 | B's data fork start changed to block 9, which its resource chain also uses | Cross-link within one file; block 4 reported as an orphan | MK-10 |
| A4 | Fixture D with a file chain entering block 2 | Chain into directory-reserved block | MK-6, MK-10 |
| A5 | Block 20's entry set to 1 with no file using it | Orphan allocated block warning, and a free-count mismatch warning | MK-10, MK-12 |
| A6 | drFreeBks 51 | Count-mismatch warning | MK-12 |
| A7 | drNxtFNum 2 while file numbers reach 3 | Warning | MK-12 |
| A8 | Visited bitmap capacity of 7 bytes for n = 58 (needs 8) | Refuse, capacity; nothing written | MK-10, MK-11 |
| R1 | Any header refusal | Outputs and report unchanged except the bounded report | MK-11 |
| R2 | C2 with output capacity 1,299 | Refuse, capacity; output buffer unchanged | MK-11 |
| R3 | C2 with block 9's entry set to 0 | Refuse before writing any byte of blocks 7 or 5 | MK-11 |
| R4 | Extent iteration for C2 | Spans for blocks 7, 5, 9 with the last span cut to 276 bytes; no copy | MK-11 |
| R5 | Fork whose physical EOF exceeds 16,777,216 bytes on a large synthetic volume | Success with the size warning | FL-6; MK-13 |

## 9. Gated observation probes (not authorized)

Each would need the owner's go-ahead and a reference platform cleared under the
existing rules. A result would describe that platform's System and ROM only.

| Probe | Question | Design |
| --- | --- | --- |
| MO-1 | MQ-1 packing order | Owner initializes a blank disk with eligible original software, creates one file of known size, and the raw master directory block is read back. Compare with the P-A and P-B oracles. |
| MO-2 | MQ-5 deleted entries | Create three files, delete the middle one, read the directory block |
| MO-3 | MQ-6 exactly full forks | Write exactly one allocation block of data; read physical EOF |
| MO-4 | MQ-3 map extent | Initialize the largest media the profile supports and read where the map ends |

## 10. Traceability

| Decision | Cases |
| --- | --- |
| MK-1 | H3, H4 |
| MK-2 | H15 |
| MK-3 | H2, H5–H10 |
| MK-4 | P1, P2 |
| MK-5 | P4, P5, every fixture's two encodings |
| MK-6 | H11–H14, P6, A4, C15 |
| MK-7 | D1–D8 |
| MK-8 | C6–C14, C16 |
| MK-9 | C3–C5 |
| MK-10 | A1–A5, A8, D10 |
| MK-11 | R1–R4, A8 |
| MK-12 | D12, A6, A7 |
| MK-13 | R5 |
| MK-14 | H16, D9 |

Not covered: tags and physical sector formats (MK-15), writing, mounting,
duplicate-identity behavior of the historical File Manager, and January 1984
applicability.
