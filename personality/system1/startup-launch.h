/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#ifndef CLASSICK_SYSTEM1_STARTUP_LAUNCH_H
#define CLASSICK_SYSTEM1_STARTUP_LAUNCH_H
#include "startup-get-resource.h"
#include "startup-segment.h"

/* Launch ($A9F2) preparation for the startup profile (SPEC-0169). It opens an application file's resource fork as a
 * second resource file, makes its map resident in the system zone and linked in front of the System map, builds the
 * A5 world from segment 0, loads segment 1 into the application zone and converts segment 1's jump table entries to
 * their loaded form. Guest memory is addressed as `ram + address` (the Mac passes 0, a hosted test passes the
 * address of an array), and the function holds no target code: the caller turns the result into a register state. */

#define CS_LAUNCH_NAME_MAX 31u
/* The stack the Memory Manager keeps clear below the A5 world by lowering ApplLimit. The published default is 8 KB
 * for machines without Color QuickDraw (Inside Macintosh: Memory); no 128K figure is published (decision L5). */
#define CS_LAUNCH_STACK_BYTES 0x2000u
#define CS_LAUNCH_TABLE_MAX_BYTES 512u   /* SPEC-0032: at most 64 entries */
#define CS_LAUNCH_SEGMENT_MAX 32768u

/* Documented system global variable addresses written at launch. */
enum {
    CS_LG_APPL_LIMIT = 0x130, CS_LG_CUR_AP_REF_NUM = 0x900, CS_LG_CURRENT_A5 = 0x904,
    CS_LG_CUR_STACK_BASE = 0x908, CS_LG_CUR_AP_NAME = 0x910, CS_LG_CUR_JT_OFFSET = 0x934
};

typedef enum {
    CS_LAUNCH_OK = 0,
    CS_LAUNCH_ARGUMENT,     /* a caller object or heap cursor is not usable */
    CS_LAUNCH_NO_FILE,      /* no such file (fnfErr) */
    CS_LAUNCH_FORMAT,       /* damaged volume, fork or resource map */
    CS_LAUNCH_UNAVAILABLE,  /* a case the startup profile cannot decide (collation, preload, indirect) */
    CS_LAUNCH_CAPACITY,     /* the map does not fit the free system zone or the staging space */
    CS_LAUNCH_IO,           /* a medium read failed */
    CS_LAUNCH_NO_CODE,      /* segment 0 or 1 is absent */
    CS_LAUNCH_BAD_CODE,     /* a CODE resource breaks the layout rules */
    CS_LAUNCH_ENTRY,        /* a jump table entry is not an unloaded entry for a valid segment */
    CS_LAUNCH_MEMORY        /* the A5 world, the stack or segment 1 does not fit */
} cs_launch_status;

typedef struct {
    uintptr_t ram;                    /* host address of guest byte 0 */
    const cs_mfsv_volume *volume;
    cs_mfsv_workspace *scratch;
    cs_startup_fork_slot *fork;       /* free slot; bound to the file on success */
    cs_startup_get_work *work;        /* attached to the new resident map on success */
    uint8_t *staging;                 /* persistent staging for every later read through `work` */
    size_t staging_capacity;
    const uint8_t *name;              /* characters after the Pascal length byte */
    unsigned name_length;
    cs_startup_heap heap;             /* current allocation cursors */
    uint32_t application_limit;       /* ApplLimit */
    uint32_t top;                     /* end of the application partition (the A5 world's upper edge) */
    uint32_t system_map;              /* handle of the map the new map links to */
    uint16_t reference;               /* reference number for the new file */
    uint32_t return_address;          /* what the application's final return lands on */
    uint32_t keep[4][2];              /* guest spans {begin, end} that must not be written; empty when begin >= end */
} cs_launch_in;

typedef struct {
    cs_startup_heap heap;
    uint32_t application_limit, map_handle, a5, base, sp, entry, segment_handle;
    uint32_t jump_bytes;              /* length of the jump table, for later _LoadSeg calls */
} cs_launch_out;

/* On CS_LAUNCH_OK every field of *out is set and the guest low-memory globals, the resident map, the A5 world, the
 * stack and segment 1 are in place. On any other status *out is unchanged, `fork` is free and `work` is reset; the
 * only guest bytes written are in memory nothing references (the free system zone, the free application zone, the
 * space above the new ApplLimit). */
cs_launch_status cs_launch_prepare(const cs_launch_in *in, cs_launch_out *out);

/* _LoadSeg ($A9F0, SPEC-0171): an unloaded jump table entry pushed segment `number` and trapped. The segment's CODE
 * resource is loaded into the application zone (or reused when a preload already made it resident), every entry
 * its header names is converted to its loaded form, and the caller then continues at the loaded entry. `entry` is the
 * guest address of the unloaded entry that trapped and must be one of the segment's own rows. On CS_LAUNCH_OK the
 * entries, the resource's reference record and the heap cursor are updated and *out is set; on any other status
 * *out is unchanged and no guest byte that anything references has moved (the only bytes written before the
 * commit lie in the free application zone). */
typedef struct {
    uintptr_t ram;
    const cs_mfsv_volume *volume;
    cs_mfsv_workspace *scratch;
    cs_startup_fork_slot *fork;       /* bound to the launched file by cs_launch_prepare */
    cs_startup_get_work *work;        /* attached to its resident map by cs_launch_prepare */
    cs_startup_heap heap;             /* current allocation cursors */
    uint32_t application_limit;       /* ApplLimit now */
    uint32_t map;                     /* guest address of the resident map's data (the master pointer's target) */
    uint32_t a5;                      /* CurrentA5 */
    uint32_t jump_bytes;              /* from cs_launch_out */
    uint32_t entry;                   /* the unloaded entry that called _LoadSeg */
    uint16_t number;                  /* the segment number the entry pushed */
    uint32_t keep[4][2];              /* guest spans {begin, end} that must not be written; empty when begin >= end */
} cs_loadseg_in;

typedef struct {
    cs_startup_heap heap;
    uint32_t block;                   /* the segment's handle (new or already resident) */
} cs_loadseg_out;

cs_launch_status cs_launch_load_segment(const cs_loadseg_in *in, cs_loadseg_out *out);
#endif
