/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#include "startup-zone.h"

/* SPEC-0176: the published zone records of the two startup zones. */
static void zone_record(volatile uint8_t *zone, uint32_t limit, uint16_t more_masters)
{
    for (unsigned i = 0; i < CS_STARTUP_ZONE_RECORD_BYTES; ++i)
        zone[i] = 0;
    zone[0] = (uint8_t)(limit >> 24); /* bkLim */
    zone[1] = (uint8_t)(limit >> 16);
    zone[2] = (uint8_t)(limit >> 8);
    zone[3] = (uint8_t)limit;
    zone[CS_STARTUP_ZONE_MORE_MASTERS] = (uint8_t)(more_masters >> 8); /* moreMast */
    zone[CS_STARTUP_ZONE_MORE_MASTERS + 1u] = (uint8_t)more_masters;
}

void cs_startup_zone_records(volatile uint8_t *system_band, volatile uint8_t *application_band)
{
    zone_record(system_band, CS_STARTUP_SYS_LIMIT, 32u);
    zone_record(application_band, CS_STARTUP_HEAP_END, 64u);
}
