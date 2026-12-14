/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#include "startup-quickdraw.h"

/* Placeholder dither arrangements with the published densities (decision Q1). White and black are definitional (no
 * pixel set, every pixel set) and gray is the finest 50 percent arrangement, a checkerboard. Each row byte is one
 * row of the 8 x 8 pattern, most significant bit leftmost. */
static const uint8_t gray_rows[8] = {0xaa, 0x55, 0xaa, 0x55, 0xaa, 0x55, 0xaa, 0x55};
static const uint8_t lt_gray_rows[8] = {0x11, 0x44, 0x11, 0x44, 0x11, 0x44, 0x11, 0x44};   /* 2 of 8 bits per row */
static const uint8_t dk_gray_rows[8] = {0xee, 0xbb, 0xee, 0xbb, 0xee, 0xbb, 0xee, 0xbb};   /* 6 of 8 bits per row */

/* Placeholder arrow: a solid head with a short tail, hot spot at the top-left pixel. The mask is the image dilated
 * by one pixel in every direction, so every set pixel is inside it and the image has a one-pixel outline. */
static const uint16_t arrow_data[16] = {0x8000, 0xc000, 0xe000, 0xf000, 0xf800, 0xfc00, 0xfe00, 0xfc00,
                                        0xd800, 0x8c00, 0x0c00, 0x0600, 0x0600, 0x0000, 0x0000, 0x0000};
static const uint16_t arrow_mask[16] = {0xe000, 0xf000, 0xf800, 0xfc00, 0xfe00, 0xff00, 0xff00, 0xff00,
                                        0xfe00, 0xfe00, 0xdf00, 0x1f00, 0x0f00, 0x0f00, 0x0000, 0x0000};

static int overlaps(uint32_t begin, uint32_t end, uint32_t other_begin, uint32_t other_end)
{
    return begin < end && other_begin < other_end && begin < other_end && other_begin < end;
}

static void put16(uint8_t *p, unsigned v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void put32(uint8_t *p, uint32_t v) { put16(p, (unsigned)(v >> 16)); put16(p + 2, (unsigned)(v & 0xffffu)); }

cs_quickdraw_status cs_quickdraw_init(const cs_quickdraw_in *in)
{
    if (!in || !in->screen_base || (in->screen_base & 1u) || (in->global_ptr & 1u) || (in->a5 & 1u) ||
        (in->base & 1u) || in->base >= in->a5 || in->a5 > in->top)
        return CS_QD_ARGUMENT;
    /* The variables must lie wholly below A5 and above the world's base, and the pointer cell at A5 must fit. */
    if (in->global_ptr < in->base + CS_QD_BELOW_BYTES || in->global_ptr + CS_QD_ABOVE_BYTES > in->a5 ||
        in->top - in->a5 < 4u)
        return CS_QD_RANGE;
    const uint32_t low = in->global_ptr - CS_QD_BELOW_BYTES, high = in->global_ptr + CS_QD_ABOVE_BYTES;
    for (unsigned i = 0; i < 2u; ++i)
        if (overlaps(low, high, in->keep[i][0], in->keep[i][1]) ||
            overlaps(in->a5, in->a5 + 4u, in->keep[i][0], in->keep[i][1]))
            return CS_QD_KEEP;

    /* Every one of the 130 bytes from randSeed to the end of thePort is written below (thePort 4, five patterns 40,
     * the arrow 68, screenBits 14 and randSeed 4, with no gaps), so nothing is cleared first. */
    uint8_t *g = (uint8_t *)(in->ram + in->global_ptr);
    for (unsigned i = 0; i < 8u; ++i) {
        g[CS_QD_WHITE + (int)i] = 0x00;
        g[CS_QD_BLACK + (int)i] = 0xff;
        g[CS_QD_GRAY + (int)i] = gray_rows[i];
        g[CS_QD_LT_GRAY + (int)i] = lt_gray_rows[i];
        g[CS_QD_DK_GRAY + (int)i] = dk_gray_rows[i];
    }
    uint8_t *arrow = g + CS_QD_ARROW;                         /* data[16], mask[16], hot spot (v, h) */
    for (unsigned i = 0; i < 16u; ++i) { put16(arrow + 2u * i, arrow_data[i]); put16(arrow + 32u + 2u * i, arrow_mask[i]); }
    put16(arrow + 64u, 0); put16(arrow + 66u, 0);
    uint8_t *bits = g + CS_QD_SCREEN_BITS;                    /* baseAddr, rowBytes, bounds (top, left, bottom, right) */
    put32(bits, in->screen_base); put16(bits + 4, CS_QD_SCREEN_ROW_BYTES);
    put16(bits + 6, 0); put16(bits + 8, 0); put16(bits + 10, CS_QD_SCREEN_HEIGHT); put16(bits + 12, CS_QD_SCREEN_WIDTH);
    put32(g + CS_QD_RAND_SEED, 1u);
    put32(g + CS_QD_THE_PORT, 0u);                            /* thePort is NIL */
    put32((uint8_t *)(in->ram + in->a5), in->global_ptr);     /* the pointer to thePort, stored where A5 points */
    return CS_QD_OK;
}

/* The initial values are the published OpenPort/InitPort table (Inside Macintosh, QuickDraw): portBits is screenBits,
 * portRect and visRgn are the screen's bounds, clipRgn is wide open, the background pattern is white, the fill and pen
 * patterns black, the pen is one by one at (0, 0) in patCopy, hidden level 0, text in the system font, plain, srcOr, size
 * 0, no extra space, black on white, and no picture, region or polygon is being saved and the graphics procedures are NIL. */
static void put_rect(uint8_t *p, unsigned top, unsigned left, unsigned bottom, unsigned right)
{
    put16(p, top); put16(p + 2, left); put16(p + 4, bottom); put16(p + 6, right);
}

static void put_region(uint8_t *ram, uint32_t handle, unsigned top, unsigned left, unsigned bottom, unsigned right)
{
    uint8_t *h = ram + handle;
    put32(h, handle + 4u);
    put16(h + 4, 10u);
    put_rect(h + 6, top, left, bottom, right);
}

cs_quickdraw_status cs_quickdraw_open_port(const cs_quickdraw_port_in *in)
{
    if (!in || !in->ram_bytes || !in->screen_base || (in->screen_base & 1u) || !in->port || (in->port & 1u) ||
        !in->vis || (in->vis & 1u) || !in->clip || (in->clip & 1u))
        return CS_QD_ARGUMENT;
    const uint32_t screen_end = in->screen_base + 21888u;                     /* 342 rows of 64 bytes */
    const uint32_t span[3][2] = {{in->port, in->port + CS_QD_PORT_BYTES}, {in->vis, in->vis + CS_QD_REGION_BLOCK_BYTES},
                                 {in->clip, in->clip + CS_QD_REGION_BLOCK_BYTES}};
    if (screen_end <= in->screen_base || screen_end > in->ram_bytes || overlaps(in->screen_base, screen_end, 0, 0xc00u))
        return CS_QD_RANGE;
    for (unsigned i = 0; i < 3u; ++i) {
        if (span[i][1] <= span[i][0] || span[i][1] > in->ram_bytes || span[i][0] < 0xc00u ||
            overlaps(span[i][0], span[i][1], in->screen_base, screen_end))
            return CS_QD_RANGE;
        for (unsigned j = i + 1u; j < 3u; ++j)
            if (overlaps(span[i][0], span[i][1], span[j][0], span[j][1])) return CS_QD_RANGE;
        for (unsigned k = 0; k < 2u; ++k)
            if (overlaps(span[i][0], span[i][1], in->keep[k][0], in->keep[k][1])) return CS_QD_KEEP;
    }
    uint8_t *ram = (uint8_t *)in->ram;
    uint8_t *port = ram + in->port;
    for (unsigned i = 0; i < CS_QD_PORT_BYTES; ++i) port[i] = 0;              /* device 0: the main screen */
    put32(port + 2, in->screen_base);                                         /* portBits: baseAddr, rowBytes, bounds */
    put16(port + 6, CS_QD_SCREEN_ROW_BYTES);
    put_rect(port + 8, 0, 0, CS_QD_SCREEN_HEIGHT, CS_QD_SCREEN_WIDTH);
    put_rect(port + 16, 0, 0, CS_QD_SCREEN_HEIGHT, CS_QD_SCREEN_WIDTH);       /* portRect */
    put32(port + 24, in->vis);
    put32(port + 28, in->clip);
    for (unsigned i = 0; i < 8u; ++i) { port[40 + i] = 0xff; port[58 + i] = 0xff; }   /* fillPat, pnPat; bkPat stays white */
    put16(port + 52, 1); put16(port + 54, 1);                                 /* pnSize (v, h); pnLoc is (0, 0) */
    put16(port + 56, 8);                                                      /* pnMode: patCopy */
    put16(port + 72, 1);                                                      /* txMode: srcOr */
    put32(port + 80, 33);                                                     /* fgColor: blackColor */
    put32(port + 84, 30);                                                     /* bkColor: whiteColor */
    put_region(ram, in->vis, 0, 0, CS_QD_SCREEN_HEIGHT, CS_QD_SCREEN_WIDTH);
    put_region(ram, in->clip, 0x8000u, 0x8000u, 0x7fffu, 0x7fffu);            /* (-32768, -32768, 32767, 32767) */
    return CS_QD_OK;
}
