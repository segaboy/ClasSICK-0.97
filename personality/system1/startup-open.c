/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#include "startup-open.h"
#include "startup-mount.h"

static uint8_t fold_ascii(uint8_t byte)
{
    return byte >= 'A' && byte <= 'Z' ? (uint8_t)(byte + ('a' - 'A')) : byte;
}

/* A potentially matching extended character requires Macintosh collation.
 * An exact ASCII hit and an undecidable name both defer this startup call. */
int cs_startup_possible_name(const uint8_t *wanted,const uint8_t *candidate,size_t length)
{
    for(size_t i=0;i<length;++i)
        if(candidate[i]<0x80 && fold_ascii(wanted[i])!=fold_ascii(candidate[i]))return 0;
    return 1;
}

int32_t cs_startup_file_name_status(const uint8_t *name,size_t length,uint8_t version)
{
    if (!length) return -37; /* bdNamErr */
    if (!name || length > 255) return CS_STARTUP_OPEN_DEFER;
    if (name[0] == '.' || version != 0) return CS_STARTUP_OPEN_DEFER;
    for (unsigned i = 0; i < length; ++i) {
        if (name[i] == ':' || name[i] >= 0x80) return CS_STARTUP_OPEN_DEFER;
        if (name[i] < 0x20 || name[i] == 0x7f) return -37;
    }
    return 0;
}

int32_t cs_startup_open_lookup(const cs_mfsv_volume *volume, cs_mfsv_workspace *scratch,
    const uint8_t *name, unsigned length, int16_t vref, uint8_t version, uint8_t permission)
{
    if(!scratch && length)return CS_STARTUP_OPEN_DEFER;
    int32_t name_status=cs_startup_file_name_status(name,length,version);
    if(name_status)return name_status;
    if (!volume || (vref != 0 && vref != 1 && vref != CS_STARTUP_VOLUME_REF))
        return -35; /* nsvErr */
    if (permission > 3) return -50; /* paramErr */

    cs_mfsv_result result=cs_mfsv_find_matching(volume,scratch,name,length,cs_startup_possible_name,NULL);
    if(result==CS_MFSV_OK)return CS_STARTUP_OPEN_DEFER;
    if(result==CS_MFSV_NOT_FOUND)return -43; /* fnfErr */
    if(result==CS_MFSV_FORMAT || result==CS_MFSV_CHAIN)return -60; /* badMDBErr */
    return -36; /* ioErr */
}

cs_mfsv_result cs_startup_find_resource_fork(const cs_mfsv_volume *volume,
    cs_mfsv_workspace *scratch, const uint8_t *name, size_t length, cs_mfs_entry *out)
{
    if (!out) return CS_MFSV_ARGUMENT;
    if (cs_startup_file_name_status(name, length, 0)) return CS_MFSV_UNAVAILABLE;
    cs_mfsv_result result = cs_mfsv_find_version(volume, scratch, name, length, 0,
                                                  cs_startup_possible_name, out);
    if (result != CS_MFSV_OK) return result;
    for (size_t i = 0; i < out->name_length; ++i)
        if (out->name[i] >= 0x80) return CS_MFSV_UNAVAILABLE;
    return CS_MFSV_OK;
}

void cs_startup_bind_resource_fork(cs_startup_fork_slot *slot, const cs_mfs_entry *entry)
{
    /* The first FCB follows the two-byte table length. The startup profile
     * admits one live reference and never reassigns it while it is in use. */
    if (&slot->entry != entry) {
        for (size_t i = 0; i < sizeof *entry; ++i)
            ((uint8_t *)&slot->entry)[i] = ((const uint8_t *)entry)[i];
    }
    slot->reference = 2;
}

int32_t cs_startup_open_resource(cs_startup_fork_slot *slot, const cs_mfsv_volume *volume,
    cs_mfsv_workspace *scratch, const uint8_t *name, unsigned length,
    int16_t vref, uint8_t version, uint8_t permission, cs_mfs_entry *candidate)
{
    int32_t status = cs_startup_file_name_status(name, length, version);
    if (status) return status;
    if (!volume || (vref != 0 && vref != 1 && vref != CS_STARTUP_VOLUME_REF)) return -35;
    if (permission > 3) return -50;
    if (!slot || !scratch || !candidate || slot->reference || permission != 1) return CS_STARTUP_OPEN_DEFER;

    cs_mfsv_result result = cs_startup_find_resource_fork(volume, scratch, name, length, candidate);
    if (result == CS_MFSV_OK) result = cs_mfsv_fork_validate(volume, candidate, CS_MFSV_RESOURCE);
    if (result == CS_MFSV_NOT_FOUND) return -43;
    if (result == CS_MFSV_FORMAT || result == CS_MFSV_CHAIN) return -60;
    if (result == CS_MFSV_UNAVAILABLE || result == CS_MFSV_ARGUMENT) return CS_STARTUP_OPEN_DEFER;
    if (result != CS_MFSV_OK) return -36;
    cs_startup_bind_resource_fork(slot, candidate);
    return 0;
}

int32_t cs_startup_fork_eof(const cs_startup_fork_slot *slot, uint16_t reference, uint32_t *length)
{
    if (!slot || !length) return CS_STARTUP_OPEN_DEFER;
    if (!reference || reference != slot->reference) return -51; /* rfNumErr */
    *length = slot->entry.resource_logical;
    return 0;
}

int32_t cs_startup_open_data(cs_startup_data_fork *slot, const cs_mfsv_volume *volume,
    cs_mfsv_workspace *scratch, const uint8_t *name, unsigned length,
    int16_t vref, uint8_t version, uint8_t permission, int buffer_ok, cs_mfs_entry *candidate)
{
    int32_t status = cs_startup_open_lookup(volume, scratch, name, length, vref, version, permission);
    if (status != CS_STARTUP_OPEN_DEFER) return status;
    if (!slot || !candidate || slot->reference || permission != 1 || !buffer_ok)
        return CS_STARTUP_OPEN_DEFER;
    cs_mfsv_result result = cs_startup_find_resource_fork(volume, scratch, name, length, candidate);
    if (result == CS_MFSV_UNAVAILABLE || result == CS_MFSV_ARGUMENT) return CS_STARTUP_OPEN_DEFER;
    if (result == CS_MFSV_NOT_FOUND) return -43;
    if (result == CS_MFSV_FORMAT || result == CS_MFSV_CHAIN) return -60;
    if (result != CS_MFSV_OK) return -36;
    result = cs_mfsv_fork_validate(volume, candidate, CS_MFSV_DATA);
    if (result == CS_MFSV_FORMAT || result == CS_MFSV_CHAIN) return -60;
    if (result != CS_MFSV_OK) return -36;
    slot->file_id = candidate->file_id;
    slot->start = candidate->data_start;
    slot->logical = candidate->data_logical;
    slot->physical = candidate->data_physical;
    slot->reference = CS_STARTUP_DATA_REFERENCE;
    return 0;
}

int32_t cs_startup_close_check(const cs_startup_data_fork *slot, const cs_startup_fork_slot *resource,
    uint16_t reference)
{
    if (!slot || !resource) return CS_STARTUP_OPEN_DEFER;
    if (reference && reference == resource->reference) return CS_STARTUP_OPEN_DEFER;
    if (!reference || reference != slot->reference) return -51; /* rfNumErr */
    return 0;
}

int32_t cs_startup_close_data(cs_startup_data_fork *slot, const cs_startup_fork_slot *resource,
    uint16_t reference)
{
    int32_t status = cs_startup_close_check(slot, resource, reference);
    if (!status) slot->reference = 0;
    return status;
}

static void put_long(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t)(value >> 24); at[1] = (uint8_t)(value >> 16);
    at[2] = (uint8_t)(value >> 8); at[3] = (uint8_t)value;
}

static void put_word(uint8_t *at, uint16_t value)
{
    at[0] = (uint8_t)(value >> 8); at[1] = (uint8_t)value;
}

int32_t cs_startup_get_file_info(const cs_mfsv_volume *volume, cs_mfsv_workspace *scratch,
    const uint8_t *name, unsigned length, int16_t vref, uint8_t version, int16_t index,
    const cs_startup_fork_slot *resource, const cs_startup_data_fork *data, cs_mfs_entry *entry,
    uint8_t out[CS_STARTUP_FILE_INFO_BYTES])
{
    if (index > 0) return CS_STARTUP_OPEN_DEFER;
    int32_t status = cs_startup_file_name_status(name, length, version);
    if (status) return status;
    if (!volume || (vref != 0 && vref != 1 && vref != CS_STARTUP_VOLUME_REF)) return -35;
    if (!scratch || !resource || !data || !entry || !out) return CS_STARTUP_OPEN_DEFER;
    cs_mfsv_result result = cs_startup_find_resource_fork(volume, scratch, name, length, entry);
    if (result == CS_MFSV_NOT_FOUND) return -43;
    if (result == CS_MFSV_FORMAT || result == CS_MFSV_CHAIN) return -60;
    if (result == CS_MFSV_UNAVAILABLE || result == CS_MFSV_ARGUMENT) return CS_STARTUP_OPEN_DEFER;
    if (result != CS_MFSV_OK) return -36;
    if ((resource->reference && resource->entry.file_id == entry->file_id) ||
        (data->reference && data->file_id == entry->file_id))
        return CS_STARTUP_OPEN_DEFER;
    out[0] = (uint8_t)(entry->flags & 1u);   /* ioFlAttrib: the locked bit; no fork of this file is open */
    out[1] = 0;                              /* ioFlVersNum: unused, and the lookup matched version 0 */
    for (unsigned i = 0; i < 16; ++i) out[2 + i] = entry->finder[i];
    put_long(out + 18, entry->file_id);
    put_word(out + 22, entry->data_start);
    put_long(out + 24, entry->data_logical);
    put_long(out + 28, entry->data_physical);
    put_word(out + 32, entry->resource_start);
    put_long(out + 34, entry->resource_logical);
    put_long(out + 38, entry->resource_physical);
    put_long(out + 42, entry->created);
    put_long(out + 46, entry->modified);
    return 0;
}
