/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#include "startup-launch.h"

#define CODE_TYPE UINT32_C(0x434f4445)
#define SYS_HEAP_ATTRIBUTE 0x40u
#define PRELOAD_ATTRIBUTE 0x04u
#define PUSH_WORD 0x3f3cu
#define LOAD_SEG_WORD 0xa9f0u

/* What the memory helpers need of a call's input: where guest byte 0 is and which spans must not be written. */
typedef struct {
    uintptr_t ram;
    const uint32_t (*keep)[2];
} launch_view;

static uint8_t *at(const launch_view *view, uint32_t address)
{
    return (uint8_t *)(view->ram + address);
}

static uint16_t get_word(const uint8_t *p)
{
    return (uint16_t)((unsigned)p[0] << 8 | p[1]);
}

static unsigned list_count(const uint8_t *p)
{
    uint16_t last = get_word(p);
    return last == UINT16_MAX ? 0u : (unsigned)last + 1u;
}

static uint32_t get_long(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static void put_word(uint8_t *p, unsigned value)
{
    p[0] = (uint8_t)(value >> 8);
    p[1] = (uint8_t)value;
}

static void put_long(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)(value >> 24);
    p[1] = (uint8_t)(value >> 16);
    p[2] = (uint8_t)(value >> 8);
    p[3] = (uint8_t)value;
}

/* True when [begin, end) touches no caller-protected span. */
static int clear(const launch_view *view, uint32_t begin, uint32_t end)
{
    for (unsigned i = 0; i < 4u; ++i) {
        uint32_t from = view->keep[i][0], to = view->keep[i][1];
        if (from < to && begin < to && from < end) return 0;
    }
    return 1;
}

/* Copies the bytes a stream delivers: the first `capture_length` into a native buffer and the range [from, to) into
 * guest memory. The stream callback has no context argument, so the state is passed through this pointer. */
typedef struct {
    uint8_t *capture;
    uint32_t capture_length;
    uint8_t *dest;
    uint32_t from, to;
} sink_state;
static sink_state *current;

static void sink(uint32_t base, uint32_t offset, const uint8_t *bytes, unsigned count)
{
    (void)base;
    for (unsigned i = 0; i < count; ++i) {
        uint32_t k = offset + i;
        if (k < current->capture_length) current->capture[k] = bytes[i];
        if (current->dest && k >= current->from && k < current->to) current->dest[k - current->from] = bytes[i];
    }
}

static int stream(cs_startup_get_work *work, const cs_get_plan *plan, sink_state *state)
{
    current = state;
    int ok = cs_startup_get_stream(work, plan, sink, 0);
    current = NULL;
    return ok;
}

static cs_launch_status from_map(cs_mfsv_result result)
{
    switch (result) {
    case CS_MFSV_NOT_FOUND: return CS_LAUNCH_NO_FILE;
    case CS_MFSV_FORMAT: case CS_MFSV_CHAIN: return CS_LAUNCH_FORMAT;
    case CS_MFSV_UNAVAILABLE: return CS_LAUNCH_UNAVAILABLE;
    case CS_MFSV_CAPACITY: return CS_LAUNCH_CAPACITY;
    case CS_MFSV_ARGUMENT: return CS_LAUNCH_ARGUMENT;
    default: return CS_LAUNCH_IO;
    }
}

#define FAIL(code) do { in->fork->reference = 0; cs_startup_get_reset(in->work); return (code); } while (0)

/* SPEC-0187: the directory search of step 1 is the deepest call chain of _Launch and runs on the private service
 * stack, so cs_launch_prepare keeps only the map header while it runs, checks and recomputes the spans in small
 * leaf helpers, and leaves everything with a large frame to launch_build, which starts after the search returns. */
static uint32_t launch_map_capacity(const cs_launch_in *in)
{
    uint32_t capacity = CS_STARTUP_SYS_LIMIT - (in->heap.system_next + 4u);
    return capacity > CS_BLOCK_NATIVE_LIMIT ? CS_BLOCK_NATIVE_LIMIT : capacity;
}

static uint32_t launch_stage_capacity(const cs_launch_in *in)
{
    uint32_t capacity = in->application_limit - in->heap.application_next;
    return capacity > CS_BLOCK_NATIVE_LIMIT ? CS_BLOCK_NATIVE_LIMIT : capacity;
}

/* The checks every call makes before it touches memory. */
static __attribute__((noinline)) cs_launch_status launch_check(const cs_launch_in *in, const cs_launch_out *out)
{
    if (!in || !out || !in->volume || !in->scratch || !in->fork || !in->work || !in->staging || !in->name ||
        !in->name_length || in->name_length > CS_LAUNCH_NAME_MAX || in->fork->reference || !in->reference ||
        in->reference > INT16_MAX || !in->system_map || (in->system_map & 1u) || (in->top & 1u) ||
        in->top > CS_STARTUP_HEAP_END || in->staging_capacity < 30u)
        return CS_LAUNCH_ARGUMENT;
    const uint32_t begin = in->heap.system_next, app_next = in->heap.application_next, limit = in->application_limit;
    if ((begin & 1u) || begin < CS_STARTUP_SYS_ZONE + CS_MM_CELL_BYTES || begin + 4u > CS_STARTUP_SYS_LIMIT ||
        (app_next & 1u) || app_next < CS_STARTUP_APP_ZONE + CS_MM_CELL_BYTES || (limit & 1u) || limit < app_next ||
        limit > in->top)
        return CS_LAUNCH_ARGUMENT;
    const launch_view view = {in->ram, in->keep};
    /* 1. The raw map is read straight into the free system zone, where the resident map will live, staging through
     *    free application-zone bytes. Nothing references either span yet. */
    const uint32_t map_at = begin + 4u;
    if (launch_map_capacity(in) < 30u || launch_stage_capacity(in) < 30u) return CS_LAUNCH_CAPACITY;
    /* Every byte this call may write outside the world lies in the free system zone or the free application zone up to
     * ApplLimit: check both whole, not just the capped native spans, so no later block needs its own check. */
    if (!clear(&view, map_at, CS_STARTUP_SYS_LIMIT) || !clear(&view, app_next, limit)) return CS_LAUNCH_MEMORY;
    return CS_LAUNCH_OK;
}

static __attribute__((noinline)) cs_launch_status launch_build(const cs_launch_in *in, cs_launch_out *out,
                                                                 cs_startup_resource_map *const info)
{
    const launch_view view = {in->ram, in->keep};
    const uint32_t begin = in->heap.system_next, map_at = begin + 4u, map_capacity = launch_map_capacity(in),
                   app_next = in->heap.application_next, limit = in->application_limit;
    cs_mfsv_result result;

    /* 2. Plan the resident map: handles zeroed, in-memory header fields set, one master pointer plus the map reserved. */
    cs_startup_heap candidate = in->heap;
    uint32_t handle;
    result = cs_startup_map_plan_flags(&candidate, info, in->reference, at(&view, map_at), map_capacity, &handle,
        CS_MAP_PLAN_PRELOAD);
    if (result != CS_MFSV_OK) return from_map(result);
    if (handle != begin) return CS_LAUNCH_ARGUMENT;
    put_long(at(&view, map_at + 16u), in->system_map);        /* handle of the next map */

    /* 3. Bind the fork and attach the lookup state to the resident map. */
    cs_startup_bind_resource_fork(in->fork, &in->fork->entry);
    in->fork->reference = in->reference;
    cs_startup_get_reset(in->work);
    cs_startup_get_work *work = in->work;
    work->volume = in->volume;
    work->scratch = in->scratch;
    work->entry = &in->fork->entry;
    work->map = at(&view, map_at);
    work->staging = in->staging;
    work->staging_capacity = in->staging_capacity;
    work->data_offset = info->data_offset;
    work->data_length = info->data_length;
    work->map_length = (uint32_t)info->map_length;
    work->reference = in->reference;
    work->ready = 1;
    work->preload_ok = 1;                 /* step 5b loads the preload resources before anything else can ask */

    /* 4. Segment 0. */
    cs_get_plan plan0;
    cs_get_outcome found = cs_startup_get_locate(work, in->volume, in->scratch, in->fork, at(&view, map_at),
        info->map_length, in->staging, in->staging_capacity, CODE_TYPE, 0, &plan0);
    if (found == CS_GET_ABSENT) FAIL(CS_LAUNCH_NO_CODE);
    if (found != CS_GET_FOUND) FAIL(CS_LAUNCH_FORMAT);
    if ((plan0.attributes & SYS_HEAP_ATTRIBUTE) || plan0.length < CS_SEG0_HEADER_BYTES ||
        plan0.length > CS_SEG0_HEADER_BYTES + CS_LAUNCH_TABLE_MAX_BYTES)
        FAIL(CS_LAUNCH_BAD_CODE);
    uint8_t header[CS_SEG0_HEADER_BYTES];
    sink_state capture = {header, sizeof header, NULL, 0, 0};
    if (!stream(work, &plan0, &capture)) FAIL(CS_LAUNCH_IO);
    cs_seg0 layout;
    if (cs_seg0_parse(header, plan0.length, &layout) != CS_SEG_OK || !layout.jump_bytes ||
        layout.jump_bytes > CS_LAUNCH_TABLE_MAX_BYTES || (layout.below & 1u))
        FAIL(CS_LAUNCH_BAD_CODE);
    uint32_t a5, base;
    if (cs_seg0_world(&layout, in->top, app_next, &a5, &base) != CS_SEG_OK || base < CS_LAUNCH_STACK_BYTES + 4u)
        FAIL(CS_LAUNCH_MEMORY);
    uint32_t new_limit = base - CS_LAUNCH_STACK_BYTES;
    if (new_limit > limit) new_limit = limit;
    if (new_limit < app_next || !clear(&view, base - 4u, in->top)) FAIL(CS_LAUNCH_MEMORY);

    /* The world is free memory until the globals publish it: zero it, then copy the jump table to A5 + 32. */
    for (uint32_t i = base; i < in->top; ++i) *at(&view, i) = 0;
    const uint32_t table = a5 + CS_APP_PARAM_BYTES, entries = layout.jump_bytes >> 3;
    sink_state copy = {NULL, 0, at(&view, table), CS_SEG0_HEADER_BYTES, CS_SEG0_HEADER_BYTES + layout.jump_bytes};
    if (!stream(work, &plan0, &copy)) FAIL(CS_LAUNCH_IO);

    /* Every row must be an unloaded entry for a segment number; the first must name segment 1 (SPEC-0032 LK-20). */
    for (uint32_t i = 0; i < entries; ++i) {
        const uint8_t *row = at(&view, table + (i << 3));
        uint16_t number = get_word(row + 4);
        if (get_word(row + 2) != PUSH_WORD || get_word(row + 6) != LOAD_SEG_WORD || !number || number > INT16_MAX ||
            (i == 0 && number != 1))
            FAIL(CS_LAUNCH_ENTRY);
    }

    /* 5. Segment 1 into the application zone, below the new ApplLimit. */
    cs_get_plan plan1;
    found = cs_startup_get_locate(work, in->volume, in->scratch, in->fork, at(&view, map_at), info->map_length,
        in->staging, in->staging_capacity, CODE_TYPE, 1, &plan1);
    if (found == CS_GET_ABSENT) FAIL(CS_LAUNCH_NO_CODE);
    if (found != CS_GET_FOUND) FAIL(CS_LAUNCH_FORMAT);
    if ((plan1.attributes & SYS_HEAP_ATTRIBUTE) || plan1.length < CS_SEG_HEADER_BYTES + 2u ||
        plan1.length > CS_LAUNCH_SEGMENT_MAX)
        FAIL(CS_LAUNCH_BAD_CODE);
    cs_mm_reply reply;
    if (!cs_startup_get_allocate(&candidate, CS_STARTUP_APP_ZONE, new_limit, plan1.length, &reply))
        FAIL(CS_LAUNCH_ARGUMENT);
    if (reply.code) FAIL(CS_LAUNCH_MEMORY);
    /* The block lies between the cursor and the new limit, inside the span already checked against the caller's
     * spans in step 1. */
    const uint32_t block = reply.value, payload = block + CS_STARTUP_GET_MASTER_BYTES;
    uint8_t segment_header[CS_SEG_HEADER_BYTES];
    sink_state load = {segment_header, sizeof segment_header, at(&view, payload), 0, plan1.length};
    if (!stream(work, &plan1, &load)) FAIL(CS_LAUNCH_IO);

    /* Segment 1's rows are one contiguous run named by its header, and no other row names it. */
    cs_seg_header run;
    if (cs_seg_header_parse(segment_header, plan1.length, layout.jump_bytes, &run) != CS_SEG_OK || !run.count)
        FAIL(CS_LAUNCH_BAD_CODE);
    const uint32_t first = (uint32_t)run.first >> 3, last = first + run.count;
    for (uint32_t i = 0; i < entries; ++i) {
        int named = get_word(at(&view, table + (i << 3) + 4)) == 1u, inside = i >= first && i < last;
        if (named != inside) FAIL(CS_LAUNCH_ENTRY);
    }
    for (uint32_t i = first; i < last; ++i) {
        uint8_t loaded[CS_JUMP_ENTRY_BYTES];
        uint8_t *row = at(&view, table + (i << 3));
        if (cs_seg_entry_load(row, 1, payload, plan1.length, loaded) != CS_SEG_OK) FAIL(CS_LAUNCH_BAD_CODE);
        for (unsigned k = 0; k < CS_JUMP_ENTRY_BYTES; ++k) row[k] = loaded[k];
    }
    const uint32_t entry = get_long(at(&view, table + 4u)), sp = base - 4u;
    put_long(at(&view, sp), in->return_address);

    /* 5b. Resources flagged resPreload load now, in map order, as if the open had loaded them (SPEC-0169 L10). CODE 0
     *     is consumed directly and CODE 1 was loaded above, so neither loads again. Each block is one master pointer plus
     *     the payload in the zone its attributes name, and its reference record then holds the handle. All of it lies in
     *     free memory, already checked against the caller's spans in step 1, until step 6 publishes the heap cursors. */
    {
        uint8_t *map = at(&view, map_at);
        const unsigned types = get_word(map + 24), kinds = list_count(map + types);
        for (unsigned i = 0; i < kinds; ++i) {
            const uint8_t *kind = map + types + 2u + i * 8u;
            const uint32_t type = get_long(kind);
            const unsigned entries = list_count(kind + 4), start = get_word(kind + 6);
            for (unsigned j = 0; j < entries; ++j) {
                uint8_t *record = map + types + start + j * 12u;
                const int16_t id = (int16_t)get_word(record);
                if (!(record[4] & PRELOAD_ATTRIBUTE) || (type == CODE_TYPE && (id == 0 || id == 1))) continue;
                cs_get_plan wanted;
                if (cs_startup_get_locate(work, in->volume, in->scratch, in->fork, map, info->map_length, in->staging,
                                          in->staging_capacity, type, id, &wanted) != CS_GET_FOUND)
                    FAIL(CS_LAUNCH_FORMAT);
                cs_mm_reply grant;
                if (!cs_startup_get_allocate(&candidate, cs_startup_get_zone(wanted.attributes, CS_STARTUP_APP_ZONE),
                                             new_limit, wanted.length, &grant))
                    FAIL(CS_LAUNCH_ARGUMENT);
                if (grant.code) FAIL(CS_LAUNCH_MEMORY);
                const uint32_t slot = grant.value;
                sink_state fill = {NULL, 0, at(&view, slot + CS_STARTUP_GET_MASTER_BYTES), 0, wanted.length};
                if (!stream(work, &wanted, &fill)) FAIL(CS_LAUNCH_IO);
                put_long(at(&view, slot), slot + CS_STARTUP_GET_MASTER_BYTES);
                put_long(record + 8u, slot);
            }
        }
    }

    /* 6. Publish. */
    put_long(at(&view, begin), map_at);                                   /* the map's master pointer */
    put_long(at(&view, block), payload);                                  /* segment 1's master pointer */
    put_long(at(&view, map_at + plan1.record + 8u), block);               /* its reference record now holds the handle */
    put_long(at(&view, CS_LG_APPL_LIMIT), new_limit);
    put_word(at(&view, CS_LG_CUR_AP_REF_NUM), in->reference);
    put_long(at(&view, CS_LG_CURRENT_A5), a5);
    put_long(at(&view, CS_LG_CUR_STACK_BASE), base);
    for (unsigned i = 0; i < 32u; ++i) *at(&view, CS_LG_CUR_AP_NAME + i) = 0;
    *at(&view, CS_LG_CUR_AP_NAME) = (uint8_t)in->name_length;
    for (unsigned i = 0; i < in->name_length; ++i) *at(&view, CS_LG_CUR_AP_NAME + 1u + i) = in->name[i];
    put_word(at(&view, CS_LG_CUR_JT_OFFSET), CS_APP_PARAM_BYTES);
    put_long(at(&view, CS_RM_TOP_MAP), begin);
    put_word(at(&view, CS_RM_CURRENT_REF), in->reference);
    put_word(at(&view, CS_RM_ERROR), 0);

    out->heap = candidate;
    out->application_limit = new_limit;
    out->map_handle = begin;
    out->a5 = a5;
    out->base = base;
    out->sp = sp;
    out->entry = entry;
    out->segment_handle = block;
    out->jump_bytes = layout.jump_bytes;
    return CS_LAUNCH_OK;
}

cs_launch_status cs_launch_prepare(const cs_launch_in *in, cs_launch_out *out)
{
    cs_launch_status status = launch_check(in, out);
    if (status != CS_LAUNCH_OK) return status;
    cs_startup_resource_map info;
    cs_mfsv_result result = cs_startup_resource_map_open_entry(in->volume, in->scratch, in->name, in->name_length,
        (uint8_t *)(in->ram + in->heap.system_next + 4u), launch_map_capacity(in),
        (uint8_t *)(in->ram + in->heap.application_next), launch_stage_capacity(in), &info, NULL, &in->fork->entry);
    if (result != CS_MFSV_OK) return from_map(result);
    return launch_build(in, out, &info);
}

/* True when the eight bytes are an unloaded entry (any offset, push word, a segment number, the _LoadSeg trap). */
static int unloaded_row(const uint8_t *row, unsigned *number)
{
    if (get_word(row + 2) != PUSH_WORD || get_word(row + 6) != LOAD_SEG_WORD) return 0;
    *number = get_word(row + 4);
    return 1;
}

cs_launch_status cs_launch_load_segment(const cs_loadseg_in *in, cs_loadseg_out *out)
{
    if (!in || !out || !in->volume || !in->scratch || !in->fork || !in->work || !in->work->ready ||
        !in->fork->reference || !in->number || in->number > INT16_MAX || !in->jump_bytes ||
        in->jump_bytes > CS_LAUNCH_TABLE_MAX_BYTES || (in->jump_bytes & 7u) || (in->a5 & 1u) ||
        in->a5 > CS_STARTUP_HEAP_END || in->a5 + CS_APP_PARAM_BYTES + in->jump_bytes > CS_STARTUP_HEAP_END ||
        in->work->map != (const uint8_t *)(in->ram + in->map))
        return CS_LAUNCH_ARGUMENT;
    const uint32_t app_next = in->heap.application_next, limit = in->application_limit;
    if ((app_next & 1u) || app_next < CS_STARTUP_APP_ZONE + CS_MM_CELL_BYTES || (limit & 1u) || limit < app_next ||
        limit > in->a5)
        return CS_LAUNCH_ARGUMENT;
    const launch_view view = {in->ram, in->keep};

    const uint32_t table = in->a5 + CS_APP_PARAM_BYTES;
    if (in->entry < table || in->entry - table >= in->jump_bytes || ((in->entry - table) & 7u)) return CS_LAUNCH_ARGUMENT;
    unsigned pushed;
    if (!unloaded_row(at(&view, in->entry), &pushed) || pushed != in->number) return CS_LAUNCH_ENTRY;

    uint8_t *map = at(&view, in->map);
    const uint32_t map_length = in->work->map_length;
    cs_get_plan plan;
    cs_get_outcome found = cs_startup_get_locate(in->work, in->volume, in->scratch, in->fork, map, map_length,
        in->work->staging, in->work->staging_capacity, CODE_TYPE, (int16_t)in->number, &plan);
    if (found == CS_GET_ABSENT) return CS_LAUNCH_NO_CODE;
    if (found != CS_GET_FOUND) return CS_LAUNCH_FORMAT;
    if ((plan.attributes & SYS_HEAP_ATTRIBUTE) || plan.length < CS_SEG_HEADER_BYTES + 2u ||
        plan.length > CS_LAUNCH_SEGMENT_MAX)
        return CS_LAUNCH_BAD_CODE;

    /* A preload (or an earlier call) may have made the resource resident; otherwise it loads below the limit. */
    cs_startup_heap candidate = in->heap;
    const uint32_t record = in->map + plan.record + 8u, held = get_long(at(&view, record));
    uint32_t block, payload;
    if (held) {
        if (!cs_startup_get_resident(&candidate, held, plan.length) || get_long(at(&view, held)) != held + CS_STARTUP_GET_MASTER_BYTES)
            return CS_LAUNCH_UNAVAILABLE;
        block = held;
        payload = held + CS_STARTUP_GET_MASTER_BYTES;
    } else {
        if (!clear(&view, app_next, limit)) return CS_LAUNCH_MEMORY;
        cs_mm_reply reply;
        if (!cs_startup_get_allocate(&candidate, CS_STARTUP_APP_ZONE, limit, plan.length, &reply)) return CS_LAUNCH_ARGUMENT;
        if (reply.code) return CS_LAUNCH_MEMORY;
        block = reply.value;
        payload = block + CS_STARTUP_GET_MASTER_BYTES;
        sink_state load = {NULL, 0, at(&view, payload), 0, plan.length};
        if (!stream(in->work, &plan, &load)) return CS_LAUNCH_IO;
    }

    cs_seg_header run;
    if (cs_seg_header_parse(at(&view, payload), plan.length, in->jump_bytes, &run) != CS_SEG_OK || !run.count)
        return CS_LAUNCH_BAD_CODE;
    const uint32_t entries = in->jump_bytes >> 3, first = (uint32_t)run.first >> 3, last = first + run.count;
    /* Every entry that still waits for this segment, and only those, must lie in the header's run; that includes the
     * entry that trapped, which was checked to be waiting above. */
    for (uint32_t i = 0; i < entries; ++i) {
        const uint8_t *row = at(&view, table + (i << 3));
        unsigned named;
        const int waiting = unloaded_row(row, &named) && named == in->number, inside = i >= first && i < last;
        if (waiting != inside) return CS_LAUNCH_ENTRY;
        uint8_t loaded[CS_JUMP_ENTRY_BYTES];
        if (inside && cs_seg_entry_load(row, in->number, payload, plan.length, loaded) != CS_SEG_OK) return CS_LAUNCH_BAD_CODE;
    }

    /* Commit: nothing above wrote outside the free application zone. */
    for (uint32_t i = first; i < last; ++i) {
        uint8_t loaded[CS_JUMP_ENTRY_BYTES];
        uint8_t *row = at(&view, table + (i << 3));
        (void)cs_seg_entry_load(row, in->number, payload, plan.length, loaded);
        for (unsigned k = 0; k < CS_JUMP_ENTRY_BYTES; ++k) row[k] = loaded[k];
    }
    if (!held) {
        put_long(at(&view, block), payload);
        put_long(at(&view, record), block);
    }
    out->heap = candidate;
    out->block = block;
    return CS_LAUNCH_OK;
}
