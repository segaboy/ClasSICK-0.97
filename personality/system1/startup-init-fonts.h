/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#ifndef CLASSICK_SYSTEM1_STARTUP_INIT_FONTS_H
#define CLASSICK_SYSTEM1_STARTUP_INIT_FONTS_H
#include <stdint.h>

/* InitFonts ($A8FE) for the paired startup profile (SPEC-0158). The published
 * interface reads the system font into memory if it is not already there. A
 * 'FONT' resource has the ID (font ID * 128) + font size, and an unmodified
 * Roman system font is family 0 at 12 points. This profile therefore loads
 * 'FONT' 12 from the System file's resource map with the same lookup, memory
 * placement and publication as GetResource, and has no result to deliver.
 * Fonts are data supplied by the mounted medium; this repository carries none. */
#define CS_STARTUP_FONT_TYPE UINT32_C(0x464f4e54)               /* 'FONT' */
#define CS_STARTUP_FONT_RESOURCE_ID(family, size) \
    ((int16_t)(((uint16_t)(family) << 7) | (uint16_t)(size)))
#define CS_STARTUP_SYSTEM_FONT_FAMILY 0u
#define CS_STARTUP_SYSTEM_FONT_SIZE 12u
#define CS_STARTUP_SYSTEM_FONT_ID \
    CS_STARTUP_FONT_RESOURCE_ID(CS_STARTUP_SYSTEM_FONT_FAMILY, CS_STARTUP_SYSTEM_FONT_SIZE)
/* A trap-word call has only the return PC on the stack; InitFonts takes no
 * argument and returns nothing. */
#define CS_STARTUP_INIT_FONTS_FRAME_BYTES 4u
#endif
