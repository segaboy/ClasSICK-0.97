/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. Original synthetic fixtures. */
#include "../personality/system1/startup-window.h"
#include <stdio.h>
#include <string.h>

/* SPEC-0174: InitWindows on a 128 KiB guest. The port and the three region handles sit in the system zone (0xA700
 * onward, back to back), the screen at 0x1A700 and the call's frame (the return address) at 0x19B72. The expected
 * image is built here, byte by byte, from the published record layouts and from per-pixel geometry done with
 * floating point (the core uses scaled integers), and the whole 128 KiB is compared. */
static unsigned checks;
#define CHECK(expr) do { ++checks; if(!(expr)) { fprintf(stderr,"line %d: %s\n",__LINE__,#expr);return 1; } } while(0)
enum { RAM_BYTES = 0x20000, PORT = 0xa700, VIS = 0xa76c, CLIP = 0xa77a, GRAY = 0xa788, SCREEN = 0x1a700, FRAME = 0x19b72 };
static uint8_t ram[RAM_BYTES], want[RAM_BYTES];

static void reset(uint8_t *image) { memset(image, 0x5a, RAM_BYTES); }
static void w16(uint8_t *image, unsigned at, unsigned v) { image[at] = (uint8_t)(v >> 8); image[at + 1] = (uint8_t)v; }
static void w32(uint8_t *image, unsigned at, uint32_t v) { w16(image, at, (unsigned)(v >> 16)); w16(image, at + 2, (unsigned)(v & 0xffffu)); }
static void rect(uint8_t *image, unsigned at, unsigned t, unsigned l, unsigned b, unsigned r)
{
    w16(image, at, t); w16(image, at + 2, l); w16(image, at + 4, b); w16(image, at + 6, r);
}
static void region(uint8_t *image, unsigned handle, unsigned t, unsigned l, unsigned b, unsigned r)
{
    w32(image, handle, handle + 4u); w16(image, handle + 4u, 10u); rect(image, handle + 6u, t, l, b, r);
}

/* One screen pixel, by the published description: a white menu bar of 20 rows with a black line in its last row, a
 * 50 percent checkerboard below it, and black outside quarter circles of radius 8 at the four corners. */
static int black(unsigned x, unsigned y)
{
    const double radius = 8.0;
    double cx = x < 256u ? radius : 512.0 - radius, cy = y < 171u ? radius : 342.0 - radius;
    int corner = (x < 8u || x >= 504u) && (y < 8u || y >= 334u);
    if (corner) {
        double dx = (double)x + 0.5 - cx, dy = (double)y + 0.5 - cy;
        if (dx * dx + dy * dy > radius * radius) return 1;
    }
    if (y < 19u) return 0;
    if (y == 19u) return 1;
    return ((x + y) % 2u) == 0u;
}

static void build_want(void)
{
    reset(want);
    /* The 108-byte port, field by field (published GrafPort order and OpenPort initial values). */
    memset(want + PORT, 0, 108);
    w32(want, PORT + 2, SCREEN); w16(want, PORT + 6, 64); rect(want, PORT + 8, 0, 0, 342, 512);   /* portBits */
    rect(want, PORT + 16, 0, 0, 342, 512);                                                        /* portRect */
    w32(want, PORT + 24, VIS); w32(want, PORT + 28, CLIP);
    memset(want + PORT + 32, 0x00, 8); memset(want + PORT + 40, 0xff, 8);                         /* bkPat white, fillPat black */
    w16(want, PORT + 52, 1); w16(want, PORT + 54, 1);                                             /* pnSize (1,1) */
    w16(want, PORT + 56, 8);                                                                      /* patCopy */
    memset(want + PORT + 58, 0xff, 8);                                                            /* pnPat black */
    w16(want, PORT + 72, 1);                                                                      /* srcOr */
    w32(want, PORT + 80, 33); w32(want, PORT + 84, 30);                                           /* black, white */
    region(want, VIS, 0, 0, 342, 512);
    region(want, CLIP, 0x8000, 0x8000, 0x7fff, 0x7fff);
    region(want, GRAY, 20, 0, 342, 512);
    w32(want, 0x9d6, 0); w32(want, 0x9de, PORT); w32(want, 0x9ee, GRAY);
    for (unsigned i = 0; i < 8; ++i) want[0xa3c + i] = (i & 1u) ? 0x55 : 0xaa;
    w32(want, 0xa6c, 0); w16(want, 0xbaa, 20);
    for (unsigned y = 0; y < 342; ++y)
        for (unsigned xb = 0; xb < 64; ++xb) {
            uint8_t v = 0;
            for (unsigned bit = 0; bit < 8; ++bit) v = (uint8_t)(v | (black(xb * 8u + bit, y) ? 0x80u >> bit : 0u));
            want[SCREEN + y * 64u + xb] = v;
        }
}

static cs_window_in input(void)
{
    cs_window_in in;
    memset(&in, 0, sizeof in);
    in.ram = (uintptr_t)ram; in.ram_bytes = RAM_BYTES; in.block[0] = PORT; in.block[1] = VIS; in.block[2] = CLIP; in.block[3] = GRAY;
    in.screen_base = SCREEN; in.keep[0][0] = FRAME; in.keep[0][1] = FRAME + 4;
    return in;
}

static int refused(cs_window_in in, cs_window_status status)
{
    uint8_t before[RAM_BYTES];
    reset(ram); memcpy(before, ram, sizeof ram);
    ++checks;
    if (cs_window_init(&in) != status) { fprintf(stderr, "status differs (want %d)\n", (int)status); return 1; }
    ++checks;
    if (memcmp(before, ram, sizeof ram)) { fprintf(stderr, "a refused call wrote memory\n"); return 1; }
    return 0;
}

int main(void)
{
    build_want();
    cs_window_in in = input();
    reset(ram);
    CHECK(cs_window_init(&in) == CS_WM_OK);
    CHECK(memcmp(ram, want, sizeof ram) == 0);
    /* A bar redraw must repair even the corner pixels without repainting the desktop. */
    memset(ram + SCREEN, 0x69, 20u * 64u);
    ram[SCREEN + 20u * 64u] = want[SCREEN + 20u * 64u] = 0x3c;
    ram[SCREEN + 342u * 64u - 1] = want[SCREEN + 342u * 64u - 1] = 0;
    cs_window_empty_bar(ram + SCREEN);
    CHECK(memcmp(ram, want, sizeof ram) == 0);
    build_want();
    ram[SCREEN + 20u * 64u] = want[SCREEN + 20u * 64u];
    ram[SCREEN + 342u * 64u - 1] = want[SCREEN + 342u * 64u - 1];
    /* Hand-derived spot values: the offsets of the fields, so a layout slip in both builders would still show. */
    CHECK(ram[PORT + 7] == 64 && ram[PORT + 11] == 0 && ram[PORT + 14] == 0x02 && ram[PORT + 15] == 0x00);
    CHECK(ram[PORT + 20] == 0x01 && ram[PORT + 21] == 0x56);                      /* portRect.bottom = 342 */
    CHECK(ram[VIS + 4] == 0 && ram[VIS + 5] == 10 && ram[VIS + 10] == 0x01 && ram[VIS + 11] == 0x56);        /* bottom = 342 */
    CHECK(ram[0xbaa] == 0 && ram[0xbab] == 20);
    CHECK(ram[SCREEN + 8 * 64 + 4] == 0x00);                                      /* inside the menu bar: white */
    CHECK(ram[SCREEN + 19 * 64 + 20] == 0xff);                                    /* the bar's black line */
    CHECK(ram[SCREEN + 20 * 64 + 20] == 0xaa && ram[SCREEN + 21 * 64 + 20] == 0x55);   /* the desktop pattern */
    CHECK(ram[SCREEN + 100 * 64] == 0xaa && ram[SCREEN + 101 * 64 + 63] == 0x55);   /* the pattern runs edge to edge */
    CHECK(ram[SCREEN + 21888] == 0x5a && ram[SCREEN - 1] == 0x5a);                /* the screen's bounds */
    /* The world is the same after a second call. */
    CHECK(cs_window_init(&in) == CS_WM_OK && memcmp(ram, want, sizeof ram) == 0);

    /* The top-left corner by hand (R = 8): pixel (dx, dy) is black when (15 - 2dx)^2 + (15 - 2dy)^2 > 256, which is 5
     * pixels in row 0, then 3, 2, 1, 1 and none in rows 5 to 7, twelve in all. */
    {
        const unsigned expected[8] = {5, 3, 2, 1, 1, 0, 0, 0};
        unsigned total = 0;
        for (unsigned y = 0; y < 8; ++y) {
            unsigned count = 0;
            for (unsigned x = 0; x < 8; ++x) count += (unsigned)((ram[SCREEN + y * 64] >> (7 - x)) & 1);
            CHECK(count == expected[y]);
            total += count;
        }
        CHECK(total == 12);
        CHECK(ram[SCREEN + 0 * 64] == 0xf8 && ram[SCREEN + 1 * 64] == 0xe0 && ram[SCREEN + 2 * 64] == 0xc0 &&
              ram[SCREEN + 3 * 64] == 0x80 && ram[SCREEN + 4 * 64] == 0x80 && ram[SCREEN + 5 * 64] == 0x00);
        CHECK(ram[SCREEN + 63] == 0x1f && ram[SCREEN + 64 + 63] == 0x07);                 /* the top-right corner mirrors it */
        /* The bottom corners mirror it over the gray pattern: row 341 is pattern row 5 (0x55), so the corner ORs in: 0x55|0xf8,
         * 0x55|0x1f; row 340 is pattern row 4 (0xaa), ORed with 0xe0 and 0x07. */
        CHECK(ram[SCREEN + 341 * 64] == 0xfd && ram[SCREEN + 341 * 64 + 63] == 0x5f);
        CHECK(ram[SCREEN + 340 * 64] == 0xea && ram[SCREEN + 340 * 64 + 63] == 0xaf);
    }

    /* Boundaries that must be accepted: blocks back to back, the last handle ending at the screen, the screen at the
     * very end of RAM, the frame touching a span without overlapping it. */
    in = input(); in.block[1] = PORT + 108; in.block[2] = in.block[1] + 14; in.block[3] = in.block[2] + 14;
    reset(ram); CHECK(cs_window_init(&in) == CS_WM_OK);
    in = input(); in.block[3] = SCREEN - 14; reset(ram); CHECK(cs_window_init(&in) == CS_WM_OK);
    in = input(); in.screen_base = RAM_BYTES - 21888u; in.keep[0][0] = 0x40; in.keep[0][1] = 0x44;
    reset(ram); CHECK(cs_window_init(&in) == CS_WM_OK);
    in = input(); in.keep[0][0] = PORT - 4; in.keep[0][1] = PORT; in.keep[1][0] = GRAY + 14; in.keep[1][1] = GRAY + 18;
    reset(ram); CHECK(cs_window_init(&in) == CS_WM_OK);
    in = input(); in.keep[0][0] = 9; in.keep[0][1] = 5;                           /* an empty span never conflicts */
    reset(ram); CHECK(cs_window_init(&in) == CS_WM_OK);
    in = input(); in.keep[0][0] = PORT + 50; in.keep[0][1] = PORT + 40;           /* empty, and inside the port */
    in.keep[1][0] = VIS + 3; in.keep[1][1] = VIS + 3;                             /* zero length, inside a handle */
    reset(ram); CHECK(cs_window_init(&in) == CS_WM_OK);

    /* Refusals: each leaves all 128 KiB untouched. */
    CHECK(cs_window_init(NULL) == CS_WM_ARGUMENT);
    in = input(); in.ram_bytes = 0; CHECK(!refused(in, CS_WM_ARGUMENT));
    in = input(); in.screen_base = 0; CHECK(!refused(in, CS_WM_ARGUMENT));
    in = input(); in.screen_base = SCREEN + 1; CHECK(!refused(in, CS_WM_ARGUMENT));
    in = input(); in.block[0] = 0; CHECK(!refused(in, CS_WM_ARGUMENT));
    in = input(); in.block[0] = PORT + 1; CHECK(!refused(in, CS_WM_ARGUMENT));
    in = input(); in.block[1] = 0; CHECK(!refused(in, CS_WM_ARGUMENT));
    in = input(); in.block[1] = VIS + 1; CHECK(!refused(in, CS_WM_ARGUMENT));
    in = input(); in.block[2] = 0; CHECK(!refused(in, CS_WM_ARGUMENT));
    in = input(); in.block[2] = CLIP + 1; CHECK(!refused(in, CS_WM_ARGUMENT));
    in = input(); in.block[3] = 0; CHECK(!refused(in, CS_WM_ARGUMENT));
    in = input(); in.block[3] = GRAY + 1; CHECK(!refused(in, CS_WM_ARGUMENT));
    in = input(); in.screen_base = RAM_BYTES - 21888u + 2u; CHECK(!refused(in, CS_WM_RANGE));      /* screen past RAM */
    in = input(); in.screen_base = 0x800; CHECK(!refused(in, CS_WM_RANGE));                         /* over the low page */
    in = input(); in.block[0] = RAM_BYTES - 106; CHECK(!refused(in, CS_WM_RANGE));                      /* port past RAM */
    /* RAM of an odd size: a span that ends one byte past it is refused, a span that ends on it is accepted. */
    in = input(); in.ram_bytes = RAM_BYTES - 1; in.screen_base = RAM_BYTES - 21888u; CHECK(!refused(in, CS_WM_RANGE));
    in = input(); in.ram_bytes = RAM_BYTES - 1; in.block[3] = RAM_BYTES - 14; CHECK(!refused(in, CS_WM_RANGE));
    in = input(); in.ram_bytes = RAM_BYTES - 1; in.block[0] = RAM_BYTES - 108; CHECK(!refused(in, CS_WM_RANGE));
    in = input(); in.block[3] = RAM_BYTES - 12; CHECK(!refused(in, CS_WM_RANGE));                       /* handle past RAM */
    in = input(); in.block[1] = PORT + 106; CHECK(!refused(in, CS_WM_RANGE));                            /* vis inside port */
    in = input(); in.block[2] = VIS + 12; CHECK(!refused(in, CS_WM_RANGE));                             /* clip inside vis */
    in = input(); in.block[3] = CLIP; CHECK(!refused(in, CS_WM_RANGE));                                 /* gray = clip */
    in = input(); in.block[0] = SCREEN - 106; CHECK(!refused(in, CS_WM_RANGE));                         /* port into the screen */
    in = input(); in.block[0] = 0x9c0; CHECK(!refused(in, CS_WM_RANGE));                                /* over WindowList */
    in = input(); in.block[1] = 0xa3a; CHECK(!refused(in, CS_WM_RANGE));                                 /* over DeskPattern */
    in = input(); in.block[2] = 0xa6a; CHECK(!refused(in, CS_WM_RANGE));                                /* over DeskHook */
    in = input(); in.block[3] = 0xba8; CHECK(!refused(in, CS_WM_RANGE));                                /* over MBarHeight */
    in = input(); in.block[3] = 0x9ec; CHECK(!refused(in, CS_WM_RANGE));                                /* over GrayRgn */
    in = input(); in.block[1] = 0x9dc; CHECK(!refused(in, CS_WM_RANGE));                                 /* over WMgrPort */
    in = input(); in.keep[0][0] = PORT + 50; in.keep[0][1] = PORT + 51; CHECK(!refused(in, CS_WM_KEEP));
    in = input(); in.keep[1][0] = VIS; in.keep[1][1] = VIS + 1; CHECK(!refused(in, CS_WM_KEEP));
    in = input(); in.keep[0][0] = CLIP + 13; in.keep[0][1] = CLIP + 20; CHECK(!refused(in, CS_WM_KEEP));
    in = input(); in.keep[0][0] = GRAY + 5; in.keep[0][1] = GRAY + 6; CHECK(!refused(in, CS_WM_KEEP));
    in = input(); in.keep[0][0] = 0x9d8; in.keep[0][1] = 0x9d9; CHECK(!refused(in, CS_WM_KEEP));     /* WindowList */
    in = input(); in.keep[1][0] = 0xa40; in.keep[1][1] = 0xa41; CHECK(!refused(in, CS_WM_KEEP));     /* DeskPattern */
    in = input(); in.keep[0][0] = 0xbab; in.keep[0][1] = 0xbac; CHECK(!refused(in, CS_WM_KEEP));     /* MBarHeight */
    in = input(); in.keep[0][0] = SCREEN + 10000; in.keep[0][1] = SCREEN + 10001; CHECK(!refused(in, CS_WM_KEEP));
    in = input(); in.keep[1][0] = SCREEN - 1; in.keep[1][1] = SCREEN + 1; CHECK(!refused(in, CS_WM_KEEP));

    printf("%u startup window checks passed\n", checks);
    return 0;
}
