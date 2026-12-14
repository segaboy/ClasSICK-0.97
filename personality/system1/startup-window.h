/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#ifndef CLASSICK_SYSTEM1_STARTUP_WINDOW_H
#define CLASSICK_SYSTEM1_STARTUP_WINDOW_H
#include <stddef.h>
#include <stdint.h>

/* SPEC-0174. InitWindows for the Mac startup profile: the Window Manager port, three regions, the Window Manager's
 * low-memory globals and a placeholder desktop (decision W1: original shapes, no text, no font data). Global
 * addresses are from Apple's published global-variable table. */
enum {
    CS_WM_WINDOW_LIST = 0x9d6,      /* long: pointer to the first window; 0 for an empty list */
    CS_WM_PORT = 0x9de,             /* long: pointer to the Window Manager port */
    CS_WM_GRAY_RGN = 0x9ee,         /* long: handle to the desktop region */
    CS_WM_DESK_PATTERN = 0xa3c,     /* 8 bytes: the pattern the desktop is painted in */
    CS_WM_DESK_HOOK = 0xa6c,        /* long: address of an application's desktop-painting routine; 0 for none */
    CS_WM_MBAR_HEIGHT_VAR = 0xbaa       /* word: height of the menu bar in pixels */
};
#define CS_WM_PORT_BYTES 108u               /* the GrafPort record */
#define CS_WM_REGION_BYTES 10u              /* a rectangular region: size word and bounding rectangle */
#define CS_WM_HANDLE_BYTES 14u              /* a master pointer (4) and a rectangular region (10) */
#define CS_WM_SCREEN_ROW_BYTES 64u
#define CS_WM_SCREEN_HEIGHT 342u
#define CS_WM_SCREEN_WIDTH 512u
#define CS_WM_MENU_BAR_HEIGHT 20u
#define CS_WM_CORNER_RADIUS 8u              /* placeholder rounded screen corners (decision W1) */

typedef struct {
    uintptr_t ram;                  /* host address of guest byte 0 */
    uint32_t ram_bytes;             /* guest RAM size; every span below must lie inside it */
    uint32_t block[4];              /* guest addresses: the port record (CS_WM_PORT_BYTES), then the visRgn, clipRgn and
                                       GrayRgn handles (CS_WM_HANDLE_BYTES each; a handle is the address of its master pointer) */
    uint32_t screen_base;           /* ScrnBase: the main screen's bits */
    uint32_t keep[2][2];            /* guest spans {begin, end} that must not be written; empty when begin >= end */
} cs_window_in;

typedef enum {
    CS_WM_OK = 0,
    CS_WM_ARGUMENT,                 /* an input is unusable (odd or zero address, no RAM) */
    CS_WM_RANGE,                    /* a block or the screen lies outside RAM or overlaps another span or a global */
    CS_WM_KEEP                      /* a span the call must not write overlaps one that must be kept */
} cs_window_status;

/* On CS_WM_OK the port record, the three regions, the five globals and the screen are written; on any other status
 * nothing is written. The current port, the Window Manager's other globals, the cursor and the menu bar's contents
 * are not touched. */
cs_window_status cs_window_init(const cs_window_in *in);

/* SPEC-0195. The caller supplies the validated first 20 rows of the screen. */
void cs_window_empty_bar(uint8_t *screen);
#endif
