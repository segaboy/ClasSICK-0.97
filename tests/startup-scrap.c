/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#include "../personality/system1/startup-scrap.h"
#include <stdio.h>
#include <string.h>

/* SPEC-0178: the scrap information record, byte for byte, as the published layout lays it out (size long, handle long,
 * count word, state word, name long), with guard bytes either side that nothing may touch. */
static int failures;
static void check(const char *label, const uint8_t *got, const uint8_t *want, size_t bytes)
{
    if (memcmp(got, want, bytes)) {
        ++failures;
        fprintf(stderr, "%s differs\n", label);
    }
}

int main(void)
{
    uint8_t area[48];
    volatile uint8_t *const scrap = area + 16;
    memset(area, 0xa5, sizeof area);
    cs_startup_scrap_seed(scrap);
    static const uint8_t seeded[16] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xff, 0, 0, 0, 0};
    check("seed", (const uint8_t *)scrap, seeded, 16);
    if (cs_startup_scrap_state(scrap) != -1) { ++failures; fprintf(stderr, "seeded state is not negative\n"); }
    scrap[0] = 0x55; scrap[12] = 0x66;                          /* stale size and name that creating a scrap must clear */
    cs_startup_scrap_create(scrap, 0x0000a738u);
    static const uint8_t created[16] = {0, 0, 0, 0, 0, 0, 0xa7, 0x38, 0, 1, 0, 1, 0, 0, 0, 0};
    check("create", (const uint8_t *)scrap, created, 16);
    if (cs_startup_scrap_state(scrap) != 1) { ++failures; fprintf(stderr, "created state is not positive\n"); }
    scrap[0] = 0x12; scrap[3] = 0x34; scrap[12] = 0xde;       /* data in the scrap, and a name pointer */
    cs_startup_scrap_empty(scrap);
    static const uint8_t emptied[16] = {0, 0, 0, 0, 0, 0, 0xa7, 0x38, 0, 2, 0, 1, 0xde, 0, 0, 0};
    check("empty", (const uint8_t *)scrap, emptied, 16);
    scrap[8] = 0xff; scrap[9] = 0xff;                           /* ScrapCount wraps like the word it is */
    cs_startup_scrap_empty(scrap);
    if (scrap[8] || scrap[9]) { ++failures; fprintf(stderr, "count did not wrap\n"); }
    scrap[10] = 0; scrap[11] = 0;                               /* on disk */
    if (cs_startup_scrap_state(scrap) != 0) { ++failures; fprintf(stderr, "state zero not reported\n"); }
    scrap[10] = 0x7f; scrap[11] = 0xff;
    if (cs_startup_scrap_state(scrap) != 0x7fff) { ++failures; fprintf(stderr, "largest positive state\n"); }
    scrap[10] = 0x80; scrap[11] = 0;
    if (cs_startup_scrap_state(scrap) != INT16_MIN) { ++failures; fprintf(stderr, "most negative state\n"); }
    for (unsigned i = 0; i < 16; ++i)
        if (area[i] != 0xa5 || area[32 + i] != 0xa5) { ++failures; fprintf(stderr, "guard byte %u changed\n", i); }
    if (failures) return 1;
    puts("startup-scrap: pass");
    return 0;
}
