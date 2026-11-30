/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#ifndef CLASSICK_SYSTEM1_STARTUP_RESOURCE_MAP_H
#define CLASSICK_SYSTEM1_STARTUP_RESOURCE_MAP_H
#include "startup-open.h"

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
#endif
