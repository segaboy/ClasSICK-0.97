/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#include "startup-floppy.h"
#include "../../core/storage/mac-boot-header.h"
#include "../../core/services/traps.h"
#include "../../personality/system1/startup-globals.h"
#include "../../personality/system1/startup-heap.h"
#include "../../personality/system1/startup-mount.h"
#include "../../personality/system1/startup-open.h"
#include "../../personality/system1/startup-resource-map.h"
#include "../../personality/system1/startup-get-resource.h"
#include "../../personality/system1/startup-init-fonts.h"
#include "../../personality/system1/startup-sys-error.h"

static union {
    struct {
        cs_mac_boot_workspace sectors;
        cs_mac_boot_header header;
    } load;
    cs_trap_gateway traps;
} phase;
static cs_startup_heap heap;
static cs_mac_startup_floppy floppy;
static cs_block_device disk;
static cs_mfsv_volume volume;
static cs_startup_fork_slot resource_fork;
/* Synchronous callers hold the masked IWM service until lookup completes. */
static cs_startup_fork_slot fork_candidate;
static cs_startup_data_fork data_fork;
static uint32_t online_vcb;
static cs_mfsv_workspace mount_work __attribute__((section(".mount_work"), aligned(2)));
static uint8_t map_work[2][2048] __attribute__((section(".map_work"), aligned(2)));
/* After InitResources succeeds it never runs again, so GetResource owns map_work[0] (the cached raw
 * map) and map_work[1] (disk staging) from then on. */
static cs_startup_get_work get_state;
static uint8_t get_ready;
extern uint8_t __map_work_end[];

extern void cs_mac_get_trap_address(void);
extern void cs_mac_set_trap_address(void);
extern void cs_mac_startup_stop(void);
extern void cs_mac_new_ptr(void);
extern void cs_mac_set_appl_base(void);
extern void cs_mac_init_appl_zone(void);
extern void cs_mac_new_ptr_clear(void);
extern void cs_mac_new_ptr_sys(void);
extern void cs_mac_new_ptr_sys_clear(void);
extern void cs_mac_new_handle(void);
extern void cs_mac_new_handle_clear(void);
extern void cs_mac_new_handle_sys(void);
extern void cs_mac_new_handle_sys_clear(void);
extern void cs_mac_mount_vol(void);
extern void cs_mac_open(void);
extern void cs_mac_open_rf(void), cs_mac_get_eof(void), cs_mac_close(void);
extern void cs_mac_init_resources(void);
extern void cs_mac_get_resource(void);
extern void cs_mac_init_fonts(void);
extern void cs_mac_sys_error(void);
extern void cs_mac_block_move(void);
extern void cs_mac_hide_cursor(void), cs_mac_show_cursor(void);
extern void cs_mac_screen_size(void);
extern volatile uint32_t cs_mac_jscrn_size;
extern void cs_mac_hide_cursor_level(void), cs_mac_show_cursor_level(void);
/* The assembly entry defines these as absolute guest RAM symbols. */
extern volatile uint32_t cs_mac_current_zone, cs_mac_application_limit;
extern volatile int16_t cs_mac_memory_error;
extern volatile uint32_t cs_mac_default_vcb, cs_mac_vcb_head, cs_mac_vcb_tail;
extern volatile uint16_t cs_mac_vcb_flags;
extern volatile uint32_t cs_mac_jhide_cursor, cs_mac_jshow_cursor;
extern volatile int16_t cs_mac_cursor_level;
extern volatile uint32_t cs_mac_top_map, cs_mac_system_map_handle;
extern volatile uint16_t cs_mac_system_ref, cs_mac_current_ref, cs_mac_resource_load, cs_mac_resource_error;
extern const uint8_t cs_mac_system_filename[20];

uint32_t cs_mac_trap_target(uint32_t word)
{
    uint32_t target;
    int new_ptr = (word & 0xf9ffu) == 0xa11eu;
    int new_handle = (word & 0xf9ffu) == 0xa122u;
    int cursor = word == 0xa852u || word == 0xa853u;
    int init_resources = word == 0xa995u;
    int get_resource = word == 0xa9a0u;
    int init_fonts = word == 0xa8feu;
    int sys_error = word == 0xa9c9u;
    int toolbox = init_resources || get_resource || init_fonts || sys_error;
    if(((word&0xfe00u)!=0xa000u && !new_ptr && !new_handle && !cursor && !toolbox) ||
        cs_trap_get(&phase.traps,(uint16_t)(word & (toolbox ? 0x1ffu : 0xffu)),&target)!=CS_TRAP_OK)
        return 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_init_resources)
        return init_resources ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_get_resource)
        return get_resource ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_init_fonts)
        return init_fonts ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_sys_error)
        return sys_error ? target : 0;
    if (cursor && (target == (uint32_t)(uintptr_t)cs_mac_hide_cursor ||
                   target == (uint32_t)(uintptr_t)cs_mac_show_cursor ||
                   target == (uint32_t)(uintptr_t)cs_mac_hide_cursor_level ||
                   target == (uint32_t)(uintptr_t)cs_mac_show_cursor_level))
        return target;
    if(target==(uint32_t)(uintptr_t)cs_mac_new_ptr) {
        if (!new_ptr) return 0;
        switch (word) {
            case 0xa31e: return (uint32_t)(uintptr_t)cs_mac_new_ptr_clear;
            case 0xa51e: return (uint32_t)(uintptr_t)cs_mac_new_ptr_sys;
            case 0xa71e: return (uint32_t)(uintptr_t)cs_mac_new_ptr_sys_clear;
            default: return target;
        }
    }
    if(target==(uint32_t)(uintptr_t)cs_mac_new_handle) {
        if (!new_handle) return 0;
        switch (word) {
            case 0xa322: return (uint32_t)(uintptr_t)cs_mac_new_handle_clear;
            case 0xa522: return (uint32_t)(uintptr_t)cs_mac_new_handle_sys;
            case 0xa722: return (uint32_t)(uintptr_t)cs_mac_new_handle_sys_clear;
            default: return target;
        }
    }
    if(target==phase.traps.config.get_token)
        return word==0xa146u || word==0xa046u?target:0;
    if(target==phase.traps.config.set_token)return word==0xa047u?target:0;
    if(target==(uint32_t)(uintptr_t)cs_mac_open)return word==0xa000u?target:0;
    if(target==(uint32_t)(uintptr_t)cs_mac_open_rf)return word==0xa00au?target:0;
    if(target==(uint32_t)(uintptr_t)cs_mac_get_eof)return word==0xa011u?target:0;
    if(target==(uint32_t)(uintptr_t)cs_mac_close)return word==0xa001u?target:0;
    if(target==(uint32_t)(uintptr_t)cs_mac_mount_vol)return word==0xa00fu?target:0;
    if(target==(uint32_t)(uintptr_t)cs_mac_block_move)return word==0xa02eu?target:0;
    if(target==(uint32_t)(uintptr_t)cs_mac_set_appl_base)return word==0xa057u?target:0;
    if(target==(uint32_t)(uintptr_t)cs_mac_init_appl_zone)return word==0xa02cu?target:0;
    return target>=phase.traps.config.ram_begin && target<phase.traps.config.ram_end?target:0;
}

static int overlaps(uint32_t begin, uint32_t end, uint32_t other_begin, uint32_t other_end)
{
    return begin < other_end && other_begin < end;
}

static int file_ram_span(uint32_t logical, unsigned bytes, uint32_t stack_low, uint32_t stack_high)
{
    uint32_t at = logical & UINT32_C(0x1ffff);
    uint32_t end = at + bytes;
    return logical < UINT32_C(0x400000) && at != 0 && end <= UINT32_C(0x20000) &&
        !overlaps(at, end, 0xb00, (uint32_t)(uintptr_t)__map_work_end) &&
        !overlaps(at, end, stack_low, stack_high) &&
        (!online_vcb || !overlaps(at, end, online_vcb, online_vcb + CS_STARTUP_MOUNT_BYTES));
}

static uint32_t file_parameter(uint32_t logical, unsigned size, uint32_t low, uint32_t high)
{
    uint32_t pb = logical & UINT32_C(0x1ffff);
    if ((pb & 1u) || pb < 0x828 || !file_ram_span(logical, size, low, high))
        return 0;
    return pb;
}

/* The assembly wrapper supplies the canonical, exclusive guest return span
 * and moves to its own stack before reading guest parameters or disk media. */
int32_t cs_mac_mount_request(uint32_t parameter, uint32_t stack_low, uint32_t stack_high)
{
    const uint32_t fault = UINT32_C(0x10000);
    uint32_t pb = file_parameter(parameter, 24, stack_low, stack_high);
    if (!pb) return fault;
    volatile int16_t *result = (volatile int16_t *)(uintptr_t)(pb + 16);
    volatile int16_t *vref = (volatile int16_t *)(uintptr_t)(pb + 22);
    int16_t status = cs_startup_mount_read(&disk, &mount_work, &volume, *vref, online_vcb);
    if (!status) {
        cs_startup_heap candidate = heap;
        cs_mm_reply allocation;
        if (!cs_startup_new_ptr(&candidate, CS_STARTUP_SYS_ZONE, CS_STARTUP_HEAP_END,
                0xa51e, CS_STARTUP_MOUNT_BYTES, &allocation))
            return fault;
        status = allocation.code;
        if (!status) {
            uint32_t address = allocation.value;
            uint32_t end = address + CS_STARTUP_MOUNT_BYTES;
            if (cs_mac_default_vcb || cs_mac_vcb_head || cs_mac_vcb_tail ||
                overlaps(address, end, pb, pb + 24) || overlaps(address, end, stack_low, stack_high))
                return fault;
            uint8_t *record = (uint8_t *)(uintptr_t)address;
            cs_startup_mount_vcb(record, address, &volume);
            uint8_t *payload = record + CS_STARTUP_VCB_BYTES;
            for (unsigned i = 0; i < sizeof volume.map; ++i) *payload++ = volume.map[i];
            for (unsigned i = 0; i < CS_BLOCK_BYTES; ++i) *payload++ = mount_work.data[i];
            heap = candidate;
            online_vcb = address;
            cs_mac_vcb_head = address;
            cs_mac_vcb_tail = address;
            cs_mac_default_vcb = address;
            *vref = CS_STARTUP_VOLUME_REF;
        }
    }
    *result = status;
    return status;
}

int32_t cs_mac_open_request(uint32_t parameter, uint32_t stack_low, uint32_t stack_high,
                            uint32_t open_resource)
{
    uint32_t pb = file_parameter(parameter, 32, stack_low, stack_high);
    if (!pb) return CS_STARTUP_OPEN_DEFER;
    /* A non-nil ioMisc selects a caller-supplied 524-byte access-path buffer.
     * This read-only resource-fork path uses the shared volume buffer. */
    if (open_resource && *(const volatile uint32_t *)(uintptr_t)(pb + 28))
        return CS_STARTUP_OPEN_DEFER;

    uint32_t logical_name = *(const volatile uint32_t *)(uintptr_t)(pb + 18);
    if (!file_ram_span(logical_name, 1, stack_low, stack_high))
        return CS_STARTUP_OPEN_DEFER;
    const uint8_t *name = (const uint8_t *)(uintptr_t)(logical_name & UINT32_C(0x1ffff));
    unsigned length = name[0];
    if (!file_ram_span(logical_name, 1u + length, stack_low, stack_high))
        return CS_STARTUP_OPEN_DEFER;

    const uint8_t *fields = (const uint8_t *)(uintptr_t)pb;
    int16_t vref = *(const volatile int16_t *)(uintptr_t)(pb + 22);
    const cs_mfsv_volume *mounted = online_vcb ? &volume : NULL;
    int32_t status;
    if (open_resource) {
        status = cs_startup_open_resource(&resource_fork, mounted, &mount_work, name + 1,
                                          length, vref, fields[26], fields[27], &fork_candidate.entry);
        if (!status)
            *(volatile uint16_t *)(uintptr_t)(pb + 24) = resource_fork.reference;
    } else {
        /* An Open with a caller buffer is admitted only when the 524-byte access-path
         * buffer lies in guest RAM; the read-only data fork never touches it. */
        uint32_t buffer = *(const volatile uint32_t *)(uintptr_t)(pb + 28);
        status = cs_startup_open_data(&data_fork, mounted, &mount_work, name + 1, length, vref,
                                      fields[26], fields[27],
                                      !buffer || file_ram_span(buffer, 524, stack_low, stack_high),
                                      &fork_candidate.entry);
        if (!status)
            *(volatile uint16_t *)(uintptr_t)(pb + 24) = data_fork.reference;
    }
    if (status != CS_STARTUP_OPEN_DEFER)
        *(volatile int16_t *)(uintptr_t)(pb + 16) = (int16_t)status;
    return status;
}

int32_t cs_mac_close_request(uint32_t parameter, uint32_t stack_low, uint32_t stack_high)
{
    uint32_t pb = file_parameter(parameter, 32, stack_low, stack_high);
    if (!pb) return CS_STARTUP_OPEN_DEFER;
    int32_t status = cs_startup_close_data(&data_fork, &resource_fork,
                                           *(const volatile uint16_t *)(uintptr_t)(pb + 24));
    if (status != CS_STARTUP_OPEN_DEFER)
        *(volatile int16_t *)(uintptr_t)(pb + 16) = (int16_t)status;
    return status;
}

int32_t cs_mac_get_eof_request(uint32_t parameter, uint32_t stack_low, uint32_t stack_high)
{
    uint32_t pb = file_parameter(parameter, 32, stack_low, stack_high);
    uint32_t length;
    if (!pb) return CS_STARTUP_OPEN_DEFER;
    uint16_t ref = *(const volatile uint16_t *)(uintptr_t)(pb + 24);
    int32_t status = cs_startup_fork_eof(&resource_fork, ref, &length);
    if (!status)
        *(volatile uint32_t *)(uintptr_t)(pb + 28) = length;
    if (status != CS_STARTUP_OPEN_DEFER)
        *(volatile int16_t *)(uintptr_t)(pb + 16) = (int16_t)status;
    return status;
}

/* At entry the guest stack contains the continuation and its word result.
 * Keep the raw map in private buffers until all disk and heap checks pass. */
uint32_t cs_mac_initialize_resources(uint32_t stack)
{
    uint32_t begin = heap.system_next;
    if (!online_vcb || resource_fork.reference || cs_mac_top_map || cs_mac_system_map_handle ||
        cs_mac_system_ref || cs_mac_current_ref || (begin & 1u) ||
        begin < CS_STARTUP_SYS_ZONE + CS_MM_CELL_BYTES || begin >= CS_STARTUP_APP_ZONE)
        return 0;
    uint32_t frame = file_parameter(stack, 6, 0, 0);
    if (!frame || overlaps(frame, frame + 6, CS_RM_TOP_MAP, CS_RM_ERROR + 2u) ||
        overlaps(frame, frame + 6, 0xad8, 0xaec))
        return 0;
    uint32_t pc = *(const volatile uint32_t *)(uintptr_t)frame;
    if ((pc & 1u) || (pc < 0x400000 ? !file_ram_span(pc, 2, 0, 0) : pc >= 0x410000))
        return 0;
    unsigned name_length = cs_mac_system_filename[0];
    if (!name_length || name_length >= sizeof cs_mac_system_filename)
        return 0;

    cs_startup_resource_map info;
    cs_startup_heap candidate_heap = heap;
    uint32_t handle;
    fork_candidate.reference = 0;
    if (cs_startup_resource_map_open_entry(&volume, &mount_work, cs_mac_system_filename + 1,
            name_length, map_work[0], sizeof map_work[0], map_work[1], sizeof map_work[1], &info,
            &fork_candidate, &fork_candidate.entry) != CS_MFSV_OK ||
        cs_startup_map_plan(&candidate_heap, &info, fork_candidate.reference, map_work[0],
                            sizeof map_work[0], &handle) != CS_MFSV_OK || handle != begin ||
        overlaps(begin, candidate_heap.system_next, frame, frame + 6) ||
        (pc < 0x400000 && overlaps(begin, candidate_heap.system_next, pc & 0x1ffffu, (pc & 0x1ffffu) + 2)))
        return 0;

    uint8_t *map = (uint8_t *)(uintptr_t)(handle + 4);
    for (uint32_t i = 0; i < info.map_length; ++i)
        map[i] = map_work[0][i];
    *(volatile uint32_t *)(uintptr_t)handle = handle + 4;
    heap = candidate_heap;
    cs_startup_bind_resource_fork(&resource_fork, &fork_candidate.entry);
    cs_mac_top_map = handle;
    cs_mac_system_map_handle = handle;
    cs_mac_system_ref = resource_fork.reference;
    cs_mac_current_ref = resource_fork.reference;
    cs_mac_resource_load = UINT16_MAX;
    cs_mac_resource_error = 0;
    return resource_fork.reference;
}

/* GetResource ($A9A0): FUNCTION GetResource(theType: ResType; theID: INTEGER): Handle.
 * Frame at the original SP: return PC (4), theID (2), theType (4), result long (4).
 * Guest memory is touched byte-wise: reference records need not be word aligned. */
#define GET_FRAME_BYTES 14u
#define GUEST(address) ((volatile uint8_t *)(uintptr_t)(address))

static uint16_t guest_word(const volatile uint8_t *p)
{
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static uint32_t guest_long(const volatile uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static void put_guest_long(volatile uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)(value >> 24);
    p[1] = (uint8_t)(value >> 16);
    p[2] = (uint8_t)(value >> 8);
    p[3] = (uint8_t)value;
}

static void get_sink(uint32_t base, uint32_t offset, const uint8_t *bytes, unsigned count)
{
    volatile uint8_t *to = GUEST(base + CS_STARTUP_GET_MASTER_BYTES + offset);
    for (unsigned i = 0; i < count; ++i) to[i] = bytes[i];
}

/* The only code that makes a loaded resource visible. Authored observers use
 * this address to prove it is reached after, and only after, every read.
 * `result` is the caller's Handle result long; InitFonts has none and passes 0,
 * and it leaves ResErr alone. */
__attribute__((noinline)) void cs_mac_get_resource_publish(uint32_t block, uint32_t record, uint32_t result,
                                 const cs_startup_heap *candidate)
{
    put_guest_long(GUEST(block), block + CS_STARTUP_GET_MASTER_BYTES);
    put_guest_long(GUEST(record + 8), block);
    heap = *candidate;
    if (result) {
        put_guest_long(GUEST(result), block);
        cs_mac_resource_error = 0;
    }
}

/* The state both callers need before they touch the resource map: the same
 * mounted System volume and the resource map InitResources published. */
static int resource_context(uint32_t frame, uint32_t frame_bytes)
{
    uint32_t system = cs_mac_system_map_handle;
    return frame && online_vcb && resource_fork.reference && system && cs_mac_top_map == system &&
        !(system & 1u) && system >= CS_STARTUP_SYS_ZONE + CS_MM_CELL_BYTES &&
        cs_mac_system_ref == resource_fork.reference && cs_mac_current_ref == resource_fork.reference &&
        cs_mac_resource_load && !overlaps(frame, frame + frame_bytes, CS_RM_TOP_MAP, CS_RM_ERROR + 2u);
}

static int caller_pc_ok(uint32_t pc)
{
    return !(pc & 1u) && (pc < 0x400000 ? file_ram_span(pc, 2, 0, 0) : pc < 0x410000);
}

/* Look up (type, id), load it unless it is already resident, and publish.
 * result != 0 serves GetResource: an absent resource or a failed allocation
 * leaves NIL and an error for the caller, and 1 is returned. result == 0 serves
 * InitFonts, which has nowhere to report either, so both stop the profile.
 * Returns 1 once the call is complete; 0 stops the profile with no guest byte,
 * handle slot, heap cursor or global changed. */
static uint32_t load_resource(uint32_t frame, uint32_t frame_bytes, uint32_t pc, uint32_t type, int16_t id,
                              uint32_t result)
{
    uint32_t system = cs_mac_system_map_handle;
    cs_startup_get_work *work = &get_state;
    if (!get_ready) {
        cs_startup_get_reset(work);
        get_ready = 1;
    }
    cs_get_plan plan;
    cs_get_outcome found = cs_startup_get_locate(work, &volume, &mount_work, &resource_fork,
        map_work[0], sizeof map_work[0], map_work[1], sizeof map_work[1], type, id, &plan);
    if (found == CS_GET_STOP) return 0;
    if (found == CS_GET_ABSENT) {
        if (!result) return 0;
        put_guest_long(GUEST(result), 0);
        cs_mac_resource_error = (uint16_t)CS_STARTUP_GET_NOT_FOUND;
        return 1;
    }

    /* The resident map must still be the one InitResources published. */
    uint32_t map_bytes = work->map_length;
    uint32_t map_end = system + CS_STARTUP_GET_MASTER_BYTES + map_bytes;
    if (map_bytes > CS_STARTUP_HEAP_END || map_end > heap.system_next ||
        (guest_long(GUEST(system)) & 0x00ffffffu) != system + CS_STARTUP_GET_MASTER_BYTES ||
        overlaps(frame, frame + frame_bytes, system, map_end))
        return 0;
    volatile uint8_t *record = GUEST(system + CS_STARTUP_GET_MASTER_BYTES + plan.record);
    if (guest_word(record) != plan.id || record[4] != plan.attributes) return 0;

    uint32_t existing = guest_long(record + 8);
    if (existing) {
        if (!cs_startup_get_resident(&heap, existing, plan.length) ||
            (guest_long(GUEST(existing)) & 0x00ffffffu) != existing + CS_STARTUP_GET_MASTER_BYTES)
            return 0;
        if (result) {
            put_guest_long(GUEST(result), existing);
            cs_mac_resource_error = 0;
        }
        return 1;
    }

    cs_startup_heap candidate = heap;
    cs_mm_reply reply;
    if (!cs_startup_get_allocate(&candidate, cs_startup_get_zone(plan.attributes, cs_mac_current_zone),
                                 cs_mac_application_limit, plan.length, &reply))
        return 0;
    if (reply.code) {
        if (!result) return 0;
        put_guest_long(GUEST(result), 0);
        cs_mac_resource_error = (uint16_t)reply.code;
        return 1;
    }
    uint32_t block = reply.value, block_end = block + cs_startup_get_extent(plan.length);
    if (overlaps(block, block_end, frame, frame + frame_bytes) ||
        (pc < 0x400000 && overlaps(block, block_end, pc & 0x1ffffu, (pc & 0x1ffffu) + 2u)))
        return 0;
    /* Verify pass first: a late read failure leaves even the free block untouched.
     * A copy-pass failure would mean the medium changed mid-call; it still stops
     * with nothing published, leaving only unreferenced free-heap bytes written. */
    if (!cs_startup_get_stream(work, &plan, 0, 0) ||
        !cs_startup_get_stream(work, &plan, get_sink, block))
        return 0;
    cs_mac_get_resource_publish(block, (uint32_t)(uintptr_t)record, result, &candidate);
    return 1;
}

uint32_t cs_mac_get_resource_request(uint32_t stack)
{
    uint32_t frame = file_parameter(stack, GET_FRAME_BYTES, 0, 0);
    if (!resource_context(frame, GET_FRAME_BYTES)) return 0;
    const volatile uint8_t *args = GUEST(frame);
    uint32_t pc = guest_long(args);
    if (!caller_pc_ok(pc)) return 0;
    return load_resource(frame, GET_FRAME_BYTES, pc, guest_long(args + 6), (int16_t)guest_word(args + 4),
                         frame + 10u);
}

/* InitFonts ($A8FE): PROCEDURE InitFonts. Frame at the original SP: the return PC. */
uint32_t cs_mac_init_fonts_request(uint32_t stack)
{
    uint32_t frame = file_parameter(stack, CS_STARTUP_INIT_FONTS_FRAME_BYTES, 0, 0);
    if (!resource_context(frame, CS_STARTUP_INIT_FONTS_FRAME_BYTES)) return 0;
    uint32_t pc = guest_long(GUEST(frame));
    if (!caller_pc_ok(pc)) return 0;
    return load_resource(frame, CS_STARTUP_INIT_FONTS_FRAME_BYTES, pc, CS_STARTUP_FONT_TYPE,
                         CS_STARTUP_SYSTEM_FONT_ID, 0);
}

/* SysError ($A9C9): the code is in D0.W (the upper word is ignored). The startup profile accepts only the
 * greeting and draws nothing; the call changes no guest state. Anything else stops the profile. */
uint32_t cs_mac_sys_error_request(uint32_t stack, uint32_t code)
{
    uint32_t frame = file_parameter(stack, CS_STARTUP_SYS_ERROR_FRAME_BYTES, 0, 0);
    if (!frame || (code & 0xffffu) != CS_STARTUP_SYS_ERROR_GREETING) return 0;
    return (uint32_t)caller_pc_ok(guest_long(GUEST(frame)));
}

uint32_t cs_mac_trap_get_value(uint32_t number)
{
    uint32_t target;
    return cs_trap_get(&phase.traps,(uint16_t)number,&target)==CS_TRAP_OK?target:0;
}

int cs_mac_trap_set_value(uint32_t number,uint32_t address)
{
    return cs_trap_set(&phase.traps,(uint16_t)number,address)==CS_TRAP_OK;
}

/* ROM bridge; all selected logical addresses are backed by physical RAM
 * in this 128K post-overlay configuration. UINT32_MAX is a contract fault. */
uint32_t cs_mac_allocate_startup_ptr(uint32_t size, uint32_t word)
{
    cs_mm_reply reply;
    const int handle = (word & 0xf9ffu) == 0xa122u;
    if (!(handle ? cs_startup_new_handle(&heap, cs_mac_current_zone, cs_mac_application_limit,
                       (uint16_t)word, size, &reply)
                 : cs_startup_new_ptr(&heap, cs_mac_current_zone, cs_mac_application_limit,
                       (uint16_t)word, size, &reply)))
        return UINT32_MAX;
    if (reply.code == CS_MM_NO_ERROR) {
        /* A handle's four-byte master pointer precedes its payload. */
        const uint32_t base = reply.value + (handle ? CS_STARTUP_HANDLE_MASTER_BYTES : 0u);
        if (handle)
            put_guest_long((volatile uint8_t *)(uintptr_t)reply.value, base);
        if (word & 0x0200u) {
            volatile uint8_t *payload = (volatile uint8_t *)(uintptr_t)base;
            for (uint32_t i = 0; i < size; ++i)
                payload[i] = 0;
        }
    }
    cs_mac_memory_error = reply.code;
    return reply.value;
}

/* SPEC-0162, called by the InitApplZone stub: discard the application zone, make it current. */
void cs_mac_reset_application_zone(void)
{
    cs_startup_init_appl_zone(&heap);
    cs_mac_current_zone = CS_STARTUP_APP_ZONE;
    cs_mac_memory_error = 0;
}

int cs_mac_load_startup_disk(void)
{
    volatile uint8_t *const boot = (volatile uint8_t *)(uintptr_t)0x8000;
    volatile uint8_t *const globals = (volatile uint8_t *)(uintptr_t)CS_MAC128K_GLOBALS_BASE;

    if (!cs_mac_startup_floppy_bind(&floppy, &disk) ||
        cs_mac_boot_header_read(&disk, &phase.load.sectors, &phase.load.header) != CS_MAC_BOOT_OK ||
        !cs_mac128k_seed_floppy_startup_globals(globals, CS_MAC128K_GLOBALS_BYTES))
        return 0;

    for (unsigned i = 0; i < sizeof phase.load.sectors.area; ++i)
        boot[i] = phase.load.sectors.area[i];
    static const cs_trap_config config={0x400000UL,0x1000,0x11000UL,
        (uint32_t)(uintptr_t)cs_mac_get_trap_address,(uint32_t)(uintptr_t)cs_mac_set_trap_address,
        (uint32_t)(uintptr_t)cs_mac_startup_stop};
    cs_startup_heap_globals(globals);
    cs_startup_heap_init(&heap);
    cs_mac_default_vcb = 0;
    cs_mac_vcb_flags = 0;
    cs_mac_vcb_head = 0;
    cs_mac_vcb_tail = 0;
    cs_mac_top_map = 0;
    cs_mac_system_map_handle = 0;
    cs_mac_system_ref = 0;
    cs_mac_current_ref = 0;
    cs_mac_jhide_cursor = (uint32_t)(uintptr_t)cs_mac_hide_cursor_level;
    cs_mac_jscrn_size = (uint32_t)(uintptr_t)cs_mac_screen_size;
    cs_mac_jshow_cursor = (uint32_t)(uintptr_t)cs_mac_show_cursor_level;
    cs_mac_cursor_level = -1;
    return cs_trap_init(&phase.traps,&config)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0,(uint32_t)(uintptr_t)cs_mac_open)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x0a,(uint32_t)(uintptr_t)cs_mac_open_rf)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x11,(uint32_t)(uintptr_t)cs_mac_get_eof)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x01,(uint32_t)(uintptr_t)cs_mac_close)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x195,(uint32_t)(uintptr_t)cs_mac_init_resources)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x1a0,(uint32_t)(uintptr_t)cs_mac_get_resource)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x0fe,(uint32_t)(uintptr_t)cs_mac_init_fonts)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x1c9,(uint32_t)(uintptr_t)cs_mac_sys_error)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x1e,(uint32_t)(uintptr_t)cs_mac_new_ptr)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x22,(uint32_t)(uintptr_t)cs_mac_new_handle)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x57,(uint32_t)(uintptr_t)cs_mac_set_appl_base)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x2c,(uint32_t)(uintptr_t)cs_mac_init_appl_zone)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x0f,(uint32_t)(uintptr_t)cs_mac_mount_vol)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x2e,(uint32_t)(uintptr_t)cs_mac_block_move)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x52,(uint32_t)(uintptr_t)cs_mac_hide_cursor)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x53,(uint32_t)(uintptr_t)cs_mac_show_cursor)==CS_TRAP_OK;
}
