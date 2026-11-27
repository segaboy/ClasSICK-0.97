/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#ifndef CLASSICK_SYSTEM1_STARTUP_OPEN_H
#define CLASSICK_SYSTEM1_STARTUP_OPEN_H
#include "../../core/storage/mfs-volume.h"

/* Internal outcome: this request needs a service beyond the startup
 * lookup. Never write this value to a Macintosh parameter block. */
#define CS_STARTUP_OPEN_DEFER INT32_C(65536)

int32_t cs_startup_open_lookup(const cs_mfsv_volume *volume, cs_mfsv_workspace *scratch,
    const uint8_t *name, unsigned length, int16_t vref, uint8_t version, uint8_t permission);
#endif
