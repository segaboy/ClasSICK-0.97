/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#include "startup-resource-map.h"

static uint32_t read_long(const uint8_t *p)
{
    return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];
}

static int overlaps(const void *a,size_t a_bytes,const void *b,size_t b_bytes)
{
    uintptr_t first=(uintptr_t)a,second=(uintptr_t)b;
    return first<=second ? second-first<a_bytes : first-second<b_bytes;
}

static int in_fork(uint32_t at,uint32_t length,uint32_t limit)
{
    return at<=limit && length<=limit-at;
}

cs_mfsv_result cs_startup_resource_map_open_entry(const cs_mfsv_volume *volume,
    cs_mfsv_workspace *work,const uint8_t *name,size_t name_length,
    uint8_t *map,size_t map_capacity,uint8_t *staging,size_t staging_capacity,
    cs_startup_resource_map *out, cs_startup_fork_slot *slot, cs_mfs_entry *entry)
{
    uint8_t header[16];
    cs_startup_resource_map candidate;
    if(!volume || !work || !name || !map || !staging || !out || !entry)return CS_MFSV_ARGUMENT;
    if(map_capacity<30 || staging_capacity<30 || map_capacity>CS_BLOCK_NATIVE_LIMIT ||
       staging_capacity>CS_BLOCK_NATIVE_LIMIT)return CS_MFSV_CAPACITY;
    if(overlaps(map,map_capacity,staging,staging_capacity) ||
       overlaps(map,map_capacity,out,sizeof *out) || overlaps(staging,staging_capacity,out,sizeof *out) ||
       overlaps(map,map_capacity,work,sizeof *work) || overlaps(staging,staging_capacity,work,sizeof *work) ||
       overlaps(out,sizeof *out,work,sizeof *work))return CS_MFSV_ARGUMENT;
    if(slot && (slot->reference || overlaps(slot,sizeof *slot,map,map_capacity) ||
       overlaps(slot,sizeof *slot,staging,staging_capacity) || overlaps(slot,sizeof *slot,out,sizeof *out) ||
       overlaps(slot,sizeof *slot,work,sizeof *work)))return CS_MFSV_ARGUMENT;
    cs_mfsv_result result=cs_startup_find_resource_fork(volume,work,name,name_length,entry);
    if(result!=CS_MFSV_OK)return result;
    if(entry->resource_logical<sizeof header)return CS_MFSV_FORMAT;

    /* fork_read validates the entire allocation chain before any sector I/O. */
    result=cs_mfsv_fork_read(volume,work,entry,CS_MFSV_RESOURCE,0,sizeof header,
        header,sizeof header,staging,staging_capacity);
    if(result!=CS_MFSV_OK)return result;
    candidate.file_id=entry->file_id;
    candidate.fork_length=entry->resource_logical;
    candidate.data_offset=read_long(header);
    candidate.map_offset=read_long(header+4);
    candidate.data_length=read_long(header+8);
    candidate.map_length=read_long(header+12);

    /* SPEC-0024 outer regions are half open. An empty data region can
     * start anywhere in bounds, including map or header coordinates. */
    if(!in_fork(candidate.data_offset,candidate.data_length,candidate.fork_length) ||
       !in_fork(candidate.map_offset,candidate.map_length,candidate.fork_length) ||
       candidate.map_length<30 || candidate.map_offset<sizeof header)return CS_MFSV_FORMAT;
    if(candidate.data_length && (candidate.data_offset<sizeof header ||
       (candidate.data_offset<candidate.map_offset+candidate.map_length &&
        candidate.map_offset<candidate.data_offset+candidate.data_length)))return CS_MFSV_FORMAT;
    if(candidate.map_length>map_capacity || candidate.map_length>staging_capacity)return CS_MFSV_CAPACITY;
    result=cs_mfsv_fork_read(volume,work,entry,CS_MFSV_RESOURCE,candidate.map_offset,
        (size_t)candidate.map_length,map,map_capacity,staging,staging_capacity);
    if(result==CS_MFSV_OK) {
        *out=candidate;
        if(slot)cs_startup_bind_resource_fork(slot,entry);
    }
    return result;
}

cs_mfsv_result cs_startup_resource_map_open(const cs_mfsv_volume *volume,
    cs_mfsv_workspace *work,const uint8_t *name,size_t name_length,
    uint8_t *map,size_t map_capacity,uint8_t *staging,size_t staging_capacity,
    cs_startup_resource_map *out, cs_startup_fork_slot *slot)
{
    cs_mfs_entry entry;
    return cs_startup_resource_map_open_entry(volume,work,name,name_length,map,map_capacity,
                                              staging,staging_capacity,out,slot,&entry);
}

cs_mfsv_result cs_startup_resource_map_read(const cs_mfsv_volume *volume,
    cs_mfsv_workspace *work,const uint8_t *name,size_t name_length,
    uint8_t *map,size_t map_capacity,uint8_t *staging,size_t staging_capacity,
    cs_startup_resource_map *out)
{
    return cs_startup_resource_map_open(volume, work, name, name_length, map, map_capacity,
                                        staging, staging_capacity, out, NULL);
}
