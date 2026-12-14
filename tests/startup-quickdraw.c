/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. Original synthetic fixtures. */
#include "../personality/system1/startup-quickdraw.h"
#include <stdio.h>
#include <string.h>

/* SPEC-0172: InitGraf on an A5 world laid out as Launch builds it for a 94-byte-above, 256-byte-below application:
 * A5 = 0x1A6C0, base = 0x1A5C0, the pointer to thePort = A5 - 4 = 0x1A6BC, the screen at 0x1A700. Every expected
 * address below is worked out by hand from the published layout (offsets from the pointer: white -8, black -16,
 * gray -24, ltGray -32, dkGray -40, arrow -108, screenBits -122, randSeed -126). */
static unsigned checks;
#define CHECK(expr) do { ++checks; if(!(expr)) { fprintf(stderr,"line %d: %s\n",__LINE__,#expr);return 1; } } while(0)
enum { RAM_BYTES = 0x20000, A5 = 0x1a6c0, BASE = 0x1a5c0, TOP = 0x1a700, PTR = 0x1a6bc };
static uint8_t ram[RAM_BYTES];

static unsigned rd16(unsigned a) { return (unsigned)ram[a] << 8 | ram[a + 1]; }
static uint32_t rd32(unsigned a) { return (uint32_t)rd16(a) << 16 | rd16(a + 2); }
static uint32_t sum(unsigned from, unsigned to)
{
    uint32_t s = 0;
    for (unsigned i = from; i < to; ++i) s = s * 31u + ram[i] + 1u;
    return s;
}
static void reset(void) { memset(ram, 0x5a, sizeof ram); }
static cs_quickdraw_in input(void)
{
    cs_quickdraw_in in;
    memset(&in, 0, sizeof in);
    in.ram = (uintptr_t)ram; in.global_ptr = PTR; in.a5 = A5; in.base = BASE; in.top = TOP; in.screen_base = TOP;
    in.keep[0][0] = 0x77a0; in.keep[0][1] = 0x77a8;
    return in;
}
static unsigned ones(unsigned a, unsigned bytes)
{
    unsigned n = 0;
    for (unsigned i = 0; i < bytes; ++i) for (unsigned b = 0; b < 8u; ++b) n += ((unsigned)ram[a + i] >> b) & 1u;
    return n;
}

static int success(void)
{
    reset();
    cs_quickdraw_in in = input();
    uint32_t below = sum(0, 0x1a63e), above = sum(0x1a6c4, RAM_BYTES);
    CHECK(cs_quickdraw_init(&in) == CS_QD_OK);
    /* Nothing outside the 130 bytes of the variables and the four-byte pointer at A5 changed. */
    CHECK(sum(0, 0x1a63e) == below && sum(0x1a6c4, RAM_BYTES) == above);
    CHECK(rd32(A5) == PTR);                                        /* the pointer to thePort, where A5 points */
    CHECK(rd32(0x1a6bc) == 0);                                     /* thePort is NIL */
    CHECK(rd32(0x1a63e) == 1);                                     /* randSeed */
    CHECK(rd32(0x1a642) == TOP && rd16(0x1a646) == 64 && rd16(0x1a648) == 0 && rd16(0x1a64a) == 0 &&
          rd16(0x1a64c) == 342 && rd16(0x1a64e) == 512);          /* screenBits: base, rowBytes, top, left, bottom, right */
    /* The patterns. White and black are definitional; the others have the published densities. */
    CHECK(ones(0x1a6b4, 8) == 0);                                  /* white: 0 of 64 */
    for (unsigned i = 0; i < 8; ++i) CHECK(ram[0x1a6b4 + i] == 0x00 && ram[0x1a6ac + i] == 0xff);   /* white, black */
    CHECK(ones(0x1a6ac, 8) == 64);                                 /* black */
    CHECK(ones(0x1a6a4, 8) == 32 && ones(0x1a69c, 8) == 16 && ones(0x1a694, 8) == 48);   /* gray, ltGray, dkGray */
    for (unsigned i = 0; i < 8; ++i) {
        CHECK((ram[0x1a6a4 + i] ^ ram[0x1a6a4 + (i ^ 1u)]) == 0xff);     /* gray: each row is the complement of its neighbour */
        CHECK((ram[0x1a694 + i] ^ ram[0x1a69c + i]) == 0xff);            /* dkGray is the complement of ltGray */
        CHECK(ones(0x1a69c + i, 1) == 2 && ones(0x1a694 + i, 1) == 6);   /* a quarter and three quarters in every row */
    }
    /* The arrow: 16 data words, 16 mask words, hot spot (0, 0); the mask is the image dilated by one pixel. */
    for (unsigned r = 0; r < 16; ++r) {
        unsigned data = rd16(0x1a650 + 2 * r), mask = rd16(0x1a650 + 32 + 2 * r), want = 0;
        for (int c = 0; c < 16; ++c)
            for (int dr = -1; dr <= 1; ++dr)
                for (int dc = -1; dc <= 1; ++dc) {
                    int rr = (int)r + dr, cc = c + dc;
                    if (rr >= 0 && rr < 16 && cc >= 0 && cc < 16 && ((rd16(0x1a650 + 2 * (unsigned)rr) >> (15 - cc)) & 1u))
                        want |= 1u << (15 - c);
                }
        CHECK(mask == want && (data & ~mask) == 0);
    }
    CHECK(rd16(0x1a650 + 64) == 0 && rd16(0x1a650 + 66) == 0 && (rd16(0x1a650) & 0x8000u));   /* hot spot is a set pixel */
    CHECK(ones(0x1a650, 32) > 20 && ones(0x1a650, 32) < 80);                                  /* a plausible arrow, not blank */
    static const uint16_t row0[3] = {0x8000, 0xc000, 0xe000};
    for (unsigned i = 0; i < 3; ++i) CHECK(rd16(0x1a650 + 2 * i) == row0[i]);
    /* Calling again overwrites the same bytes and nothing else, whatever the variables held. */
    uint32_t first = sum(0x1a63e, 0x1a6c4);
    memset(ram + 0x1a63e, 0xa5, 0x1a6c4 - 0x1a63e);
    CHECK(cs_quickdraw_init(&in) == CS_QD_OK && sum(0x1a63e, 0x1a6c4) == first);
    /* A non-overlapping keep span is harmless. */
    in.keep[1][0] = 0x1a000; in.keep[1][1] = 0x1a010;
    CHECK(cs_quickdraw_init(&in) == CS_QD_OK);
    return 0;
}

static int refusal(cs_quickdraw_status want, const char *label, void (*tweak)(cs_quickdraw_in *))
{
    reset();
    cs_quickdraw_in in = input();
    if (tweak) tweak(&in);
    uint32_t all = sum(0, RAM_BYTES);
    cs_quickdraw_status status = cs_quickdraw_init(&in);
    if (status != want) fprintf(stderr, "case %s: got %d wanted %d\n", label, (int)status, (int)want);
    CHECK(status == want);
    CHECK(sum(0, RAM_BYTES) == all);
    return 0;
}
static void t_odd_ptr(cs_quickdraw_in *in) { in->global_ptr = PTR - 1; }
static void t_odd_a5(cs_quickdraw_in *in) { in->a5 = A5 + 1; }
static void t_odd_base(cs_quickdraw_in *in) { in->base = BASE + 1; }
static void t_base_high(cs_quickdraw_in *in) { in->base = A5; }
static void t_a5_beyond_top(cs_quickdraw_in *in) { in->a5 = TOP + 2; }
static void t_no_screen(cs_quickdraw_in *in) { in->screen_base = 0; }
static void t_odd_screen(cs_quickdraw_in *in) { in->screen_base = TOP + 1; }
static void t_ptr_high(cs_quickdraw_in *in) { in->global_ptr = A5 - 2; }          /* thePort would end above A5 */
static void t_ptr_at_a5(cs_quickdraw_in *in) { in->global_ptr = A5; }
static void t_ptr_low(cs_quickdraw_in *in) { in->global_ptr = BASE + 124; }       /* randSeed would lie below the base */
static void t_no_cell(cs_quickdraw_in *in) { in->a5 = TOP - 2; in->global_ptr = TOP - 6; }   /* no room for the pointer cell */
static void t_keep_vars(cs_quickdraw_in *in) { in->keep[1][0] = 0x1a63e; in->keep[1][1] = 0x1a63f; }
static void t_keep_thePort(cs_quickdraw_in *in) { in->keep[0][0] = 0x1a6bf; in->keep[0][1] = 0x1a6c0; }
static void t_keep_cell(cs_quickdraw_in *in) { in->keep[1][0] = A5 + 3; in->keep[1][1] = A5 + 4; }
static void t_keep_edge(cs_quickdraw_in *in) { in->keep[1][0] = 0x1a63d; in->keep[1][1] = 0x1a63e; }   /* ends at the first byte: ok */

/* SPEC-0190: OpenPort's record and regions. The port is at 0x9c00, the two region blocks at 0x9d00 and 0x9d20, the screen at
 * 0x1a700; every expected byte is worked out by hand from the published InitPort table. */
enum { PORT = 0x9c00, VIS = 0x9d00, CLIP = 0x9d20 };
static cs_quickdraw_port_in port_input(void)
{
    cs_quickdraw_port_in in;
    memset(&in, 0, sizeof in);
    in.ram = (uintptr_t)ram; in.ram_bytes = RAM_BYTES; in.port = PORT; in.vis = VIS; in.clip = CLIP; in.screen_base = TOP;
    return in;
}

static int port_ok(void)
{
    reset();
    cs_quickdraw_port_in in = port_input();
    CHECK(cs_quickdraw_open_port(&in) == CS_QD_OK);
    CHECK(rd16(PORT) == 0 && rd32(PORT + 2) == TOP && rd16(PORT + 6) == 64);                          /* device, baseAddr, rowBytes */
    CHECK(rd16(PORT + 8) == 0 && rd16(PORT + 10) == 0 && rd16(PORT + 12) == 342 && rd16(PORT + 14) == 512);     /* bounds */
    CHECK(rd16(PORT + 16) == 0 && rd16(PORT + 18) == 0 && rd16(PORT + 20) == 342 && rd16(PORT + 22) == 512);   /* portRect */
    CHECK(rd32(PORT + 24) == VIS && rd32(PORT + 28) == CLIP);
    for (unsigned i = 0; i < 8u; ++i) CHECK(ram[PORT + 32 + i] == 0x00 && ram[PORT + 40 + i] == 0xff && ram[PORT + 58 + i] == 0xff);
    CHECK(rd32(PORT + 48) == 0 && rd16(PORT + 52) == 1 && rd16(PORT + 54) == 1 && rd16(PORT + 56) == 8 && rd16(PORT + 66) == 0);
    CHECK(rd16(PORT + 68) == 0 && ram[PORT + 70] == 0 && rd16(PORT + 72) == 1 && rd16(PORT + 74) == 0 && rd32(PORT + 76) == 0);
    CHECK(rd32(PORT + 80) == 33 && rd32(PORT + 84) == 30 && rd16(PORT + 88) == 0 && rd16(PORT + 90) == 0);
    CHECK(rd32(PORT + 92) == 0 && rd32(PORT + 96) == 0 && rd32(PORT + 100) == 0 && rd32(PORT + 104) == 0);
    CHECK(rd32(VIS) == VIS + 4 && rd16(VIS + 4) == 10 && rd16(VIS + 6) == 0 && rd16(VIS + 8) == 0 && rd16(VIS + 10) == 342 &&
          rd16(VIS + 12) == 512);
    CHECK(rd32(CLIP) == CLIP + 4 && rd16(CLIP + 4) == 10 && rd16(CLIP + 6) == 0x8000 && rd16(CLIP + 8) == 0x8000 &&
          rd16(CLIP + 10) == 0x7fff && rd16(CLIP + 12) == 0x7fff);
    CHECK(ram[PORT - 1] == 0x5a && ram[PORT + 108] == 0x5a && ram[VIS - 1] == 0x5a && ram[VIS + 14] == 0x5a &&
          ram[CLIP - 1] == 0x5a && ram[CLIP + 14] == 0x5a);                                         /* nothing outside the three spans */
    return 0;
}

static int port_refusal(cs_quickdraw_status want, const char *label, void (*mutate)(cs_quickdraw_port_in *))
{
    reset();
    cs_quickdraw_port_in in = port_input();
    mutate(&in);
    uint32_t before = sum(0, RAM_BYTES);
    ++checks;
    if (cs_quickdraw_open_port(&in) != want || sum(0, RAM_BYTES) != before) { fprintf(stderr, "open_port: %s\n", label); return 1; }
    return 0;
}

static void p_odd_port(cs_quickdraw_port_in *in) { in->port = PORT + 1; }
static void p_zero_vis(cs_quickdraw_port_in *in) { in->vis = 0; }
static void p_odd_clip(cs_quickdraw_port_in *in) { in->clip = CLIP + 1; }
static void p_no_ram(cs_quickdraw_port_in *in) { in->ram_bytes = 0; }
static void p_no_screen(cs_quickdraw_port_in *in) { in->screen_base = 0; }
static void p_low_port(cs_quickdraw_port_in *in) { in->port = 0x800; }
static void p_port_beyond(cs_quickdraw_port_in *in) { in->port = RAM_BYTES - 100; }
static void p_overlap_regions(cs_quickdraw_port_in *in) { in->clip = VIS + 8; }
static void p_overlap_port(cs_quickdraw_port_in *in) { in->vis = PORT + 100; }
static void p_on_screen(cs_quickdraw_port_in *in) { in->clip = TOP + 64; }
static void p_keep_port(cs_quickdraw_port_in *in) { in->keep[1][0] = PORT + 107; in->keep[1][1] = PORT + 108; }
static void p_keep_clip(cs_quickdraw_port_in *in) { in->keep[0][0] = CLIP; in->keep[0][1] = CLIP + 1; }
static void p_keep_edge(cs_quickdraw_port_in *in) { in->keep[0][0] = PORT + 108; in->keep[0][1] = VIS; }

int main(void)
{
    if (port_ok()) return 1;
    if (port_refusal(CS_QD_ARGUMENT, "odd port", p_odd_port) || port_refusal(CS_QD_ARGUMENT, "no vis", p_zero_vis) ||
        port_refusal(CS_QD_ARGUMENT, "odd clip", p_odd_clip) || port_refusal(CS_QD_ARGUMENT, "no RAM", p_no_ram) ||
        port_refusal(CS_QD_ARGUMENT, "no screen", p_no_screen))
        return 1;
    if (port_refusal(CS_QD_RANGE, "port in the low globals", p_low_port) || port_refusal(CS_QD_RANGE, "port beyond RAM", p_port_beyond) ||
        port_refusal(CS_QD_RANGE, "regions overlap", p_overlap_regions) || port_refusal(CS_QD_RANGE, "vis overlaps the port", p_overlap_port) ||
        port_refusal(CS_QD_RANGE, "clip on the screen", p_on_screen))
        return 1;
    if (port_refusal(CS_QD_KEEP, "keep the port's last byte", p_keep_port) || port_refusal(CS_QD_KEEP, "keep the clip", p_keep_clip))
        return 1;
    reset();
    cs_quickdraw_port_in edge = port_input();
    p_keep_edge(&edge);
    CHECK(cs_quickdraw_open_port(&edge) == CS_QD_OK);                           /* a kept span in the gap between the blocks is fine */
    CHECK(cs_quickdraw_open_port(NULL) == CS_QD_ARGUMENT);
    if (success()) return 1;
    if (refusal(CS_QD_ARGUMENT, "odd pointer", t_odd_ptr) || refusal(CS_QD_ARGUMENT, "odd A5", t_odd_a5) ||
        refusal(CS_QD_ARGUMENT, "odd base", t_odd_base) || refusal(CS_QD_ARGUMENT, "base at A5", t_base_high) ||
        refusal(CS_QD_ARGUMENT, "A5 beyond top", t_a5_beyond_top) || refusal(CS_QD_ARGUMENT, "no screen", t_no_screen) ||
        refusal(CS_QD_ARGUMENT, "odd screen", t_odd_screen))
        return 1;
    if (refusal(CS_QD_RANGE, "pointer too high", t_ptr_high) || refusal(CS_QD_RANGE, "pointer at A5", t_ptr_at_a5) ||
        refusal(CS_QD_RANGE, "pointer too low", t_ptr_low) || refusal(CS_QD_RANGE, "no pointer cell", t_no_cell))
        return 1;
    if (refusal(CS_QD_KEEP, "keep variables", t_keep_vars) || refusal(CS_QD_KEEP, "keep thePort", t_keep_thePort) ||
        refusal(CS_QD_KEEP, "keep cell", t_keep_cell))
        return 1;
    CHECK(cs_quickdraw_init(NULL) == CS_QD_ARGUMENT);
    reset();
    cs_quickdraw_in in = input();
    t_keep_edge(&in);
    CHECK(cs_quickdraw_init(&in) == CS_QD_OK);                       /* a span that ends where the variables begin is fine */
    /* The lowest and the highest pointers that fit: randSeed exactly at the base, thePort ending exactly at A5. */
    reset(); in = input(); in.global_ptr = BASE + 126;
    CHECK(cs_quickdraw_init(&in) == CS_QD_OK && rd32(BASE) == 1 && rd32(A5) == BASE + 126 && rd32(BASE + 126) == 0);
    reset(); in = input(); in.global_ptr = A5 - 4; in.a5 = TOP - 4;      /* the pointer cell at the very end of the world */
    in.global_ptr = TOP - 8;
    CHECK(cs_quickdraw_init(&in) == CS_QD_OK && rd32(TOP - 4) == TOP - 8);
    printf("%u quickdraw checks passed\n", checks);
    return 0;
}
