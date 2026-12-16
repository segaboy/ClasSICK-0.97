# Gemini later-documents cross-check — audit draft, 2026-10-14

Research audit prepared by Claude at the owner's request, for lead intake. It
is not a specification and assigns no stable identifiers. It changes no other
file. The audited report stays the owner's input; nothing in it is adopted
here.

## Input

| Item | Value |
| --- | --- |
| File supplied by the owner | `classick_later_docs_crosscheck.md` (Gemini; upload name `gemini-code-1791980915008.md`) |
| Size | 43,863 bytes |
| SHA-256 | `4103538d197b4d914895760f0ad8898b5ed9cdd0b9444139cb8f2f451648f91b` |
| Content | Source register S-1 to S-13; answers A1–A9, B1–B7, C1–C5, D1–D7; conflicts; not-found log; leads; attestation |

Gemini's A–D labels are its own. This audit does not map them onto the
repository's RA, ES or PG labels; the topics overlap the open questions recorded
in the [re-entry, event and package review](reentry-event-package-lead-review.md).

## Method and limits

- No web page Gemini cites was reopened in this session. A request to fetch the
  first one waited for approval and was withdrawn. Every quotation from a later
  document therefore remains **attributed to Gemini, not verified**.
- Claims that overlap the eligible manuals were checked against SRC-0071 (1985
  *Inside Macintosh* I–III, the copy recorded in the repository) using the
  extracted text. Page numbers follow the established mapping (I = PDF − 10,
  II = PDF − 568, III = PDF − 1003).
- Every source Gemini used postdates January 1984. Under the runtime plan,
  later-era sources need review and registration before any specification relies
  on them, and none of them shows January 1984 behavior.

## Overall verdict

The report is useful as a **lead list**, not as evidence. Gemini opened few
complete pages: 17 of its 28 answer rows are NOT FOUND, and most of the 11
PARTIAL rows quote general statements rather than the routine pages that would
settle the question. Its section 5 leads are the valuable part.
The owner has already been given a follow-up prompt that asks Gemini to fetch
those documents and corrects the problems below.

The attestation is in the right form: it lists excluded results it skipped,
including an emulator-related code page and pre-release MDS documentation, and
no prohibited input appears in the text. As with earlier Gemini reports, that is
the author's statement, not an independently established exposure history.

## Errors and unsupported statements

| Row | Problem | Correction |
| --- | --- | --- |
| A8 | Says the assembly equates are "offset by one bit" from the modifier masks. The 1985 values are bit numbers 0, 2, 3, 4, 5, 6 (I-265) against word masks at bits 0, 7, 8, 9, 10, 11 (I-252–253). No single offset maps one set onto the other, and no source is cited for the explanation. | Withdraw the explanation. Report only what each manual prints. The interpretation stays open. |
| B2 | Attributes List Manager documentation for _Pack0 to S-1, which is Technical Note #85 about GetNextEvent and the Apple-menu alarm blink. | Needs the actual *Inside Macintosh* IV page. Until then, the only eligible statement is that Pack0 and Pack1 are reserved in the 1985 trap lists (III-218, III-226, already checked by the lead). |
| B5 | Marked NOT FOUND for the missing-'PACK' system error. | Already documented in an eligible source: II-364 lists IDs 17–24, "Can't load package: A GetResource call to read a package into memory failed". Only the package-handle storage question is open, and the 1985 Appendix D has no AppPacks entry. |
| C3 | Gives MemErr's address as `$0220` while also saying neither cited source prints an address. The value has no source in the report. | Drop the address unless a printed locator is supplied. The global's name and word size are attributed to *Inside Macintosh: Memory* (1992) only. The 1985 Appendix D has no MemErr entry, and the lead's PG-O7 decision (no invented MemError global) is unaffected. |
| D7 | Answers resource override order mainly through the later ROMMapInsert mechanism. | The 1985 book already answers the basic question: the Resource Manager searches the application's resource file before the system file (I-103) and open files in reverse opening order, system file last (I-113, I-119). ROMMapInsert is a later-ROM addition and doesn't apply to a 64K-ROM profile. |
| A1 | Presents I-258 as a list of four steps with no stated order. | I-258 does give one ordering fact: "GetNextEvent first calls the Desk Manager function SystemEvent". Alarm and Command-Shift processing are listed only as happening "also", without order. The full internal order remains open, as the lead recorded. |
| A5 | NOT FOUND, pending Technical Note #3. | Two 1985 facts narrow it: Command-Shift-1 and -2 "can't be changed" (I-258), and Command-Shift-number combinations "are never returned to your program" (I-343). Missing-FKEY behavior is still unknown. |
| S-2, S-3 | Marked "read" although only a header or index snippet was available. | Treat as unopened leads. |

## Rows with usable leads (attributed, unverified here)

| Row | Lead | Use |
| --- | --- | --- |
| A1 | TN #85 (TB 11), revised 1988: the GetNextEvent filter runs "after all other GNE processing is complete". | Later-system orientation for the event-order question, not 64K-ROM evidence. |
| A2, A3 | *Toolbox Essentials* (1992) p. 2-21: EventAvail lets an application "look at an event ... without actually processing" it. | Conflicts in spirit with the literal I-259 "behaves like GetNextEvent" wording. That disagreement is already recorded as open. |
| B4 | TE 06: from System 4.1 the localization routine moved from INTL 1's localRtn to 'itl2'. | Confirms the localRtn field is a System-specific design, not a stable interface. Doesn't change PG-O3. |
| C3 | *Inside Macintosh: Memory* lists a MemErr word global. | Later-manual fact only. |
| D2 | *Toolbox Essentials*: CloseWindow and DisposeWindow dispose of a windowPic picture. | Agrees with 1985: CloseWindow "calls the QuickDraw procedure KillPicture to delete it" (I-284). Whether CloseWindow clears thePort or the pending activate globals is still unanswered. |

## Leads to fetch

These are already in the owner's follow-up prompt:

- Technical Notes #3 (Command-Shift-Number Keys), #256 (stand-alone code), #129 (ROM version words), TE 06 and PS 510;
- *Inside Macintosh* IV and V: Package Manager, global-variable appendix, Resource Manager;
- *Apple Numerics Manual*, 68000 part (_FP68K and _Elems68K opwords);
- *Inside Macintosh: Memory* (PtrToXHand, HandAndHand and PtrAndHand exit registers) and *Inside Macintosh: Text* (StringToNum spaces).

## Recommended handling

- Preserve the report unchanged as research input. Register it only if the lead
  decides to rely on any later-era statement.
- Adopt no answer from it. The repository's open historical questions stay open.
  Nothing in the report changes the lead's RA-E, ES-O or PG-O dispositions.
- Prefer the follow-up report for any decision. Check its quotes on the opened
  pages before use.
