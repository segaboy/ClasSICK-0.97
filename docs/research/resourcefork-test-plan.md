# Resource fork reader — test plan draft, 2026-10-12

Research draft prepared by Claude for the implementation lead, companion to the
[resource fork reader draft](resourcefork-draft.md). It assigns no stable
identifiers and changes no code. Section and decision references (5.2, L-1 and
so on) point to that draft. Expected results assume its recommended decisions;
rows marked with a decision ID change if the lead decides otherwise.

The expected results in this plan were cross-checked with a throwaway script
written from the draft's rules. The script is not delivered.

## 1. Fixture rules

- **Original bytes only.** Every fixture is produced by a project-owned
  generator from a small declarative description: types, IDs, attributes,
  names, data, then optional field overrides or truncation. No manual sample,
  Apple resource, application, disk image or third-party file is copied,
  converted or used as a model.
- **Invented content.** Fixtures use invented type codes that are not standard
  types listed on I-107–108: `tst1`, `aaaa`, `bbbb`, `abcd`, `ABCD`, `tyA_`,
  `tyB_`, the nonprinting bytes `00 FF 7F 80`, and counters. Data are short
  ASCII strings such as `ClasSICK` and `A0`, or zero-length. A fixture cannot be
  mistaken for an Apple resource.
- **Canonical layout** (the generator's default, matching the documented order
  in draft 2.1 to 2.6):
  - header at 0;
  - 240 zero bytes;
  - data at 256, each resource as a 4-byte length plus its bytes, in
    description order;
  - map immediately after the data: 22 zero bytes, file attributes 0,
    type-list offset 28, then the name-list offset;
  - type list at map offset 28;
  - reference lists contiguous in type order;
  - name list last, names in reference order;
  - most significant byte first in every field (draft section 3, RF-1).
- **Field positions** below are absolute offsets in the fixture, and values are
  hexadecimal.
- **Large fixtures** (VF-12 to VF-14) are generated in memory at test time, not
  stored.

## 2. Base fixtures

### VF-01 — empty fork, 286 bytes

Header: data offset 256, map offset 256, data length 0, map length 30. Map:
type-list offset 28, name-list offset 30, type count `FFFF` (zero types; draft
section 3).

Expected: open `OK`; `find('tst1', 128)` gives `NOT_FOUND`. This depends on the
zero-types inference, not on a stated rule (RF-3).

### VF-02 — one resource, 318 bytes

One type `tst1`, one resource with ID 128, attributes 0, no name, data
`ClasSICK` (8 bytes).

| Offset | Bytes | Field |
| --- | --- | --- |
| 0 | `00 00 01 00` | Data offset 256 |
| 4 | `00 00 01 0C` | Map offset 268 |
| 8 | `00 00 00 0C` | Data length 12 |
| 12 | `00 00 00 32` | Map length 50 |
| 16–255 | zero | Reserved and application areas |
| 256 | `00 00 00 08` | Resource length 8 |
| 260 | `43 6C 61 73 53 49 43 4B` | Data `ClasSICK` |
| 268–289 | zero | Map reserved fields |
| 290 | `00 00` | File attributes |
| 292 | `00 1C` | Type-list offset 28 |
| 294 | `00 32` | Name-list offset 50, which is the map length: no names |
| 296 | `00 00` | Type count − 1 = 0 |
| 298 | `74 73 74 31` | Type `tst1` |
| 302 | `00 00` | Resource count − 1 = 0 |
| 304 | `00 0A` | Reference-list offset 10 |
| 306 | `00 80` | ID 128 |
| 308 | `FF FF` | No name |
| 310 | `00` | Attributes |
| 311 | `00 00 00` | Data offset 0 |
| 314 | `00 00 00 00` | Handle field |

Expected:
- `find('tst1', 128)`: `OK`, attributes `00`, data at 260 with length 8, no
  name.
- `find('tst1', 129)`: `NOT_FOUND`.
- `find('TST1', 128)`: `NOT_FOUND`, because case is distinguished (I-108).

### VF-03 — one named resource, 324 bytes

VF-02 with attributes `30` (`resPurgeable` + `resLocked`) and name `alpha`. The
name offset is 0 and the name list is at map offset 50, absolute 318, so the
length byte `05` is at 318.

Expected: `find('tst1', 128)` gives `OK`, attributes `30`, data at 260 with
length 8, and the name at 319 with length 5.

### VF-04 — three types and seven resources, 444 bytes

| Type | ID | Attributes | Name | Data | Expected data (offset, length) | Expected name (offset, length) |
| --- | --- | --- | --- | --- | --- | --- |
| `aaaa` | −32768 | `00` | — | `A0` | 260, 2 | — |
| `aaaa` | −1 | `00` | `m1` | `A1` | 266, 2 | 435, 2 |
| `aaaa` | 0 | `00` | — | empty | 272, 0 | — |
| `aaaa` | 32767 | `04` | `top` | `A3` | 276, 2 | 438, 3 |
| `bbbb` | 0 | `00` | — | `B0` | 282, 2 | — |
| `bbbb` | 128 | `40` | — | `B1` | 288, 2 | — |
| `00 FF 7F 80` | 5 | `00` | `np` | `NP` | 294, 2 | 442, 2 |

Layout:
- map at 296, with the type list at 324;
- reference-list offsets 26, 74 and 98;
- name list at map offset 138 (absolute 434);
- type entries at 326, 334 and 342; each entry's reference-list offset field is
  at +6 (332, 340, 348);
- the `aaaa` reference list starts at 350;
- the `bbbb` list starts at 398, with its first entry's data-offset field at
  403.

Expected: each row is `OK` with the spans shown. `find('aaaa', 1)` and
`find('AAAA', 0)` give `NOT_FOUND`. ID 0 under both `aaaa` and `bbbb` shows the
same ID in different types (I-108).

### VF-05 — case-distinct types, 338 bytes

Types `abcd` (ID 1, data `lo`) and `ABCD` (ID 1, data `UP`).

Expected: `find('abcd', 1)` gives data at 260 with length 2; `find('ABCD', 1)`
gives data at 266 with length 2; `find('Abcd', 1)` gives `NOT_FOUND`.

### VF-06 — longest name, 566 bytes

One resource, `tst1` ID 1, empty data, a name of 255 `x` characters.

Expected: `OK`, data at 260 with length 0, name at 311 with length 255.

### VF-07 — filled reserved and application areas, 318 bytes

VF-02 with bytes 16–255 set to `A5`. Expected: identical to VF-02; those areas
are not interpreted (draft section 4).

## 3. Valid under the tolerant layout policy (L-1)

Each is expected `OK` from open and lookup, and is flagged by the audit (draft
5.4). Under a strict policy they become layout errors.

| ID | Fixture | Expected lookup `find('tst1', 128)` | Audit flag |
| --- | --- | --- | --- |
| VF-08 | VF-02 rearranged, map before data: map at 256, data at 306; 318 bytes | Data at 310, length 8 | Map before data |
| VF-09 | VF-02 with a 4-byte zero gap before the map; map offset 272; 322 bytes | Data at 260, length 8 | Map not immediately after data |
| VF-10 | VF-02 plus two trailing bytes; 320 bytes | Data at 260, length 8 | Bytes after map |
| VF-11 | VF-02 without the 240-byte area: data offset 16, map offset 28; 78 bytes | Data at 20, length 8 | Data before 256 |

## 4. Large fixtures, generated in memory

| ID | Fixture | Expected |
| --- | --- | --- |
| VF-12 | 24-bit reach. Two `tst1` resources: ID 1 with 16,777,211 pattern bytes, then ID 2 with empty data, whose length field sits at data offset `FFFFFF`. Data length 16,777,219. | `find('tst1', 2)`: `OK`, data at 256 + 16,777,215 + 4, length 0; the odd offset is accepted, since no alignment is documented. The audit flags ID 1 as over the 32K writer limit (L-7). |
| VF-13 | 16-bit offsets of `$8000` and above (L-8). Type `tyA_` with 2,731 empty resources (IDs 0–2730), then type `tyB_` with one (ID 1). `tyB_`'s reference-list offset is 32,790 (`$8016`). Map length 32,830; total 44,014 bytes. | Unsigned reading: `find('tyB_', 1)` gives `OK` with data at 11,184, length 0; `find('tyA_', 2730)` gives `OK` at 11,180. A signed reading would reject the fork. |
| VF-14 | Density and bounded work. 3,275 types (four-byte big-endian counters 0–3274), each with one empty resource. Map length 65,530; one more type would push the name-list offset past 65,535. | Open `OK`; `find(type 3274, 1)` gives `OK` at 13,356. An instrumented build records at most map length ÷ 8 entry reads at open (draft 5.2). |

## 5. Malformed fixtures

Each is a named base fixture with the listed change. "Open" means `open` fails
with the result shown and `find` is not reached.

### Truncation

| ID | Change | Expected |
| --- | --- | --- |
| MF-01 | Buffers of 0, 1 and 15 bytes | Open `TRUNCATED` |
| MF-02 | VF-02, data length at 8 = `00000100` | Open `TRUNCATED` (data end 512 > 318) |
| MF-03 | VF-02, map length at 12 = `00000033` | Open `TRUNCATED` (map end 319) |
| MF-04 | VF-02 cut to 317 bytes | Open `TRUNCATED` |
| MF-05 | Every prefix of VF-04, lengths 0–443 | Open `TRUNCATED` for every one; the full 444 bytes `OK` |

### Arithmetic overflow

| ID | Change | Expected |
| --- | --- | --- |
| MF-06 | VF-02, data offset at 0 = `FFFFFFF0` and data length at 8 = `00000020` | Open `OVERFLOW` |
| MF-07 | VF-02, map offset at 4 = `FFFFFFFF` and map length at 12 = `00000001` | Open `OVERFLOW` |
| MF-08 | VF-02, resource length at 256 = `FFFFFFFF` | Open `OVERFLOW` |

### Overlapping regions

| ID | Change | Expected |
| --- | --- | --- |
| MF-09 | VF-02, data offset at 0 = 8 (data overlaps header) | Open `OVERLAP` |
| MF-10 | VF-02, map offset at 4 = 264 (map overlaps data) | Open `OVERLAP` |
| MF-11 | VF-02, type-list offset at 292 = `0014` (inside map fixed part) | Open `OVERLAP` |
| MF-12 | VF-02, name-list offset at 294 = `001E` (inside type list) | Open `OVERLAP` |
| MF-13 | VF-02, type count at 296 = `0001`; the second entry's list offset reads 0 and points into the type list | Open `OVERLAP` |
| MF-14 | VF-02, reference-list offset at 304 = `0002` | Open `OVERLAP` |
| MF-15 | VF-04, `bbbb` list offset at 340 = `003E` (inside `aaaa`'s list) | Open `OVERLAP` |
| MF-16 | VF-03, resource count at 302 = `0001` (list runs into the name list) | Open `OVERLAP` |

### Out of range and malformed references

| ID | Change | Expected |
| --- | --- | --- |
| MF-17 | VF-02, map length at 12 = 29 and buffer cut to 297 | Open `OUT_OF_RANGE` (map shorter than 30) |
| MF-18 | VF-02, type-list offset at 292 = `0031` | Open `OUT_OF_RANGE` |
| MF-19 | VF-02, type count at 296 = `0005` | Open `OUT_OF_RANGE` |
| MF-20 | VF-03, name offset at 308 = `0006` (at map end) | Open `NAME` |
| MF-21 | VF-03, name length at 318 = `06` (past map end) | Open `NAME` |
| MF-22 | VF-03, name offset at 308 = `FFFE` | Open `NAME` under either signedness (L-8) |
| MF-23 | VF-02, data offset at 311 = `000009` | Open `OUT_OF_RANGE` |
| MF-24 | VF-02, resource length at 256 = `00000009` (runs into the map, still inside the buffer) | Open `OUT_OF_RANGE` |

### Duplicates

| ID | Change | Expected |
| --- | --- | --- |
| MF-25 | VF-04, type at 334 = `aaaa` (two `aaaa` entries) | Open `OK`; `find('aaaa', 0)` gives `DUPLICATE_TYPE`; `find(00 FF 7F 80, 5)` gives `OK` at 294 with length 2 (L-3) |
| MF-26 | VF-04, second `aaaa` ID at 362 = `0000` | `find('aaaa', 0)` gives `DUPLICATE_ID`; `find('aaaa', 32767)` gives `OK` at 276 (L-3) |
| MF-27 | VF-04, `bbbb` ID 0's data offset at 403 = `000000` (shares `aaaa` −32768's data) | `find('bbbb', 0)` gives `OK` at 260 with length 2; the audit flags the shared span (L-6) |
| MF-28 | VF-04, `aaaa` 32767's name offset at 388 = `0000` (shares `m1`) | `OK`, name at 435 with length 2; the audit flags the shared name (L-6) |

### System reference (L-4)

MF-29 is a 306-byte fork. Header: data offset 256, map offset 256, data
length 0, map length 50. Type list at 284. One entry for `tst1` at 294:
`00 07 FF FF 80 00 00 00 00 80 FF FF`. That is ID 7; no name; attribute bit 7
set; data offset 0; and a 4-byte field holding ID 128 and no name.

- Recommended reading: open `OK`; `find('tst1', 7)` gives `SYSTEM_REFERENCE`
  with raw field `00 80 FF FF` and no data.
- 1985 reading (bit 7 reserved, data validated): open `OUT_OF_RANGE`, because
  data offset 0 + 4 exceeds the empty data area.

### Documented-zero fields, flags and counts

| ID | Change | Expected reader result | Audit |
| --- | --- | --- | --- |
| MF-30 | VF-02, attributes at 310 = `02` (`resChanged`) | `OK`, attributes `02` (L-5) | `resChanged` in file (I-112; RM-14) |
| MF-31 | VF-02, byte 268 = `01` | `OK` (L-5) | Map reserved field nonzero (I-129; RM-35) |
| MF-32 | VF-02, handle field at 314 = `12345678` | `OK` (L-5) | Handle field nonzero (I-130; RM-36) |
| MF-33 | VF-02, attributes at 310 = `01` | `OK`, attributes `01` | Bit 0 set (I-111–112) |
| MF-34 | VF-02, resource count at 302 = `FFFF` | `find('tst1', 128)` gives `NOT_FOUND` (L-2) | `$FFFF` count; unused bytes before the name list |

### Arguments and precedence

| ID | Change | Expected |
| --- | --- | --- |
| MF-35 | Null buffer with nonzero length; null view; null report; null type pointer to `find` | `ARGUMENT`; nothing written |
| MF-36 | VF-02 with data length at 8 = `00000100` and type-list offset at 292 = `0014` | Open `TRUNCATED`: the first failing check in 5.2 wins (L-10) |
| MF-37 | Any failing open | The caller's view and output are unchanged; the report gives result, field and offset |

## 6. Exhaustive and property checks

- **Single-byte sweep.** For each of VF-04's 444 bytes and each of 256 values,
  run open and then `find('aaaa', 32767)`. That is 113,664 deterministic cases.
  Checks:
  - no read outside the buffer (sanitizers);
  - the result is in the defined set;
  - two runs give identical results;
  - every returned span lies inside the buffer and its region;
  - work stays within the 5.2 bound.

  An independent model written from the draft, not from the C code, can predict
  each case's result for differential testing.
- **Prefix sweep.** MF-05 for every base fixture.
- **No mutation.** The input buffer is byte-identical after every call, so it
  can be passed read-only.
- **Statelessness.** Interleaved lookups on two different views give the same
  results as separate runs.

## 7. Builds and audits

- Hosted x64 and x86 with Clang and GCC, at the project's usual optimization
  levels, with address and undefined-behavior sanitizers where available.
- Compile the reader for the 68000 under the existing object audit. Confirm no
  unapproved runtime helper is pulled in (draft 5.5) and record its code size
  for the 128K budget.
- The same expected results on every build.

## 8. Not covered here

Resource Manager behavior: the search chain, handles, preload, purge,
`ResError` codes. Name lookup. Writing. MFS fork extraction. Owner
observations for RF-1 to RF-9 need a separate, approved protocol and his
go-ahead.

Claude (Anthropic; session configured as `claude-opus-5-5`) prepared this draft;
human provenance review pending.
