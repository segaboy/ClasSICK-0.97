/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#ifndef CLASSICK_SYSTEM1_STARTUP_GET_RESOURCE_H
#define CLASSICK_SYSTEM1_STARTUP_GET_RESOURCE_H
#include "startup-resource-map.h"

/* GetResource ($A9A0) for the paired startup profile. This core never touches
 * guest memory and holds no target code: each target reads its Pascal frame and
 * low-memory globals, calls these functions, then publishes. Lookup runs on the
 * fork InitResources bound (SPEC-0116), so every type, ID, attribute and payload
 * byte comes from the mounted medium. InitResources already validated every
 * reference list, name offset, attribute and data offset of this map, so lookup
 * only re-reads the raw map once, bounds-checks the lists it walks and validates
 * the one payload it is asked for. Native memory does not grow with payload
 * size: one 128-byte chunk plus the caller's map and staging buffers. */

#define CS_STARTUP_GET_MASTER_BYTES 4u
#define CS_STARTUP_GET_CHUNK 128u
/* resNotFound, used for an absent type and an absent ID (decision D1). */
#define CS_STARTUP_GET_NOT_FOUND INT16_C(-192)
/* InitResources defers preload and indirect references; refuse them if seen here. */
#define CS_STARTUP_GET_UNSUPPORTED_ATTRIBUTES 0x84u

typedef enum {
    CS_GET_FOUND = 0,   /* *plan is filled */
    CS_GET_ABSENT = 1,  /* no such type or ID: ordinary NIL and resNotFound */
    CS_GET_STOP = 2     /* damaged, unavailable or unsupported: terminal, publish nothing */
} cs_get_outcome;

typedef struct {
    uint32_t record;    /* offset of the 12-byte reference record inside the resident map */
    uint32_t length;    /* payload bytes */
    uint32_t offset;    /* resource-fork offset of the first payload byte */
    uint16_t id;
    uint8_t attributes;
} cs_get_plan;

/* Persistent native state. It borrows the pointers passed to the last locate
 * call, so those objects must stay put. Call cs_startup_get_reset before first
 * use: the Mac buffers live in a section the reset code does not clear. */
typedef struct {
    const cs_mfsv_volume *volume;
    cs_mfsv_workspace *scratch;
    const cs_mfs_entry *entry;
    const uint8_t *map;         /* raw map copy, valid once ready */
    uint8_t *staging;
    size_t staging_capacity;
    uint32_t data_offset, data_length, map_length;
    uint16_t reference;
    uint8_t ready;
    uint8_t preload_ok;         /* the file's preload resources were loaded at open (a launched application's file) */
    uint8_t chunk[CS_STARTUP_GET_CHUNK];
} cs_startup_get_work;

void cs_startup_get_reset(cs_startup_get_work *work);

/* Find (type, id). `fork` is the slot InitResources filled; `volume` and `scratch`
 * are the mounted startup volume's. map/staging are caller-owned native buffers
 * that stay untouched between calls, because the first call caches the raw map
 * in `map` and later calls only search it. Disk reads happen here and never
 * touch guest memory. Only CS_GET_FOUND writes *plan. */
cs_get_outcome cs_startup_get_locate(cs_startup_get_work *work, const cs_mfsv_volume *volume,
    cs_mfsv_workspace *scratch, const cs_startup_fork_slot *fork, uint8_t *map, size_t map_capacity,
    uint8_t *staging, size_t staging_capacity, uint32_t type, int16_t id, cs_get_plan *plan);

/* Delivers payload bytes in order; offset counts from the payload start. A sink
 * must not fail. A NULL sink only proves that every chunk is readable. */
typedef void (*cs_get_sink)(uint32_t base, uint32_t offset, const uint8_t *bytes, unsigned count);
int cs_startup_get_stream(cs_startup_get_work *work, const cs_get_plan *plan,
    cs_get_sink sink, uint32_t base);

/* The sysHeap attribute selects the system zone, otherwise the current zone (D2). */
uint32_t cs_startup_get_zone(uint8_t attributes, uint32_t current);
/* Bytes reserved for one resource: master pointer plus payload (2-byte minimum), even. */
uint32_t cs_startup_get_extent(uint32_t length);
/* Plan the block on a candidate heap. Returns 0 for an invalid heap
 * configuration; otherwise reply holds NO_ERROR or memFullErr and the
 * candidate advances only on success. */
int cs_startup_get_allocate(cs_startup_heap *candidate, uint32_t zone, uint32_t limit,
    uint32_t length, cs_mm_reply *reply);
/* True for an even block lying wholly inside allocated heap, extent(length) bytes long. */
int cs_startup_get_resident(const cs_startup_heap *heap, uint32_t handle, uint32_t length);

/* ReleaseResource ($A9A3, SPEC-0164). Visit every reference record of the cached map in file order; `record`
 * is the record's offset inside the map, as in cs_get_plan. visit returns nonzero to stop the walk. Returns
 * CS_GET_FOUND when a visit stopped it, CS_GET_ABSENT when none did, and CS_GET_STOP when no map has been cached
 * (no GetResource has run) or its lists are damaged. Nothing is read from the medium. */
typedef int (*cs_get_visit)(void *context, uint32_t record);
cs_get_outcome cs_startup_get_find_record(const cs_startup_get_work *work, cs_get_visit visit, void *context);
/* True for an even four-byte handle block lying wholly inside allocated heap. */
int cs_startup_get_handle_inside(const cs_startup_heap *heap, uint32_t handle);
#endif
