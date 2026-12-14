/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#include "startup-scrap.h"

/* SPEC-0178: the scrap information record. Offsets: 0 ScrapSize, 4 ScrapHandle, 8 ScrapCount, 10 ScrapState,
 * 12 ScrapName. */
static void put_long(volatile uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)(value >> 24);
    p[1] = (uint8_t)(value >> 16);
    p[2] = (uint8_t)(value >> 8);
    p[3] = (uint8_t)value;
}

void cs_startup_scrap_seed(volatile uint8_t *scrap)
{
    for (unsigned i = 0; i < CS_STARTUP_SCRAP_BYTES; ++i)
        scrap[i] = 0;
    scrap[10] = 0xffu;                  /* ScrapState -1: not initialized */
    scrap[11] = 0xffu;
}

int16_t cs_startup_scrap_state(const volatile uint8_t *scrap)
{
    return (int16_t)(uint16_t)(((unsigned)scrap[10] << 8) | scrap[11]);
}

static void change_count(volatile uint8_t *scrap)
{
    const uint16_t count = (uint16_t)((((unsigned)scrap[8] << 8) | scrap[9]) + 1u);
    scrap[8] = (uint8_t)(count >> 8);   /* ScrapCount changes whenever ZeroScrap is called */
    scrap[9] = (uint8_t)count;
}

void cs_startup_scrap_create(volatile uint8_t *scrap, uint32_t handle)
{
    put_long(scrap, 0);                 /* ScrapSize: an empty scrap */
    put_long(scrap + 4, handle);        /* ScrapHandle: the scrap is in memory */
    change_count(scrap);
    scrap[10] = 0;                      /* ScrapState +1: in memory */
    scrap[11] = 1;
    put_long(scrap + 12, 0);            /* ScrapName: only meaningful for a scrap on disk */
}

void cs_startup_scrap_empty(volatile uint8_t *scrap)
{
    put_long(scrap, 0);                 /* ScrapSize: emptied; the handle and the state are kept */
    change_count(scrap);
}
