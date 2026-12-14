/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#include "startup-resource-map.h"

static uint16_t word(const uint8_t *p)
{
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static size_t list_count(const uint8_t *p)
{
    uint16_t last = word(p);
    return last == UINT16_MAX ? 0 : (size_t)last + 1u;
}

static void put_long(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)(value >> 24);
    p[1] = (uint8_t)(value >> 16);
    p[2] = (uint8_t)(value >> 8);
    p[3] = (uint8_t)value;
}

/* All reference lists are between the type directory and the name list.
 * Check before adding or multiplying so these checks hold for 16-bit size_t. */
static cs_mfsv_result validate_lists(const uint8_t *map, size_t length, uint32_t data_bytes, unsigned refused)
{
    size_t types = word(map + 24), names = word(map + 26);
    if (types < 28 || names > length || types > names || names - types < 2)
        return CS_MFSV_FORMAT;
    size_t count = list_count(map + types);
    if (count > (names - types - 2u) / 8u) return CS_MFSV_FORMAT;
    size_t previous = 2u + 8u * count;
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *type = map + types + 2u + 8u * i;
        size_t entries = list_count(type + 4), start = word(type + 6);
        if (start < previous || start > names - types || entries > CS_BLOCK_NATIVE_LIMIT / 12u ||
            entries * 12u > names - types - start) return CS_MFSV_FORMAT;
        previous = start + entries * 12u;
        for (size_t j = 0; j < entries; ++j) {
            const uint8_t *r = map + types + start + j * 12u;
            size_t name = word(r + 2);
            if (name != UINT16_MAX && (name >= length - names ||
                map[names + name] > length - names - name - 1u)) return CS_MFSV_FORMAT;
            /* These cases require creating resource handles or resolving a
             * reference to another file before this startup call can return. */
            if (r[4] & refused) return CS_MFSV_UNAVAILABLE;
            uint32_t offset = ((uint32_t)r[5] << 16) | ((uint32_t)r[6] << 8) | r[7];
            if (offset > data_bytes || data_bytes - offset < 4u) return CS_MFSV_FORMAT;
        }
    }
    return CS_MFSV_OK;
}

cs_mfsv_result cs_startup_map_plan_flags(cs_startup_heap *heap, const cs_startup_resource_map *info,
    uint16_t reference, uint8_t *map, size_t capacity, uint32_t *handle, unsigned flags)
{
    if (!heap || !info || !map || !handle || !reference || reference > INT16_MAX)
        return CS_MFSV_ARGUMENT;
    if (info->map_length > capacity || capacity > CS_BLOCK_NATIVE_LIMIT) return CS_MFSV_CAPACITY;
    if (info->map_length < 30) return CS_MFSV_FORMAT;
    cs_mfsv_result status = validate_lists(map, (size_t)info->map_length, info->data_length,
        (flags & CS_MAP_PLAN_PRELOAD) ? 0x80u : (0x80u | 0x04u));
    if (status != CS_MFSV_OK) return status;

    cs_mm_reply allocation;
    if (!cs_startup_new_ptr(heap, CS_STARTUP_SYS_ZONE, CS_STARTUP_HEAP_END, 0xa51e,
                            info->map_length + 4u, &allocation)) return CS_MFSV_ARGUMENT;
    if (allocation.code) return CS_MFSV_CAPACITY;

    size_t types = word(map + 24), count = list_count(map + types);
    for (size_t i = 0; i < count; ++i) {
        uint8_t *type = map + types + 2u + i * 8u;
        size_t entries = list_count(type + 4);
        uint8_t *first = map + types + word(type + 6);
        for (size_t j = 0; j < entries; ++j) put_long(first + j * 12u + 8u, 0);
    }
    put_long(map, info->data_offset);
    put_long(map + 4, info->map_offset);
    put_long(map + 8, info->data_length);
    put_long(map + 12, info->map_length);
    put_long(map + 16, 0);
    map[20] = (uint8_t)(reference >> 8);
    map[21] = (uint8_t)reference;
    map[23] |= 0x80u; /* mapReadOnly */
    *handle = allocation.value;
    return CS_MFSV_OK;
}

cs_mfsv_result cs_startup_map_plan(cs_startup_heap *heap, const cs_startup_resource_map *info,
    uint16_t reference, uint8_t *map, size_t capacity, uint32_t *handle)
{
    return cs_startup_map_plan_flags(heap, info, reference, map, capacity, handle, 0);
}
