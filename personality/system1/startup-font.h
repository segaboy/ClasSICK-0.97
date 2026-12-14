/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#ifndef CLASSICK_SYSTEM1_STARTUP_FONT_H
#define CLASSICK_SYSTEM1_STARTUP_FONT_H
#include <stdint.h>

/* The bitmapped font record of a 'FONT' resource (SPEC-0193), written from the published Inside Macintosh description
 * of the Font Manager (the Fonts chapter's font record, and Inside Macintosh: Text, chapter 4). The record is a header of
 * thirteen big-endian words, then the bit image (rowWords words for each of fRectHeight rows), the bitmap location table
 * (one word per character from firstChar to lastChar, one for the missing glyph and a last one that closes the image), and
 * the offset/width table (one word per character and one for the missing glyph; the published description adds an end marker,
 * which the module does not need and does not require). The high byte of an offset/width word is the glyph's offset and the low byte is its width in
 * pixels; a word of $FFFF marks a character the font lacks, which the missing glyph stands for. owTLoc counts the words from
 * its own place in the header (byte 16) to the offset/width table.
 *
 * The module reads bytes it is given and holds no font data. The record is the owner's font resource, loaded at run time by
 * the Resource Manager from the disk the owner selected. */
#define CS_FONT_HEADER_BYTES 26u

typedef enum {
    CS_FONT_OK = 0,
    CS_FONT_SHORT,      /* fewer bytes than the header, or a table or the image runs past the record */
    CS_FONT_RANGE,      /* the character range or a height is not one the format allows */
    CS_FONT_LARGE,      /* a font with very large tables (positive nDescent): not served */
    CS_FONT_TABLES      /* a lookup found no glyph, not even the missing glyph */
} cs_font_status;

typedef struct {
    uint16_t first, last;           /* firstChar, lastChar */
    uint16_t row_words;
    int16_t max_width, kern_max, rect_width, rect_height, ascent, descent, leading;
    uint32_t location_table;        /* byte offset of the bitmap location table */
    uint32_t width_table;           /* byte offset of the offset/width table */
} cs_font_header;

/* Checks the header and that the image and both tables lie inside `length` bytes. */
cs_font_status cs_font_parse(const uint8_t *record, uint32_t length, cs_font_header *header);

/* The width in pixels of the glyph that draws `code` (a missing character draws the missing glyph). `record` is the same
 * record `header` was parsed from. */
cs_font_status cs_font_glyph_width(const cs_font_header *header, const uint8_t *record, unsigned code, unsigned *width);

/* The resource ID of a font: 128 times the font number plus the size (the Font Manager's scheme), where size 0 means the
 * system font's size (12 points). Returns 0 when the number or size has no ID (a number above 255 or a size above 127). */
#define CS_FONT_SYSTEM_SIZE 12u
uint32_t cs_font_resource_id(unsigned number, unsigned size);

#endif
