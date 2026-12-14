/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#ifndef CLASSICK_SYSTEM1_STARTUP_ZONE_H
#define CLASSICK_SYSTEM1_STARTUP_ZONE_H
#include "startup-heap.h"

/* SPEC-0176. The two startup zones each begin with a published Memory Manager zone record (Inside Macintosh: Memory,
 * "Heap Zones"): 54 bytes inside the $80-byte reserved band at the zone's first address, so no allocation address
 * moves. Only bkLim (offset 0, the byte after the zone's usable space) and moreMast (offset 20, the number of master
 * pointers one MoreMasters call allocates: 32 in the system zone, 64 in the application zone) carry values; every other
 * field is zero and is not maintained. A port passes the guest addresses of the two bands. */
#define CS_STARTUP_ZONE_RECORD_BYTES 54u
#define CS_STARTUP_ZONE_MORE_MASTERS 20u
void cs_startup_zone_records(volatile uint8_t *system_band, volatile uint8_t *application_band);

#endif
