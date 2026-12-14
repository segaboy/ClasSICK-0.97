/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#include "startup-heap.h"

void cs_startup_heap_init(cs_startup_heap *heap)
{
    heap->system_next = CS_STARTUP_SYS_ZONE + CS_MM_CELL_BYTES;
    heap->application_next = CS_STARTUP_APP_ZONE + CS_MM_CELL_BYTES;
}

/* Validate the configuration and select the zone a request names: the system zone for the SYS flag or when it is
 * current, the application zone (bounded by ApplLimit) otherwise. Returns 0 on any invalid input. */
static int zone(const cs_startup_heap *heap, uint32_t current, uint32_t limit, uint16_t word,
    int *system, uint32_t *end)
{
    if (heap == NULL ||
        (current != CS_STARTUP_SYS_ZONE && current != CS_STARTUP_APP_ZONE) ||
        ((limit | heap->application_next | heap->system_next) & 1u) != 0 ||
        limit < CS_STARTUP_APP_ZONE + CS_MM_CELL_BYTES || limit > CS_STARTUP_HEAP_END ||
        heap->application_next < CS_STARTUP_APP_ZONE + CS_MM_CELL_BYTES ||
        heap->application_next > CS_STARTUP_HEAP_END ||
        heap->system_next < CS_STARTUP_SYS_ZONE + CS_MM_CELL_BYTES ||
        heap->system_next > CS_STARTUP_SYS_LIMIT)
        return 0;
    *system = (word & 0x0400u) != 0 || current == CS_STARTUP_SYS_ZONE;
    *end = *system ? CS_STARTUP_SYS_LIMIT : limit;
    return 1;
}

int cs_startup_new_ptr(cs_startup_heap *next, uint32_t current, uint32_t limit,
    uint16_t word, uint32_t size, cs_mm_reply *reply)
{
    int system;
    if (reply == NULL || (word & 0xf9ffu) != 0xa11eu || !zone(next, current, limit, word, &system, &limit))
        return 0;

    uint32_t *cursor = system ? &next->system_next : &next->application_next;
    /* Compare before rounding: negative, overflowing, and over-capacity sizes
     * all return memFullErr without wrapping or disturbing a prior allocation. */
    reply->moved = 0;
    reply->value = 0;
    reply->code = CS_MM_FULL;
    if (*cursor >= limit || size > limit - *cursor)
        return 1;
    uint32_t extent = size == 0 ? 2u : (size + 1u) & ~UINT32_C(1);
    reply->value = *cursor;
    reply->code = CS_MM_NO_ERROR;
    *cursor += extent;
    return 1;
}

int cs_startup_new_handle(cs_startup_heap *next, uint32_t current, uint32_t limit,
    uint16_t word, uint32_t size, cs_mm_reply *reply)
{
    if ((word & 0xf9ffu) != 0xa122u) return 0;
    /* No heap holds a size above its end: UINT32_MAX gets the same memFullErr as any
     * oversized or negative request, without the master pointer's four bytes wrapping. */
    uint32_t total = size > CS_STARTUP_HEAP_END ? UINT32_MAX
                   : CS_STARTUP_HANDLE_MASTER_BYTES + (size == 0 ? 2u : size);
    return cs_startup_new_ptr(next, current, limit, (uint16_t)(0xa11eu | (word & 0x0600u)), total, reply);
}

int cs_startup_compact_mem(const cs_startup_heap *heap, uint32_t current, uint32_t limit,
    uint16_t word, uint32_t *largest)
{
    int system;
    uint32_t end;
    if (largest == NULL || (word != 0xa04cu && word != 0xa44cu) || !zone(heap, current, limit, word, &system, &end))
        return 0;
    const uint32_t cursor = system ? heap->system_next : heap->application_next;
    /* A request of at most the remaining capacity succeeds (cs_startup_new_ptr), so that is the largest block. */
    *largest = cursor < end ? end - cursor : 0;
    return 1;
}

void cs_startup_init_appl_zone(cs_startup_heap *heap)
{
    heap->application_next = CS_STARTUP_APP_ZONE + CS_MM_CELL_BYTES;
}
