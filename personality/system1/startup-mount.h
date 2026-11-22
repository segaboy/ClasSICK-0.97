/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#ifndef CLASSICK_SYSTEM1_STARTUP_MOUNT_H
#define CLASSICK_SYSTEM1_STARTUP_MOUNT_H
#include "../../core/storage/mfs-volume.h"

#define CS_STARTUP_VCB_BYTES 94u
#define CS_STARTUP_MOUNT_BYTES (CS_STARTUP_VCB_BYTES + 960u + 512u)
#define CS_STARTUP_VOLUME_REF (-1)

/* SPEC-0147. Acquire blocks 2 and 3 of the stable startup disk only for the
 * first request on the internal drive. On success volume borrows the device;
 * scratch->data retains the actual master directory block for the VCB buffer. */
int16_t cs_startup_mount_read(const cs_block_device *device, cs_mfsv_workspace *scratch,
    cs_mfsv_volume *volume, int16_t drive, uint32_t online_vcb);
/* Serialize the original 94-byte public VCB into separate writable memory.
 * Its packed map and sector buffer immediately follow, at the given guest
 * base. The caller owns and preflights all 1566 bytes before publication. */
void cs_startup_mount_vcb(uint8_t *out, uint32_t address, const cs_mfsv_volume *volume);
#endif
