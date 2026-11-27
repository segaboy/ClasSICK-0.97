/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#include "startup-open.h"
#include "startup-mount.h"

static uint8_t fold_ascii(uint8_t byte)
{
    return byte >= 'A' && byte <= 'Z' ? (uint8_t)(byte + ('a' - 'A')) : byte;
}

int32_t cs_startup_open_lookup(const cs_mfsv_volume *volume, cs_mfsv_workspace *scratch,
    const uint8_t *name, unsigned length, int16_t vref, uint8_t version, uint8_t permission)
{
    if (!length) return -37; /* bdNamErr */
    if (!name || length > 255 || !scratch) return CS_STARTUP_OPEN_DEFER;
    if (name[0] == '.' || version != 0) return CS_STARTUP_OPEN_DEFER;
    for (unsigned i = 0; i < length; ++i) {
        if (name[i] == ':' || name[i] >= 0x80) return CS_STARTUP_OPEN_DEFER;
        if (name[i] < 0x20 || name[i] == 0x7f) return -37;
    }
    if (!volume || (vref != 0 && vref != 1 && vref != CS_STARTUP_VOLUME_REF))
        return -35; /* nsvErr */
    if (permission > 3) return -50; /* paramErr */

    cs_mfsv_cursor cursor = {0, 0, 0};
    cs_mfs_entry entry;
    for (;;) {
        cs_mfsv_result result = cs_mfsv_directory_next(volume, scratch, &cursor, &entry);
        if (result == CS_MFSV_END) return -43; /* fnfErr */
        if (result == CS_MFSV_FORMAT || result == CS_MFSV_CHAIN) return -60; /* badMDBErr */
        if (result != CS_MFSV_OK) return -36; /* ioErr */
        if (entry.name_length != length) continue;
        unsigned i = 0;
        while (i < length && (entry.name[i] >= 0x80 || fold_ascii(name[i]) == fold_ascii(entry.name[i])))
            ++i;
        /* A hit needs a real access path. An extended character at a
         * potentially matching position needs Macintosh collation first. */
        if (i == length) return CS_STARTUP_OPEN_DEFER;
    }
}
