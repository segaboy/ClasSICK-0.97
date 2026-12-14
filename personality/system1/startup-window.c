/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#include "startup-window.h"

#define SCREEN_BYTES 21888u              /* 342 rows of 64 bytes */
#define ROW_SHIFT 6u                     /* 64 bytes a row */

/* The desktop pattern: the placeholder 50 percent gray of the QuickDraw globals (SPEC-0172 Q1). Each byte is one row
 * of the 8 x 8 pattern, repeated every eight rows. */
static const uint32_t globals[5][2] = {
    {CS_WM_WINDOW_LIST, CS_WM_WINDOW_LIST + 4u}, {CS_WM_PORT, CS_WM_PORT + 4u}, {CS_WM_GRAY_RGN, CS_WM_GRAY_RGN + 4u},
    {CS_WM_DESK_PATTERN, CS_WM_DESK_PATTERN + 8u}, {CS_WM_DESK_HOOK, CS_WM_DESK_HOOK + 4u}};
static const uint8_t desk_rows[8] = {0xaa, 0x55, 0xaa, 0x55, 0xaa, 0x55, 0xaa, 0x55};

static int overlaps(uint32_t begin, uint32_t end, uint32_t other_begin, uint32_t other_end)
{
    return begin < end && other_begin < other_end && begin < other_end && other_begin < end;
}

static void put16(uint8_t *p, unsigned v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void put32(uint8_t *p, uint32_t v) { put16(p, (unsigned)(v >> 16)); put16(p + 2, (unsigned)(v & 0xffffu)); }

static void put_rect(uint8_t *p, unsigned top, unsigned left, unsigned bottom, unsigned right)
{
    put16(p, top); put16(p + 2, left); put16(p + 4, bottom); put16(p + 6, right);
}

/* A rectangular region behind its master pointer: the pointer, the size word and the bounding rectangle. */
static void put_region(uint8_t *ram, uint32_t handle, unsigned top, unsigned left, unsigned bottom, unsigned right)
{
    uint8_t *h = ram + handle;
    put32(h, handle + 4u);
    put16(h + 4, CS_WM_REGION_BYTES);
    put_rect(h + 6, top, left, bottom, right);
}

static uint32_t block_end(const cs_window_in *in, unsigned i)
{
    return in->block[i] + (i ? CS_WM_HANDLE_BYTES : CS_WM_PORT_BYTES);
}

static void paint_rows(uint8_t *screen, unsigned rows);

cs_window_status cs_window_init(const cs_window_in *in)
{
    if (!in || !in->ram_bytes || !in->screen_base || (in->screen_base & 1u)) return CS_WM_ARGUMENT;
    for (unsigned i = 0; i < 4u; ++i)
        if (!in->block[i] || (in->block[i] & 1u)) return CS_WM_ARGUMENT;
    const uint32_t screen_end = in->screen_base + SCREEN_BYTES;
    if (screen_end <= in->screen_base || screen_end > in->ram_bytes ||
        overlaps(in->screen_base, screen_end, 0, 0xc00u))                     /* the low-memory globals page */
        return CS_WM_RANGE;
    for (unsigned i = 0; i < 4u; ++i) {
        const uint32_t end = block_end(in, i);
        if (end <= in->block[i] || end > in->ram_bytes || overlaps(in->block[i], end, in->screen_base, screen_end) ||
            overlaps(in->block[i], end, CS_WM_MBAR_HEIGHT_VAR, CS_WM_MBAR_HEIGHT_VAR + 2u))
            return CS_WM_RANGE;
        for (unsigned j = 0; j < 5u; ++j)
            if (overlaps(in->block[i], end, globals[j][0], globals[j][1])) return CS_WM_RANGE;
        for (unsigned j = i + 1u; j < 4u; ++j)
            if (overlaps(in->block[i], end, in->block[j], block_end(in, j))) return CS_WM_RANGE;
    }
    for (unsigned k = 0; k < 2u; ++k) {
        if (overlaps(CS_WM_MBAR_HEIGHT_VAR, CS_WM_MBAR_HEIGHT_VAR + 2u, in->keep[k][0], in->keep[k][1]) ||
            overlaps(in->screen_base, screen_end, in->keep[k][0], in->keep[k][1]))
            return CS_WM_KEEP;
        for (unsigned i = 0; i < 4u; ++i)
            if (overlaps(in->block[i], block_end(in, i), in->keep[k][0], in->keep[k][1])) return CS_WM_KEEP;
        for (unsigned j = 0; j < 5u; ++j)
            if (overlaps(globals[j][0], globals[j][1], in->keep[k][0], in->keep[k][1])) return CS_WM_KEEP;
    }

    uint8_t *ram = (uint8_t *)in->ram;
    /* The port, initialised as OpenPort's published table says, over the whole main screen. */
    uint8_t *port = ram + in->block[0];
    for (unsigned i = 0; i < CS_WM_PORT_BYTES; ++i) port[i] = 0;
    put32(port + 2, in->screen_base);                               /* portBits: baseAddr, rowBytes, bounds */
    put16(port + 6, CS_WM_SCREEN_ROW_BYTES);
    put_rect(port + 8, 0, 0, CS_WM_SCREEN_HEIGHT, CS_WM_SCREEN_WIDTH);
    put_rect(port + 16, 0, 0, CS_WM_SCREEN_HEIGHT, CS_WM_SCREEN_WIDTH);         /* portRect */
    put32(port + 24, in->block[1]);                                 /* visRgn */
    put32(port + 28, in->block[2]);                                 /* clipRgn */
    for (unsigned i = 0; i < 8u; ++i) { port[32 + i] = 0x00; port[40 + i] = 0xff; port[58 + i] = 0xff; }  /* bkPat, fillPat, pnPat */
    put16(port + 52, 1); put16(port + 54, 1);                       /* pnSize (v, h); pnLoc is (0, 0) */
    put16(port + 56, 8);                                            /* pnMode: patCopy */
    put16(port + 72, 1);                                            /* txMode: srcOr */
    put32(port + 80, 33);                                           /* fgColor: blackColor */
    put32(port + 84, 30);                                           /* bkColor: whiteColor */
    put_region(ram, in->block[1], 0, 0, CS_WM_SCREEN_HEIGHT, CS_WM_SCREEN_WIDTH);
    put_region(ram, in->block[2], 0x8000u, 0x8000u, 0x7fffu, 0x7fffu);  /* (-32768, -32768, 32767, 32767) */
    put_region(ram, in->block[3], CS_WM_MENU_BAR_HEIGHT, 0, CS_WM_SCREEN_HEIGHT, CS_WM_SCREEN_WIDTH);

    put32(ram + CS_WM_WINDOW_LIST, 0);
    put32(ram + CS_WM_PORT, in->block[0]);
    put32(ram + CS_WM_GRAY_RGN, in->block[3]);
    for (unsigned i = 0; i < 8u; ++i) ram[CS_WM_DESK_PATTERN + i] = desk_rows[i];
    put32(ram + CS_WM_DESK_HOOK, 0);
    put16(ram + CS_WM_MBAR_HEIGHT_VAR, CS_WM_MENU_BAR_HEIGHT);
    paint_rows(ram + in->screen_base, CS_WM_SCREEN_HEIGHT);
    return CS_WM_OK;
}

void cs_window_empty_bar(uint8_t *screen)
{
    paint_rows(screen, CS_WM_MENU_BAR_HEIGHT);
}

static void paint_rows(uint8_t *screen, unsigned rows)
{
    /* The desktop: a white menu bar with a black line along its bottom row, the pattern below it, and black rounded
     * corners. A set bit is black. */
    for (unsigned y = 0; y < rows; ++y) {
        const uint8_t value = y < CS_WM_MENU_BAR_HEIGHT - 1u ? 0x00 : y == CS_WM_MENU_BAR_HEIGHT - 1u ? 0xff : desk_rows[y & 7u];
        uint8_t *row = screen + ((uint32_t)y << ROW_SHIFT);
        for (unsigned b = 0; b < CS_WM_SCREEN_ROW_BYTES; ++b) row[b] = value;
    }
    /* A corner pixel (dx, dy) of the radius-8 block is black when its centre lies outside the circle of radius 8 around
     * the block's inner corner: (15 - 2dx)^2 + (15 - 2dy)^2 > 256. The squares of the odd numbers 1 to 15 come from a
     * table: the 68000 has no 32-bit multiply and the ROM links no library. */
    static const uint16_t square[16] = {0, 1, 4, 9, 16, 25, 36, 49, 64, 81, 100, 121, 144, 169, 196, 225};
    for (unsigned dy = 0; dy < CS_WM_CORNER_RADIUS; ++dy)
        for (unsigned dx = 0; dx < CS_WM_CORNER_RADIUS; ++dx) {
            if (square[2u * CS_WM_CORNER_RADIUS - 2u * dx - 1u] + square[2u * CS_WM_CORNER_RADIUS - 2u * dy - 1u] <=
                4u * CS_WM_CORNER_RADIUS * CS_WM_CORNER_RADIUS) continue;
            for (unsigned side = 0; side < (rows == CS_WM_SCREEN_HEIGHT ? 4u : 2u); ++side) {
                const unsigned x = (side & 1u) ? CS_WM_SCREEN_WIDTH - 1u - dx : dx;
                const unsigned y = (side & 2u) ? CS_WM_SCREEN_HEIGHT - 1u - dy : dy;
                screen[((uint32_t)y << ROW_SHIFT) + (x >> 3)] |= (uint8_t)(0x80u >> (x & 7u));
            }
        }
}
