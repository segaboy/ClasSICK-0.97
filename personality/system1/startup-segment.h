/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#ifndef CLASSICK_SYSTEM1_STARTUP_SEGMENT_H
#define CLASSICK_SYSTEM1_STARTUP_SEGMENT_H
#include <stdint.h>

/* Segment Loader layout rules (SPEC-0168): pure functions over bytes, no guest memory, no target code. They encode
 * the published structure of segment 0 (the 'CODE' resource with ID 0), the segment header and the eight-byte jump
 * table entry in its unloaded and loaded states. Where the published text gives no byte width or instruction word,
 * the choice is an owner decision recorded in the specification (L1 to L4). */

#define CS_SEG0_HEADER_BYTES 16u   /* four big-endian long words (L1) */
#define CS_SEG_HEADER_BYTES 4u     /* first entry offset, entry count: two words each */
#define CS_JUMP_ENTRY_BYTES 8u
#define CS_APP_PARAM_BYTES 32u     /* application parameters above A5; also the jump table offset from A5 */
#define CS_SEG_MOVE_WORD 0x3f3cu   /* MOVE.W #n,-(A7): the second and third words of an unloaded entry */
#define CS_SEG_LOAD_SEG_WORD 0xa9f0u
#define CS_SEG_JMP_WORD 0x4ef9u    /* JMP absolute long: the second word of a loaded entry (L2) */

typedef enum {
    CS_SEG_OK = 0,
    CS_SEG_SHORT = 1,   /* fewer bytes than the structure needs */
    CS_SEG_FORMAT = 2,  /* a field the published rules forbid */
    CS_SEG_RANGE = 3    /* the structure does not fit the space offered */
} cs_seg_status;

typedef struct {
    uint32_t above;        /* bytes from A5 up to the end of the application space */
    uint32_t below;        /* application globals plus QuickDraw globals */
    uint32_t jump_bytes;   /* length of the jump table */
    uint32_t jump_offset;  /* offset of the jump table from A5 */
} cs_seg0;

typedef struct {
    uint16_t first;        /* offset of the segment's first entry from the start of the jump table */
    uint16_t count;        /* number of entries for the segment */
} cs_seg_header;

/* Parse segment 0: the four fields in order, then the jump table. Refuses a jump table that is not a whole number
 * of entries, an offset other than 32, an above-A5 size other than 32 plus the table length, and a resource too
 * short to hold the table (extra bytes are ignored). On refusal *out is not written. */
cs_seg_status cs_seg0_parse(const uint8_t *bytes, uint32_t length, cs_seg0 *out);

/* Place the A5 world at the top of the space [floor, top): A5 = top - above, the globals begin at A5 - below.
 * Refuses an odd A5 and a world that does not fit above `floor`. On refusal the outputs are not written. */
cs_seg_status cs_seg0_world(const cs_seg0 *layout, uint32_t top, uint32_t floor, uint32_t *a5, uint32_t *base);

/* Parse a code segment's four-byte header and check that its entries lie inside a jump table of `jump_bytes`
 * bytes (the first entry offset is a whole number of entries). */
cs_seg_status cs_seg_header_parse(const uint8_t *bytes, uint32_t length, uint32_t jump_bytes, cs_seg_header *out);

/* Convert one jump table entry of segment `number` between its states. A segment of `length` bytes (its 4-byte header
 * included) sits at `base`; an entry's routine offset counts from the first byte after that header (SPEC-0169 L9) and
 * must be even and leave room for one instruction word inside the segment. unloaded -> loaded:
 * [offset][3F3C number][A9F0] becomes [number][4EF9 base + 4 + offset]; loaded -> unloaded is the inverse. A source
 * entry that is not in the expected state for this segment number is refused. On refusal `out` is not written. */
cs_seg_status cs_seg_entry_load(const uint8_t unloaded[8], uint16_t number, uint32_t base, uint32_t length, uint8_t out[8]);
cs_seg_status cs_seg_entry_unload(const uint8_t loaded[8], uint16_t number, uint32_t base, uint32_t length, uint8_t out[8]);
#endif
