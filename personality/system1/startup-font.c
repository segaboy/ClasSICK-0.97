/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#include "startup-font.h"

static unsigned word_at(const uint8_t *record, uint32_t at)
{
    return (unsigned)record[at] << 8 | record[at + 1u];
}

cs_font_status cs_font_parse(const uint8_t *record, uint32_t length, cs_font_header *header)
{
    if (!record || !header || length < CS_FONT_HEADER_BYTES) return CS_FONT_SHORT;
    const unsigned first = word_at(record, 2), last = word_at(record, 4);
    const int16_t descent_word = (int16_t)word_at(record, 10), height = (int16_t)word_at(record, 14);
    const unsigned owt_words = word_at(record, 16);
    const unsigned row_words = word_at(record, 24);
    if (first > last || last > 255u || height < 0) return CS_FONT_RANGE;
    if (descent_word > 0) return CS_FONT_LARGE;                 /* nDescent is then the high word of owTLoc */
    const uint32_t entries = last - first + 3u;                 /* location table: each glyph, the missing glyph and the end of the image */
    const uint32_t widths = last - first + 2u;                  /* offset/width table: each glyph and the missing glyph (an end marker may follow) */
    uint32_t image = 0;                                         /* rows of rowWords words, summed: the 68000 has no 32-bit multiply */
    for (int16_t row = 0; row < height; ++row) {
        image += 2u * row_words;
        if (image > length) return CS_FONT_SHORT;
    }
    const uint32_t location = CS_FONT_HEADER_BYTES + image, width = 16u + 2u * owt_words;
    if (location + 2u * entries > length || width < CS_FONT_HEADER_BYTES || width + 2u * widths > length)
        return CS_FONT_SHORT;
    header->first = (uint16_t)first;
    header->last = (uint16_t)last;
    header->row_words = (uint16_t)row_words;
    header->max_width = (int16_t)word_at(record, 6);
    header->kern_max = (int16_t)word_at(record, 8);
    header->rect_width = (int16_t)word_at(record, 12);
    header->rect_height = height;
    header->ascent = (int16_t)word_at(record, 18);
    header->descent = (int16_t)word_at(record, 20);
    header->leading = (int16_t)word_at(record, 22);
    header->location_table = location;
    header->width_table = width;
    return CS_FONT_OK;
}

cs_font_status cs_font_glyph_width(const cs_font_header *header, const uint8_t *record, unsigned code, unsigned *width)
{
    if (!header || !record || !width || code > 255u) return CS_FONT_RANGE;
    const unsigned missing = (unsigned)header->last - header->first + 1u;
    unsigned index = code >= header->first && code <= header->last ? code - header->first : missing;
    unsigned entry = word_at(record, header->width_table + 2u * index);
    if (entry == 0xffffu) {
        entry = word_at(record, header->width_table + 2u * missing);
        if (entry == 0xffffu) return CS_FONT_TABLES;
    }
    *width = entry & 0xffu;
    return CS_FONT_OK;
}

uint32_t cs_font_resource_id(unsigned number, unsigned size)
{
    if (!size) size = CS_FONT_SYSTEM_SIZE;
    if (number > 255u || size > 127u) return 0;
    return number * 128u + size;
}
