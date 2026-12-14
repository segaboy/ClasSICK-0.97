/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#include "../personality/system1/startup-menu.h"
#include <stdio.h>
#include <string.h>

static unsigned checks;
#define CHECK(expr) do { ++checks; if (!(expr)) { fprintf(stderr, "line %d: %s\n", __LINE__, #expr); return 1; } } while (0)

int main(void)
{
    /* Synthetic advances for 'A' and the missing character. */
    uint8_t bitmap[4] = {0, 4, 0, 7};
    cs_font_header font = {.first = 'A', .last = 'A', .ascent = 8, .descent = 3, .leading = 1};
    cs_menu_size size = {90, 91};
    uint8_t menu[64] = {0, 42, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 7, 2, 'Q', 'Z',
                        2, 'A', 'B', 0, 'K', 0, 0, 1, 'A', 1, 0, 0, 0, 0};
    for (unsigned bytes = 0; bytes < 31; ++bytes) {
        CHECK(!cs_menu_measure(menu, bytes, &font, bitmap, &size));
        CHECK(size.width == 90 && size.height == 91);
    }
    CHECK(cs_menu_measure(menu, 31, &font, bitmap, &size));
    CHECK(size.width == 72 && size.height == 50);
    CHECK(cs_menu_measure(menu, 32, &font, bitmap, &size));
    CHECK(!cs_menu_measure(menu, 33, &font, bitmap, &size));
    menu[31] = 1;
    CHECK(!cs_menu_measure(menu, 32, &font, bitmap, &size));
    menu[24] = 0;
    CHECK(cs_menu_measure(menu, 25, &font, bitmap, &size));
    CHECK(size.width == 67 && size.height == 16);
    font.ascent = 16;
    CHECK(cs_menu_measure(menu, 25, &font, bitmap, &size) && size.height == 20);
    font.ascent = INT16_MAX;
    CHECK(!cs_menu_measure(menu, 25, &font, bitmap, &size));
    font.ascent = 8;
    bitmap[2] = bitmap[3] = 0xff;
    CHECK(!cs_menu_measure(menu, 25, &font, bitmap, &size));
    menu[17] = 0;
    CHECK(cs_menu_measure(menu, 18, &font, bitmap, &size) && !size.width && !size.height);
    menu[14] = 255;
    CHECK(!cs_menu_measure(menu, sizeof menu, &font, bitmap, &size));
    menu[14] = 0;
    menu[15] = 0;
    CHECK(cs_menu_measure(menu, 16, &font, bitmap, &size));
    menu[1] = 0;
    CHECK(!cs_menu_measure(menu, 16, &font, bitmap, &size));
    CHECK(!cs_menu_measure(NULL, 16, &font, bitmap, &size));
    printf("%u startup menu checks passed\n", checks);
    return 0;
}
