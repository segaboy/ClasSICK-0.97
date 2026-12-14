/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#include "startup-get-resource.h"

#define CS_GET_SYSTEM_HEAP_ATTRIBUTE 0x40u
#define CS_GET_HEADER_BYTES 16u

static uint32_t payload_bytes(uint32_t length)
{
    return length ? length : 2u;
}

static uint16_t be16(const uint8_t *p)
{
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static uint32_t be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static uint32_t list_count(const uint8_t *p)
{
    uint16_t last = be16(p);
    return last == UINT16_MAX ? 0u : (uint32_t)last + 1u;
}

static int in_fork(uint32_t at, uint32_t bytes, uint32_t limit)
{
    return at <= limit && bytes <= limit - at;
}

void cs_startup_get_reset(cs_startup_get_work *work)
{
    uint8_t *bytes = (uint8_t *)work;
    for (size_t i = 0; i < sizeof *work; ++i) bytes[i] = 0;
}

static cs_mfsv_result fork_read(const cs_startup_get_work *work, uint32_t at, size_t count, uint8_t *out,
    size_t capacity)
{
    return cs_mfsv_fork_read(work->volume, work->scratch, work->entry, CS_MFSV_RESOURCE, at, count, out,
                             capacity, work->staging, work->staging_capacity);
}

/* One read of the header and one of the raw map, with the same bounds InitResources applied. */
static int load_map(cs_startup_get_work *work, uint8_t *map, size_t map_capacity)
{
    uint8_t header[CS_GET_HEADER_BYTES];
    uint32_t fork = work->entry->resource_logical, data_offset, data_length, map_offset, map_length;
    if (fork < CS_GET_HEADER_BYTES || fork_read(work, 0, sizeof header, header, sizeof header) != CS_MFSV_OK)
        return 0;
    data_offset = be32(header);
    map_offset = be32(header + 4);
    data_length = be32(header + 8);
    map_length = be32(header + 12);
    if (!in_fork(data_offset, data_length, fork) || !in_fork(map_offset, map_length, fork) ||
        map_length < 30u || map_offset < CS_GET_HEADER_BYTES || map_length > map_capacity ||
        map_length > CS_BLOCK_NATIVE_LIMIT)
        return 0;
    if (data_length && (data_offset < CS_GET_HEADER_BYTES ||
        (data_offset < map_offset + map_length && map_offset < data_offset + data_length)))
        return 0;
    if (fork_read(work, map_offset, (size_t)map_length, map, map_capacity) != CS_MFSV_OK) return 0;
    work->data_offset = data_offset;
    work->data_length = data_length;
    work->map_length = map_length;
    work->map = map;
    return 1;
}

/* Walk only the lists the lookup touches; every offset is checked before it is used. Counts are at
 * most 65536, so the products below fit in 32 bits. Neither target links a runtime library: the 68000 ROM
 * has no libgcc and the 286 payload has no 32-bit multiply helper, so the fixed strides are built from
 * shifts and there is no division at all. */
#define TIMES8(v) ((uint32_t)(v) << 3)
#define TIMES12(v) (((uint32_t)(v) << 3) + ((uint32_t)(v) << 2))

static cs_get_outcome search(const cs_startup_get_work *work, uint32_t type, int16_t id, uint32_t *record)
{
    const uint8_t *map = work->map;
    uint32_t length = work->map_length, types = be16(map + 24), names = be16(map + 26), count;
    if (types < 28u || names > length || types > names || names - types < 2u) return CS_GET_STOP;
    count = list_count(map + types);
    if (TIMES8(count) > names - types - 2u) return CS_GET_STOP;
    for (uint32_t i = 0; i < count; ++i) {
        const uint8_t *entry = map + types + 2u + TIMES8(i);
        uint32_t entries, start;
        if (be32(entry) != type) continue;
        entries = list_count(entry + 4);
        start = be16(entry + 6);
        if (start > names - types || TIMES12(entries) > names - types - start) return CS_GET_STOP;
        for (uint32_t j = 0; j < entries; ++j) {
            uint32_t at = types + start + TIMES12(j);
            if ((int16_t)be16(map + at) == id) {
                *record = at;
                return CS_GET_FOUND;
            }
        }
    }
    return CS_GET_ABSENT;
}

cs_get_outcome cs_startup_get_locate(cs_startup_get_work *work, const cs_mfsv_volume *volume,
    cs_mfsv_workspace *scratch, const cs_startup_fork_slot *fork, uint8_t *map, size_t map_capacity,
    uint8_t *staging, size_t staging_capacity, uint32_t type, int16_t id, cs_get_plan *plan)
{
    uint8_t prefix[4];
    uint32_t record, offset, length;
    cs_get_outcome found;
    if (!work || !volume || !scratch || !fork || !map || !staging || !plan || !fork->reference) return CS_GET_STOP;
    if (work->ready && (work->reference != fork->reference || work->map != map)) return CS_GET_STOP;
    work->volume = volume;
    work->scratch = scratch;
    work->entry = &fork->entry;
    work->staging = staging;
    work->staging_capacity = staging_capacity;
    if (!work->ready) {
        if (!load_map(work, map, map_capacity)) return CS_GET_STOP;
        work->reference = fork->reference;
        work->ready = 1;
    }
    found = search(work, type, id, &record);
    if (found != CS_GET_FOUND) return found;
    {
        const uint8_t *entry = work->map + record;
        if ((entry[4] & (work->preload_ok ? 0x80u : CS_STARTUP_GET_UNSUPPORTED_ATTRIBUTES)) != 0) return CS_GET_STOP;
        offset = ((uint32_t)entry[5] << 16) | ((uint32_t)entry[6] << 8) | entry[7];
        if (offset > work->data_length || work->data_length - offset < sizeof prefix) return CS_GET_STOP;
        plan->attributes = entry[4];
    }
    offset += work->data_offset;
    if (fork_read(work, offset, sizeof prefix, prefix, sizeof prefix) != CS_MFSV_OK) return CS_GET_STOP;
    length = be32(prefix);
    if (length > work->data_length - (offset - work->data_offset) - sizeof prefix) return CS_GET_STOP;
    plan->record = record;
    plan->length = length;
    plan->offset = offset + (uint32_t)sizeof prefix;
    plan->id = (uint16_t)id;
    return CS_GET_FOUND;
}

int cs_startup_get_stream(cs_startup_get_work *work, const cs_get_plan *plan,
    cs_get_sink sink, uint32_t base)
{
    uint32_t done = 0;
    if (!work || !plan || !work->ready) return 0;
    while (done < plan->length) {
        uint32_t left = plan->length - done;
        unsigned count = left > CS_STARTUP_GET_CHUNK ? CS_STARTUP_GET_CHUNK : (unsigned)left;
        if (fork_read(work, plan->offset + done, count, work->chunk, sizeof work->chunk) != CS_MFSV_OK) return 0;
        if (sink) sink(base, done, work->chunk, count);
        done += count;
    }
    return 1;
}

uint32_t cs_startup_get_zone(uint8_t attributes, uint32_t current)
{
    return (attributes & CS_GET_SYSTEM_HEAP_ATTRIBUTE) ? CS_STARTUP_SYS_ZONE : current;
}

uint32_t cs_startup_get_extent(uint32_t length)
{
    /* Callers refuse lengths above the heap first, so this cannot wrap. */
    return (CS_STARTUP_GET_MASTER_BYTES + payload_bytes(length) + 1u) & ~UINT32_C(1);
}

int cs_startup_get_allocate(cs_startup_heap *candidate, uint32_t zone, uint32_t limit,
    uint32_t length, cs_mm_reply *reply)
{
    /* No heap holds a length above its end. Passing UINT32_MAX gets the same
     * validation and memFullErr as any oversized request, without 4 + length wrapping. */
    uint32_t size = length > CS_STARTUP_HEAP_END ? UINT32_MAX
                  : CS_STARTUP_GET_MASTER_BYTES + payload_bytes(length);
    return cs_startup_new_ptr(candidate, zone, limit, 0xa11eu, size, reply);
}

cs_get_outcome cs_startup_get_find_record(const cs_startup_get_work *work, cs_get_visit visit, void *context)
{
    if (!work || !work->ready || !visit) return CS_GET_STOP;
    {
        const uint8_t *map = work->map;
        uint32_t length = work->map_length, types = be16(map + 24), names = be16(map + 26), count;
        if (types < 28u || names > length || types > names || names - types < 2u) return CS_GET_STOP;
        count = list_count(map + types);
        if (TIMES8(count) > names - types - 2u) return CS_GET_STOP;
        for (uint32_t i = 0; i < count; ++i) {
            const uint8_t *entry = map + types + 2u + TIMES8(i);
            uint32_t entries = list_count(entry + 4), start = be16(entry + 6);
            if (start > names - types || TIMES12(entries) > names - types - start) return CS_GET_STOP;
            for (uint32_t j = 0; j < entries; ++j)
                if (visit(context, types + start + TIMES12(j))) return CS_GET_FOUND;
        }
    }
    return CS_GET_ABSENT;
}

int cs_startup_get_handle_inside(const cs_startup_heap *heap, uint32_t handle)
{
    if (!heap || (handle & 1u)) return 0;
    if (handle >= CS_STARTUP_SYS_ZONE + CS_MM_CELL_BYTES && handle <= heap->system_next &&
        CS_STARTUP_GET_MASTER_BYTES <= heap->system_next - handle) return 1;
    return handle >= CS_STARTUP_APP_ZONE + CS_MM_CELL_BYTES && handle <= heap->application_next &&
        CS_STARTUP_GET_MASTER_BYTES <= heap->application_next - handle;
}

int cs_startup_get_resident(const cs_startup_heap *heap, uint32_t handle, uint32_t length)
{
    uint32_t extent;
    if (!heap || (handle & 1u) || length > CS_STARTUP_HEAP_END) return 0;
    extent = cs_startup_get_extent(length);
    if (handle >= CS_STARTUP_SYS_ZONE + CS_MM_CELL_BYTES && handle <= heap->system_next &&
        extent <= heap->system_next - handle) return 1;
    return handle >= CS_STARTUP_APP_ZONE + CS_MM_CELL_BYTES && handle <= heap->application_next &&
        extent <= heap->application_next - handle;
}
