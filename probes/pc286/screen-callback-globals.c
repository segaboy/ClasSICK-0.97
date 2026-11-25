/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
/* Private trial configuration. Install a returning screen-size callback
 * after normal drive initialization, before these globals enter guest RAM. */
#define cs_mac128k_seed_floppy_startup_globals cs_probe_seed_floppy_globals
#include "../../personality/system1/startup-globals.c"
#undef cs_mac128k_seed_floppy_startup_globals
#include "../../personality/system1/banked-services.h"

int cs_mac128k_seed_floppy_startup_globals(volatile uint8_t *page100, size_t bytes)
{
    if (!cs_probe_seed_floppy_globals(page100, bytes))
        return 0;
    /* The second word of the authored HideCursor thunk is a plain RTS.
     * Calling it executes no HideCursor operation and preserves all registers. */
    store_pointer(page100, 0x0810u, CS_S1_HIDE_CURSOR_TOKEN + 2);
    return 1;
}
