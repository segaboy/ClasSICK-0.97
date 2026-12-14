/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#ifndef CLASSICK_SYSTEM1_STARTUP_MENU_H
#define CLASSICK_SYSTEM1_STARTUP_MENU_H
#include "startup-font.h"

typedef struct {
    uint16_t width, height;
} cs_menu_size;

/* SPEC-0196. Validate the variable part of a standard MENU or its live
 * record. The bridge validates the different procedure fields first. */
int cs_menu_measure(const uint8_t *menu, uint32_t bytes, const cs_font_header *font,
                    const uint8_t *bitmap, cs_menu_size *out);
#endif
