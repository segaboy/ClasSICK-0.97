/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. Original synthetic fixtures. */
#include "../personality/system1/startup-font.h"
#include <stdio.h>
#include <string.h>

/* SPEC-0193: the bitmapped font record, on authored records built from the published layout (a 26-byte header of thirteen
 * words, the bit image, the location table, the offset/width table). No font data of any real font appears here. */
static unsigned checks;
#define CHECK(expr) do { ++checks; if (!(expr)) { fprintf(stderr, "line %d: %s\n", __LINE__, #expr); return 1; } } while (0)

static void put(uint8_t *record, unsigned at, unsigned value)
{
    record[at] = (uint8_t)(value >> 8);
    record[at + 1u] = (uint8_t)value;
}

/* Characters 0x20 to 0x24 (five), two rows of one word, so the image is four bytes: widths 4, 6, 5, missing, 3; the
 * missing glyph is eight wide. `end_marker` adds the final -1 word of the offset/width table. */
static unsigned build(uint8_t *record, unsigned end_marker)
{
    memset(record, 0, 128);
    put(record, 0, 0x9000);          /* fontType: proportional */
    put(record, 2, 0x20);            /* firstChar */
    put(record, 4, 0x24);            /* lastChar */
    put(record, 6, 8);               /* widMax */
    put(record, 8, 0);               /* kernMax */
    put(record, 10, 0xfffe);         /* nDescent: minus the descent */
    put(record, 12, 8);              /* fRectWidth */
    put(record, 14, 2);              /* fRectHeight */
    const unsigned location = 26u + 4u, entries = 4u + 3u, width = location + 2u * entries;
    put(record, 16, (width - 16u) / 2u);   /* owTLoc */
    put(record, 18, 1);              /* ascent */
    put(record, 20, 1);              /* descent */
    put(record, 22, 0);              /* leading */
    put(record, 24, 1);              /* rowWords */
    record[26] = 0x11; record[27] = 0x22; record[28] = 0x33; record[29] = 0x44;      /* the image: authored bytes, not glyphs */
    for (unsigned i = 0; i < entries; ++i) put(record, location + 2u * i, i * 2u);
    const unsigned widths[] = {0x0004, 0x0106, 0x0005, 0xffff, 0x0003, 0x0008};
    for (unsigned i = 0; i < 6u; ++i) put(record, width + 2u * i, widths[i]);
    unsigned length = width + 12u;
    if (end_marker) { put(record, length, 0xffff); length += 2u; }
    return length;
}

int main(void)
{
    uint8_t record[128];
    cs_font_header header;
    unsigned width;

    /* The record without the end marker (the published description has one; the module does not need it) and with it. */
    for (unsigned marker = 0; marker < 2u; ++marker) {
        const unsigned length = build(record, marker);
        CHECK(cs_font_parse(record, length, &header) == CS_FONT_OK);
        CHECK(header.first == 0x20 && header.last == 0x24 && header.row_words == 1 && header.max_width == 8);
        CHECK(header.rect_width == 8 && header.rect_height == 2 && header.ascent == 1 && header.descent == 1 && header.leading == 0);
        CHECK(header.location_table == 30u && header.width_table == 30u + 14u);
        /* The width is the low byte of the word; the offset (the high byte) is ignored. */
        CHECK(cs_font_glyph_width(&header, record, 0x20, &width) == CS_FONT_OK && width == 4u);
        CHECK(cs_font_glyph_width(&header, record, 0x21, &width) == CS_FONT_OK && width == 6u);
        CHECK(cs_font_glyph_width(&header, record, 0x22, &width) == CS_FONT_OK && width == 5u);
        CHECK(cs_font_glyph_width(&header, record, 0x24, &width) == CS_FONT_OK && width == 3u);
        /* A character the font marks missing, one below the range and one above it draw the missing glyph. */
        CHECK(cs_font_glyph_width(&header, record, 0x23, &width) == CS_FONT_OK && width == 8u);
        CHECK(cs_font_glyph_width(&header, record, 0x1f, &width) == CS_FONT_OK && width == 8u);
        CHECK(cs_font_glyph_width(&header, record, 0x41, &width) == CS_FONT_OK && width == 8u);
        CHECK(cs_font_glyph_width(&header, record, 0xff, &width) == CS_FONT_OK && width == 8u);
        CHECK(cs_font_glyph_width(&header, record, 0x100, &width) == CS_FONT_RANGE);
    }

    /* Refusals. A record whose missing glyph is itself missing has no width to give. */
    unsigned length = build(record, 0);
    put(record, header.width_table + 10u, 0xffff);
    CHECK(cs_font_parse(record, length, &header) == CS_FONT_OK);
    CHECK(cs_font_glyph_width(&header, record, 0x23, &width) == CS_FONT_TABLES);
    CHECK(cs_font_glyph_width(&header, record, 0x41, &width) == CS_FONT_TABLES);
    CHECK(cs_font_glyph_width(&header, record, 0x20, &width) == CS_FONT_OK && width == 4u);

    length = build(record, 0);
    CHECK(cs_font_parse(record, length - 2u, &header) == CS_FONT_SHORT);       /* the missing glyph's word is gone */
    CHECK(cs_font_parse(record, 25, &header) == CS_FONT_SHORT);
    CHECK(cs_font_parse(NULL, length, &header) == CS_FONT_SHORT);
    CHECK(cs_font_parse(record, length, NULL) == CS_FONT_SHORT);
    build(record, 0); put(record, 2, 0x25);                                      /* firstChar above lastChar */
    CHECK(cs_font_parse(record, length, &header) == CS_FONT_RANGE);
    build(record, 0); put(record, 4, 0x100);                                     /* lastChar above 255 */
    CHECK(cs_font_parse(record, length, &header) == CS_FONT_RANGE);
    build(record, 0); put(record, 14, 0x8000);                                   /* a negative height */
    CHECK(cs_font_parse(record, length, &header) == CS_FONT_RANGE);
    build(record, 0); put(record, 10, 5);                                        /* positive nDescent: very large tables */
    CHECK(cs_font_parse(record, length, &header) == CS_FONT_LARGE);
    build(record, 0); put(record, 16, 0x7fff);                                   /* owTLoc far past the record */
    CHECK(cs_font_parse(record, length, &header) == CS_FONT_SHORT);
    build(record, 0); put(record, 16, 3);                                        /* owTLoc inside the header */
    CHECK(cs_font_parse(record, length, &header) == CS_FONT_SHORT);
    build(record, 0); put(record, 24, 0x7fff); put(record, 14, 0x7fff);          /* an image larger than any record */
    CHECK(cs_font_parse(record, length, &header) == CS_FONT_SHORT);

    /* A fixed-width record with no glyphs but the missing one (firstChar = lastChar) still parses. */
    memset(record, 0, 128);
    put(record, 2, 0x41); put(record, 4, 0x41); put(record, 14, 1); put(record, 24, 1);
    put(record, 16, (26u + 2u + 6u - 16u) / 2u);
    put(record, 26u + 2u + 6u, 0x0007); put(record, 26u + 2u + 6u + 2u, 0x0009); put(record, 26u + 2u + 6u + 4u, 0xffff);
    CHECK(cs_font_parse(record, 26u + 2u + 6u + 6u, &header) == CS_FONT_OK);
    CHECK(cs_font_glyph_width(&header, record, 0x41, &width) == CS_FONT_OK && width == 7u);
    CHECK(cs_font_glyph_width(&header, record, 0x42, &width) == CS_FONT_OK && width == 9u);

    /* Resource IDs: 128 times the font number plus the size; size 0 is the system font's size. */
    CHECK(cs_font_resource_id(3, 12) == 396u);
    CHECK(cs_font_resource_id(3, 9) == 393u);
    CHECK(cs_font_resource_id(0, 12) == 12u);
    CHECK(cs_font_resource_id(3, 0) == 396u);
    CHECK(cs_font_resource_id(255, 127) == 32767u);
    CHECK(cs_font_resource_id(256, 12) == 0u);
    CHECK(cs_font_resource_id(3, 128) == 0u);

    printf("%u startup font checks passed\n", checks);
    return 0;
}
