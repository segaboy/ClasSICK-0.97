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

/* One read-only data fork on the stable mounted startup volume (SPEC-0160).
 * Only the three fork fields a later read needs are kept; the directory entry
 * is a caller-supplied scratch. The reference is the second file-control-block
 * position after the resource fork's: opaque to callers, who only hand it back.
 * A name that the lookup above defers is admitted only for read permission, a
 * free slot, and a caller-supplied access-path buffer (if any) that the adapter
 * found in guest RAM; every other deferral stays a deferral. */
#define CS_STARTUP_DATA_REFERENCE UINT16_C(32)
typedef struct {
    uint16_t reference, start;
    uint32_t logical, physical, file_id;
} cs_startup_data_fork;
int32_t cs_startup_open_data(cs_startup_data_fork *slot, const cs_mfsv_volume *volume,
    cs_mfsv_workspace *scratch, const uint8_t *name, unsigned length,
    int16_t vref, uint8_t version, uint8_t permission, int buffer_ok, cs_mfs_entry *candidate);
/* Close of the data-fork reference frees the slot. The resource fork's reference
 * defers; any other value, including zero, is rfNumErr. */
int32_t cs_startup_close_check(const cs_startup_data_fork *slot, const cs_startup_fork_slot *resource,
    uint16_t reference);
int32_t cs_startup_close_data(cs_startup_data_fork *slot, const cs_startup_fork_slot *resource,
    uint16_t reference);

/* GetFileInfo by name on the stable mounted startup volume (SPEC-0167). On success `out` holds the fifty bytes of
 * the file parameter block from ioFlAttrib (offset 30) through ioFlMdDat (offset 79), in file order and big-endian;
 * the caller copies them into guest memory and sets ioResult. Every refusal leaves `out` untouched. A positive
 * directory index, a name this profile cannot decide, and a file that has an open fork (whose reference number and
 * name the call would also return) defer: the adapter stops through its existing refusal and writes nothing. The
 * entry argument is native scratch for the lookup. */
#define CS_STARTUP_FILE_INFO_BYTES 50u
int32_t cs_startup_get_file_info(const cs_mfsv_volume *volume, cs_mfsv_workspace *scratch,
    const uint8_t *name, unsigned length, int16_t vref, uint8_t version, int16_t index,
    const cs_startup_fork_slot *resource, const cs_startup_data_fork *data, cs_mfs_entry *entry,
    uint8_t out[CS_STARTUP_FILE_INFO_BYTES]);
#endif
