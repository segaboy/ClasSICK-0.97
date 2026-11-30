/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#ifndef CLASSICK_SYSTEM1_STARTUP_OPEN_H
#define CLASSICK_SYSTEM1_STARTUP_OPEN_H
#include "../../core/storage/mfs-volume.h"

/* Internal outcome: this request needs a service beyond the startup
 * lookup. Never write this value to a Macintosh parameter block. */
#define CS_STARTUP_OPEN_DEFER INT32_C(65536)

/* Return zero for an admitted regular name. The predicate compares names
 * of equal length and conservatively includes possible extended matches. */
int32_t cs_startup_file_name_status(const uint8_t *name, size_t length, uint8_t version);
int cs_startup_possible_name(const uint8_t *wanted, const uint8_t *candidate, size_t length);

int32_t cs_startup_open_lookup(const cs_mfsv_volume *volume, cs_mfsv_workspace *scratch,
    const uint8_t *name, unsigned length, int16_t vref, uint8_t version, uint8_t permission);

/* One read-only resource fork on the stable mounted startup volume.
 * A zero reference means the slot is free. A failed open preserves the slot.
 * The final open argument is native scratch. Callers serialize access
 * and keep it disjoint from live slots. A speculative slot may supply
 * its own inactive entry if its contents can be discarded on failure. */
typedef struct {
    uint16_t reference;
    cs_mfs_entry entry;
} cs_startup_fork_slot;

cs_mfsv_result cs_startup_find_resource_fork(const cs_mfsv_volume *volume,
    cs_mfsv_workspace *scratch, const uint8_t *name, size_t length, cs_mfs_entry *out);
void cs_startup_bind_resource_fork(cs_startup_fork_slot *slot, const cs_mfs_entry *entry);
int32_t cs_startup_open_resource(cs_startup_fork_slot *slot, const cs_mfsv_volume *volume,
    cs_mfsv_workspace *scratch, const uint8_t *name, unsigned length,
    int16_t vref, uint8_t version, uint8_t permission, cs_mfs_entry *candidate);
int32_t cs_startup_fork_eof(const cs_startup_fork_slot *slot, uint16_t reference, uint32_t *length);
#endif
