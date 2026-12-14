/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#ifndef CLASSICK_SYSTEM1_STARTUP_QUICKDRAW_H
#define CLASSICK_SYSTEM1_STARTUP_QUICKDRAW_H
#include <stddef.h>
#include <stdint.h>

/* InitGraf ($A86E) for the startup profile (SPEC-0172). The call receives a pointer to QuickDraw's `thePort`
 * variable. The QuickDraw global variables sit below it in reverse declaration order (thePort, white, black, gray,
 * ltGray, dkGray, arrow, screenBits, randSeed from high to low memory), and the call stores that pointer at the
 * location A5 points to. Guest memory is addressed as `ram + address`; the function holds no target code.
 *
 * The three patterns that are not definitional (gray, ltGray, dkGray) and the arrow cursor are ORIGINAL PLACEHOLDERS
 * authored for this project (decision Q1): they have the published densities (50, 25 and 75 percent) and an arrow
 * shape, and they are not the bits of the published figures. */

/* Offsets of each variable from the pointer the call is given (the address of thePort). */
enum {
    CS_QD_THE_PORT = 0, CS_QD_WHITE = -8, CS_QD_BLACK = -16, CS_QD_GRAY = -24, CS_QD_LT_GRAY = -32,
    CS_QD_DK_GRAY = -40, CS_QD_ARROW = -108, CS_QD_SCREEN_BITS = -122, CS_QD_RAND_SEED = -126
};
#define CS_QD_BELOW_BYTES 126u      /* from the lowest variable (randSeed) to the pointer */
#define CS_QD_ABOVE_BYTES 4u        /* thePort itself */
#define CS_QD_SCREEN_ROW_BYTES 64u  /* the 512 x 342 main screen of the Macintosh 128K */
#define CS_QD_SCREEN_HEIGHT 342u
#define CS_QD_SCREEN_WIDTH 512u

typedef struct {
    uintptr_t ram;
    uint32_t global_ptr;    /* the pointer passed to the call: the address of thePort */
    uint32_t a5;            /* the application's A5 (the pointer is stored at this address) */
    uint32_t base;          /* the lowest address of the A5 world below A5 (CurStackBase) */
    uint32_t top;           /* the end of the memory the application world may occupy (the screen base) */
    uint32_t screen_base;   /* ScrnBase, the address of the main screen's bits */
    uint32_t keep[2][2];    /* guest spans {begin, end} that must not be written; empty when begin >= end */
} cs_quickdraw_in;

typedef enum {
    CS_QD_OK = 0,
    CS_QD_ARGUMENT,         /* an input is unusable (odd or unaligned pointer, empty world, no screen) */
    CS_QD_RANGE,            /* the globals or the pointer cell do not lie inside the application's A5 world */
    CS_QD_KEEP              /* a write would touch a span the caller keeps */
} cs_quickdraw_status;

cs_quickdraw_status cs_quickdraw_init(const cs_quickdraw_in *in);

/* OpenPort ($A86F, SPEC-0190): initialize a GrafPort record and give it its two regions. The caller allocates the
 * regions: a handle is the address of a four-byte master pointer that precedes its ten-byte rectangular region, so each
 * of `vis` and `clip` is a block of CS_QD_REGION_BLOCK_BYTES. On CS_QD_OK the 108-byte port record at `port` and both
 * region blocks are written (the master pointers too) and nothing else; on any other status nothing is written. Setting
 * thePort is the caller's business. */
#define CS_QD_PORT_BYTES 108u
#define CS_QD_REGION_BLOCK_BYTES 14u
typedef struct {
    uintptr_t ram;
    uint32_t ram_bytes;     /* guest RAM size; every span must lie inside it */
    uint32_t port;          /* the GrafPort record (CS_QD_PORT_BYTES) */
    uint32_t vis, clip;     /* the visRgn and clipRgn handle blocks (CS_QD_REGION_BLOCK_BYTES each) */
    uint32_t screen_base;   /* ScrnBase: the main screen's bits */
    uint32_t keep[2][2];    /* guest spans {begin, end} that must not be written; empty when begin >= end */
} cs_quickdraw_port_in;

cs_quickdraw_status cs_quickdraw_open_port(const cs_quickdraw_port_in *in);
#endif
