/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#include "startup-menu.h"

int cs_menu_measure(const uint8_t *menu, uint32_t bytes, const cs_font_header *font,
                    const uint8_t *bitmap, cs_menu_size *out)
{
    if (!menu || !font || !bitmap || !out || bytes < 16u || !(menu[0] | menu[1])) return 0;
    const int32_t line = (int32_t)font->ascent + font->descent + font->leading;
    if (line <= 0 || line > INT16_MAX) return 0;
    uint32_t at = 15u + menu[14], width = 0, height = 0;
    while (at < bytes) {
        unsigned count = menu[at++];
        if (!count) {
            if (bytes != at && (bytes - at != 1u || menu[at])) return 0;
            out->width = (uint16_t)width;
            out->height = (uint16_t)height;
            return 1;
        }
        if (bytes - at < count + 4u) return 0;
        uint32_t advance = 32u;
        for (unsigned i = 0; i < count; ++i) {
            unsigned step;
            if (cs_font_glyph_width(font, bitmap, menu[at++], &step) != CS_FONT_OK) return 0;
            advance += step;
        }
        uint32_t row = line < 16 ? 16u : (uint32_t)line;
        if (menu[at]) {
            advance += 36u;
            if (row < 34u) row = 34u;
        }
        if (menu[at + 1u]) advance += 24u;
        at += 4u;
        if (advance > INT16_MAX || height + row > INT16_MAX) return 0;
        if (width < advance) width = advance;
        height += row;
    }
    return 0;
}
