/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#include "startup-mount.h"

int16_t cs_startup_mount_read(const cs_block_device *device, cs_mfsv_workspace *scratch,
    cs_mfsv_volume *volume, int16_t drive, uint32_t online_vcb)
{
    if (drive <= 0) return -50; /* paramErr */
    if (drive != 1) return -56; /* nsDrvErr */
    if (online_vcb) return -55; /* volOnLinErr */
    cs_mfsv_result result = cs_mfsv_mount(device, scratch, volume);
    if (result == CS_MFSV_OK) return 0;
    if (result == CS_MFSV_FORMAT && device != NULL && device->blocks >= 4 &&
        (scratch->data[0] != 0xd2 || scratch->data[1] != 0xd7))
        return -57; /* noMacDskErr */
    if (result == CS_MFSV_FORMAT || result == CS_MFSV_CHAIN)
        return -60; /* badMDBErr */
    return -36; /* ioErr */
}

static void word(uint8_t *out, uint16_t value)
{
    out[0] = (uint8_t)(value >> 8);
    out[1] = (uint8_t)value;
}

static void longword(uint8_t *out, uint32_t value)
{
    word(out, (uint16_t)(value >> 16));
    word(out + 2, (uint16_t)value);
}

void cs_startup_mount_vcb(uint8_t *out, uint32_t address, const cs_mfsv_volume *volume)
{
    const cs_mfs_volume *info = &volume->info;
    for (unsigned i = 0; i < CS_STARTUP_VCB_BYTES; ++i) out[i] = 0;
    word(out + 4, 5); /* fsQType */
    word(out + 8, 0xd2d7);
    longword(out + 10, info->created);
    longword(out + 14, info->backup);
    word(out + 18, info->attributes);
    word(out + 20, info->file_count);
    word(out + 22, info->dir_first);
    word(out + 24, info->dir_blocks);
    word(out + 26, info->alloc_count);
    longword(out + 28, info->alloc_bytes);
    longword(out + 32, info->clump_bytes);
    word(out + 36, info->alloc_first);
    longword(out + 38, info->next_file);
    word(out + 42, info->free_blocks);
    out[44] = info->name_length;
    for (unsigned i = 0; i < info->name_length; ++i) out[45 + i] = info->name[i];
    word(out + 72, 1); /* internal drive */
    word(out + 74, (uint16_t)-5); /* Disk Driver */
    word(out + 78, (uint16_t)CS_STARTUP_VOLUME_REF);
    longword(out + 80, address + CS_STARTUP_VCB_BYTES);
    longword(out + 84, address + CS_STARTUP_VCB_BYTES + sizeof volume->map);
    word(out + 88, sizeof volume->map);
}
