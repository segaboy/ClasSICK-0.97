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
