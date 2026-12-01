/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#ifndef CLASSICK_SYSTEM1_STARTUP_RESOURCE_MAP_H
#define CLASSICK_SYSTEM1_STARTUP_RESOURCE_MAP_H
#include "startup-open.h"
#include "startup-heap.h"

enum {
    CS_RM_TOP_MAP = 0xa50, CS_RM_SYS_HANDLE = 0xa54, CS_RM_SYS_REF = 0xa58,
    CS_RM_CURRENT_REF = 0xa5a, CS_RM_LOAD = 0xa5e, CS_RM_ERROR = 0xa60
};

typedef struct {
    uint32_t file_id, fork_length;
    uint32_t data_offset, data_length, map_offset, map_length;
} cs_startup_resource_map;

/* Read a version-zero regular file's raw resource map. name points to the
 * characters following the Pascal length byte. The mounted medium and all
 * native objects must be truthful, stable, disjoint, and segment-local for
 * the duration of the call. Both capacities are at most CS_BLOCK_NATIVE_LIMIT.
 * On success, map contains exactly map_length raw bytes; no resource data or
 * in-memory links are installed. Failure preserves map and out. Work, staging
 * and provider state can change. UNAVAILABLE includes unresolved collation.
 * Entries with other versions are skipped. An optional free slot, disjoint
 * from all other arguments, binds the same fork only when the map is ready. */
cs_mfsv_result cs_startup_resource_map_read(const cs_mfsv_volume *volume,
    cs_mfsv_workspace *work, const uint8_t *name, size_t name_length,
    uint8_t *map, size_t map_capacity, uint8_t *staging, size_t staging_capacity,
    cs_startup_resource_map *out);
cs_mfsv_result cs_startup_resource_map_open(const cs_mfsv_volume *volume,
    cs_mfsv_workspace *work, const uint8_t *name, size_t name_length,
    uint8_t *map, size_t map_capacity, uint8_t *staging, size_t staging_capacity,
    cs_startup_resource_map *out, cs_startup_fork_slot *slot);

/* Same operation with caller-owned directory scratch. The candidate entry may
 * belong to a disposable slot when a port must preflight guest publication. */
cs_mfsv_result cs_startup_resource_map_open_entry(const cs_mfsv_volume *volume,
    cs_mfsv_workspace *work, const uint8_t *name, size_t name_length,
    uint8_t *map, size_t map_capacity, uint8_t *staging, size_t staging_capacity,
    cs_startup_resource_map *out, cs_startup_fork_slot *slot, cs_mfs_entry *entry);

/* Validate and convert a first raw map in private working storage. On success
 * the candidate system heap reserves one master pointer and the map immediately
 * following it. The port preflights all guest spans before publishing either. */
cs_mfsv_result cs_startup_map_plan(cs_startup_heap *heap, const cs_startup_resource_map *info,
    uint16_t reference, uint8_t *map, size_t capacity, uint32_t *handle);
#endif
