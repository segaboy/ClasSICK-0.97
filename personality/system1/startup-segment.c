/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#include "startup-segment.h"

static uint32_t get_long(const uint8_t *at)
{
    return (uint32_t)at[0] << 24 | (uint32_t)at[1] << 16 | (uint32_t)at[2] << 8 | at[3];
}

static uint16_t get_word(const uint8_t *at)
{
    return (uint16_t)((unsigned)at[0] << 8 | at[1]);
}

static void put_word(uint8_t *at, unsigned value)
{
    at[0] = (uint8_t)(value >> 8); at[1] = (uint8_t)value;
}

static void put_long(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t)(value >> 24); at[1] = (uint8_t)(value >> 16);
    at[2] = (uint8_t)(value >> 8); at[3] = (uint8_t)value;
}

cs_seg_status cs_seg0_parse(const uint8_t *bytes, uint32_t length, cs_seg0 *out)
{
    if (!bytes || !out || length < CS_SEG0_HEADER_BYTES) return CS_SEG_SHORT;
    cs_seg0 layout;
    layout.above = get_long(bytes);
    layout.below = get_long(bytes + 4);
    layout.jump_bytes = get_long(bytes + 8);
    layout.jump_offset = get_long(bytes + 12);
    if (layout.jump_offset != CS_APP_PARAM_BYTES || layout.jump_bytes % CS_JUMP_ENTRY_BYTES ||
        layout.jump_bytes > UINT32_MAX - CS_APP_PARAM_BYTES || layout.above != CS_APP_PARAM_BYTES + layout.jump_bytes)
        return CS_SEG_FORMAT;
    if (layout.jump_bytes > length - CS_SEG0_HEADER_BYTES) return CS_SEG_SHORT;
    *out = layout;
    return CS_SEG_OK;
}

cs_seg_status cs_seg0_world(const cs_seg0 *layout, uint32_t top, uint32_t floor, uint32_t *a5, uint32_t *base)
{
    if (!layout || !a5 || !base) return CS_SEG_RANGE;
    if (top < layout->above || top - layout->above < layout->below) return CS_SEG_RANGE;
    uint32_t centre = top - layout->above;
    if ((centre & 1u) || centre - layout->below < floor) return CS_SEG_RANGE;
    *a5 = centre;
    *base = centre - layout->below;
    return CS_SEG_OK;
}

cs_seg_status cs_seg_header_parse(const uint8_t *bytes, uint32_t length, uint32_t jump_bytes, cs_seg_header *out)
{
    if (!bytes || !out || length < CS_SEG_HEADER_BYTES) return CS_SEG_SHORT;
    cs_seg_header header;
    header.first = get_word(bytes);
    header.count = get_word(bytes + 2);
    if (header.first % CS_JUMP_ENTRY_BYTES) return CS_SEG_FORMAT;
    if ((uint32_t)header.first + (uint32_t)header.count * CS_JUMP_ENTRY_BYTES > jump_bytes) return CS_SEG_RANGE;
    *out = header;
    return CS_SEG_OK;
}

/* A routine offset counts from the first byte after the 4-byte segment header (SPEC-0169 decision L9, observed under
 * BootHush on the selected disk; SPEC-0032 LK-3 counted the header and is superseded for the Mac and 286 loaders).
 * It must be even and leave room for one instruction word inside the segment: offset + 2 <= length - 4. */
static cs_seg_status routine_ok(uint32_t offset, uint32_t length)
{
    return length >= CS_SEG_HEADER_BYTES + 2u && !(offset & 1u) && offset <= length - CS_SEG_HEADER_BYTES - 2u
        ? CS_SEG_OK : CS_SEG_RANGE;
}

cs_seg_status cs_seg_entry_load(const uint8_t unloaded[8], uint16_t number, uint32_t base, uint32_t length, uint8_t out[8])
{
    if (!unloaded || !out || number == 0) return CS_SEG_FORMAT;
    if (get_word(unloaded + 2) != CS_SEG_MOVE_WORD || get_word(unloaded + 4) != number ||
        get_word(unloaded + 6) != CS_SEG_LOAD_SEG_WORD)
        return CS_SEG_FORMAT;
    uint32_t offset = get_word(unloaded);
    if (routine_ok(offset, length) != CS_SEG_OK || base > UINT32_MAX - CS_SEG_HEADER_BYTES - offset) return CS_SEG_RANGE;
    put_word(out, number);
    put_word(out + 2, CS_SEG_JMP_WORD);
    put_long(out + 4, base + CS_SEG_HEADER_BYTES + offset);
    return CS_SEG_OK;
}

cs_seg_status cs_seg_entry_unload(const uint8_t loaded[8], uint16_t number, uint32_t base, uint32_t length, uint8_t out[8])
{
    if (!loaded || !out || number == 0) return CS_SEG_FORMAT;
    if (get_word(loaded) != number || get_word(loaded + 2) != CS_SEG_JMP_WORD) return CS_SEG_FORMAT;
    uint32_t target = get_long(loaded + 4);
    if (base > UINT32_MAX - CS_SEG_HEADER_BYTES || target < base + CS_SEG_HEADER_BYTES) return CS_SEG_RANGE;
    const uint32_t offset = target - base - CS_SEG_HEADER_BYTES;
    if (routine_ok(offset, length) != CS_SEG_OK || offset > 0xffffu) return CS_SEG_RANGE;
    put_word(out, offset);
    put_word(out + 2, CS_SEG_MOVE_WORD);
    put_word(out + 4, number);
    put_word(out + 6, CS_SEG_LOAD_SEG_WORD);
    return CS_SEG_OK;
}
