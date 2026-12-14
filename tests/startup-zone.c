/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
/* SPEC-0176: the two startup zones' published zone records. The expected bytes are written out by hand from the published
 * Zone layout (Inside Macintosh: Memory, "Heap Zones"), not computed by the code under test. */
#include "../personality/system1/startup-zone.h"
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(condition) do { if (!(condition)) { printf("FAIL line %d: %s\n", __LINE__, #condition); ++failures; } } while (0)

#define BAND 128u

/* bkLim, purgePtr, hFstFree, zcbFree, gzProc | moreMast, flags, cntRel, maxRel, cntNRel, maxNRel, cntEmpty, cntHandles |
 * minCBFree, purgeProc, sparePtr, allocPtr | heapData */
static const uint8_t system_record[54] = {
    0x00, 0x00, 0x76, 0x00, /* bkLim: the byte after the system zone's usable span (SPEC-0179), below the boot gap */
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, /* purgePtr, hFstFree, zcbFree, gzProc */
    0x00, 0x20, /* moreMast: 32 master pointers per MoreMasters call in the system zone */
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, /* flags .. cntHandles */
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, /* minCBFree, purgeProc, sparePtr, allocPtr */
    0, 0 /* heapData */
};
static const uint8_t application_record[54] = {
    0x00, 0x01, 0xa7, 0x00, /* bkLim: the screen's base, HeapEnd and the initial ApplLimit */
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0x00, 0x40, /* moreMast: 64 in the application zone */
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0
};

static void fill(uint8_t *band, uint8_t value)
{
    for (unsigned i = 0; i < BAND; ++i)
        band[i] = value;
}

static void check_band(const uint8_t *band, const uint8_t *record, uint8_t untouched, const char *label)
{
    int same = memcmp(band, record, 54) == 0, rest = 1;
    for (unsigned i = 54; i < BAND; ++i)
        rest &= band[i] == untouched;
    if (!same || !rest)
        printf("band %s: record %s, bytes 54-127 %s\n", label, same ? "ok" : "WRONG", rest ? "untouched" : "CHANGED");
    CHECK(same);
    CHECK(rest);
}

int main(void)
{
    static uint8_t system_band[BAND], application_band[BAND];
    CHECK(CS_STARTUP_ZONE_RECORD_BYTES == sizeof system_record && CS_STARTUP_ZONE_RECORD_BYTES == sizeof application_record);
    CHECK(CS_STARTUP_ZONE_MORE_MASTERS == 20u && system_record[20] == 0 && system_record[21] == 0x20);

    /* Whatever the bands held, the whole record is written and the rest of the reserved band is left alone. */
    static const uint8_t patterns[] = {0x00, 0xff, 0xa5, 0x5a};
    for (unsigned pattern = 0; pattern < sizeof patterns; ++pattern) {
        fill(system_band, patterns[pattern]);
        fill(application_band, (uint8_t)~patterns[pattern]);
        cs_startup_zone_records(system_band, application_band);
        check_band(system_band, system_record, patterns[pattern], "system");
        check_band(application_band, application_record, (uint8_t)~patterns[pattern], "application");
    }

    /* Calling it again over records a program has changed restores the published defaults (a new startup). */
    application_band[21] = 16;
    system_band[3] = 0x77;
    cs_startup_zone_records(system_band, application_band);
    CHECK(memcmp(system_band, system_record, 54) == 0 && memcmp(application_band, application_record, 54) == 0);

    /* The first argument is the system zone's band and the second the application zone's. */
    fill(system_band, 0);
    fill(application_band, 0);
    cs_startup_zone_records(application_band, system_band);
    CHECK(memcmp(application_band, system_record, 54) == 0 && memcmp(system_band, application_record, 54) == 0);

    if (failures) {
        printf("startup-zone: %d failure(s)\n", failures);
        return 1;
    }
    puts("startup-zone: all checks passed");
    return 0;
}
