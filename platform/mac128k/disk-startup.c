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
#include "../../personality/system1/startup-launch.h"
#include "../../personality/system1/startup-quickdraw.h"
#include "../../personality/system1/startup-window.h"
#include "../../personality/system1/startup-zone.h"
#include "../../personality/system1/startup-scrap.h"
#include "../../personality/system1/startup-font.h"
#include "../../personality/system1/startup-menu.h"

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
/* One allocator reply shared by the services that allocate (one at a time, never nested): a local would cost each of their
 * C frames twelve bytes of the startup stack bound. */
static cs_mm_reply shared_reply __attribute__((section(".map_work"), aligned(2)));
/* After InitResources succeeds it never runs again, so GetResource owns map_work[0] (the cached raw
 * map) and map_work[1] (disk staging) from then on. */
/* GetResource's state, then four bytes the ROM never touches. The ROM's variables begin at $B00, which is inside the
 * Window Manager's published low-memory globals: MBarHeight ($BAA, SPEC-0174) belongs to the guest. This object is the
 * only one in .data, which the linker script places first, so the ROM's other variables begin at $BAC. It is
 * written zero, as .bss would be, and reset copies it from the image before anything runs. */
static struct { cs_startup_get_work work; uint8_t guest_mbar[4]; } get_block __attribute__((section(".data")));
#define get_state get_block.work
static uint8_t get_ready;
extern uint8_t __map_work_end[];
/* The application file's resource fork and lookup state (SPEC-0169). They live beside the map buffers, which the
 * reset code does not clear, so Launch resets both before first use; `launched` is in ordinary BSS. */
static struct {
    cs_startup_fork_slot fork;
    cs_startup_get_work work;
} finder __attribute__((section(".map_work"), aligned(2)));
static uint8_t launched;
/* The register state the assembly entry loads once Launch has prepared the application. */
volatile uint32_t cs_mac_launch_a5 __attribute__((section(".map_work"), aligned(2)));
volatile uint32_t cs_mac_launch_sp __attribute__((section(".map_work"), aligned(2)));
volatile uint32_t cs_mac_launch_entry __attribute__((section(".map_work"), aligned(2)));
/* What a later _LoadSeg needs of the launched application: its resident map's data and its jump table's length. */
volatile uint32_t cs_mac_launch_map __attribute__((section(".map_work"), aligned(2)));
volatile uint32_t cs_mac_launch_jump_bytes __attribute__((section(".map_work"), aligned(2)));
extern void cs_mac_launch(void);
extern void cs_mac_launch_exit(void);
extern void cs_mac_load_seg(void);
extern void cs_mac_init_graf(void);
extern void cs_mac_init_windows(void);
extern void cs_mac_init_menus(void);
extern void cs_mac_get_menu(void);
extern void cs_mac_insert_menu(void);
extern const uint32_t cs_mac_menu_proc;
extern void cs_mac_info_scrap(void);
extern void cs_mac_zero_scrap(void);
extern void cs_mac_more_masters(void);
extern void cs_mac_set_appl_limit(void);
extern void cs_mac_dispos_handle(void);
extern void cs_mac_te_init(void);
extern void cs_mac_te_new(void);
extern void cs_mac_init_dialogs(void);
extern void cs_mac_init_all_packs(void);
extern void cs_mac_get_cursor(void);
extern void cs_mac_set_cursor(void);
extern void cs_mac_get_next_event(void);
extern void cs_mac_get_wmgr_port(void);
extern void cs_mac_open_port(void);
extern void cs_mac_set_port(void);
extern void cs_mac_get_port(void);
extern void cs_mac_new_rgn(void);
extern void cs_mac_rect_rgn(void);
extern void cs_mac_set_rect_rgn(void);
extern void cs_mac_text_font(void);
extern void cs_mac_text_face(void);
extern void cs_mac_text_mode(void);
extern void cs_mac_text_size(void);
extern void cs_mac_char_width(void);

extern void cs_mac_get_trap_address(void);
extern void cs_mac_set_trap_address(void);
extern void cs_mac_startup_stop(void);
extern void cs_mac_new_ptr(void);
extern void cs_mac_set_appl_base(void);
extern void cs_mac_init_appl_zone(void);
extern void cs_mac_rdrvr_install(void);
extern void cs_mac_flush_events(void);
extern void cs_mac_new_ptr_clear(void);
extern void cs_mac_new_ptr_sys(void);
extern void cs_mac_new_ptr_sys_clear(void);
extern void cs_mac_new_handle(void);
extern void cs_mac_new_handle_clear(void);
extern void cs_mac_new_handle_sys(void);
extern void cs_mac_new_handle_sys_clear(void);
extern void cs_mac_compact_mem(void);
extern void cs_mac_compact_mem_sys(void);
extern void cs_mac_mount_vol(void);
extern void cs_mac_open(void);
extern void cs_mac_open_rf(void), cs_mac_get_eof(void), cs_mac_close(void), cs_mac_get_file_info(void);
extern void cs_mac_init_resources(void);
extern void cs_mac_get_resource(void);
extern void cs_mac_release_resource(void);
extern void cs_mac_detach_resource(void);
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
extern volatile uint32_t cs_mac_te_scrap_length, cs_mac_te_scrap_handle;
extern volatile uint32_t cs_mac_menu_list;
extern volatile uint8_t cs_mac_current_cursor[68];
extern const uint8_t cs_mac_system_filename[20];

uint32_t cs_mac_trap_target(uint32_t word)
{
    uint32_t target;
    int new_ptr = (word & 0xf9ffu) == 0xa11eu;
    int new_handle = (word & 0xf9ffu) == 0xa122u;
    int compact_mem = word == 0xa04cu || word == 0xa44cu;
    int cursor = word == 0xa852u || word == 0xa853u;
    int init_resources = word == 0xa995u;
    int get_resource = word == 0xa9a0u;
    int release_resource = word == 0xa9a3u;
    int detach_resource = word == 0xa992u;
    int init_fonts = word == 0xa8feu;
    int sys_error = word == 0xa9c9u;
    int launch = word == 0xa9f2u;
    int load_seg = word == 0xa9f0u;
    int init_graf = word == 0xa86eu;
    int init_windows = word == 0xa912u;
    int init_menus = word == 0xa930u;
    int get_menu = word == 0xa9bfu;
    int insert_menu = word == 0xa935u;
    int more_masters = word == 0xa036u;
    int set_appl_limit = word == 0xa02du;
    int dispos_handle = word == 0xa023u;
    int info_scrap = word == 0xa9f9u;
    int zero_scrap = word == 0xa9fcu;
    int te_init = word == 0xa9ccu;
    int te_new = word == 0xa9d2u;
    int init_dialogs = word == 0xa97bu;
    int init_all_packs = word == 0xa9e6u;
    int get_cursor = word == 0xa9b9u;
    int set_cursor = word == 0xa851u;
    int event = word == 0xa970u || word == 0xa971u;
    int get_wmgr_port = word == 0xa910u;
    int open_port = word == 0xa86fu;
    int set_port = word == 0xa873u;
    int get_port = word == 0xa874u;
    int new_rgn = word == 0xa8d8u;
    int rect_rgn = word == 0xa8dfu;
    int set_rect_rgn = word == 0xa8deu;
    int text_font = word == 0xa887u;
    int text_face = word == 0xa888u;
    int text_mode = word == 0xa889u;
    int text_size = word == 0xa88au;
    int char_width = word == 0xa88du;
    int toolbox = init_resources || get_resource || release_resource || detach_resource || init_fonts || sys_error ||
        launch || load_seg || init_graf || init_windows || init_menus || get_menu || insert_menu ||
        info_scrap || zero_scrap || te_init || te_new ||
        init_dialogs || init_all_packs || get_cursor || set_cursor || event || get_wmgr_port || open_port ||
        set_port || get_port || new_rgn || rect_rgn || set_rect_rgn || text_font || text_face || text_mode ||
        text_size || char_width;
    if(((word&0xfe00u)!=0xa000u && !new_ptr && !new_handle && !compact_mem && !cursor && !toolbox) ||
        cs_trap_get(&phase.traps,(uint16_t)(word & (toolbox ? 0x1ffu : 0xffu)),&target)!=CS_TRAP_OK)
        return 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_init_resources)
        return init_resources ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_get_resource)
        return get_resource ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_release_resource)
        return release_resource ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_detach_resource)
        return detach_resource ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_init_fonts)
        return init_fonts ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_sys_error)
        return sys_error ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_launch)
        return launch ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_load_seg)
        return load_seg ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_init_graf)
        return init_graf ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_init_windows)
        return init_windows ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_init_menus)
        return init_menus ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_get_menu)
        return get_menu ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_insert_menu)
        return insert_menu ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_info_scrap)
        return info_scrap ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_zero_scrap)
        return zero_scrap ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_te_init)
        return te_init ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_te_new)
        return te_new ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_init_dialogs)
        return init_dialogs ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_init_all_packs)
        return init_all_packs ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_get_cursor)
        return get_cursor ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_set_cursor)
        return set_cursor ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_get_next_event)
        return event ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_get_wmgr_port)
        return get_wmgr_port ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_open_port)
        return open_port ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_set_port)
        return set_port ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_get_port)
        return get_port ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_new_rgn)
        return new_rgn ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_rect_rgn)
        return rect_rgn ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_set_rect_rgn)
        return set_rect_rgn ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_text_font)
        return text_font ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_text_face)
        return text_face ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_text_mode)
        return text_mode ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_text_size)
        return text_size ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_char_width)
        return char_width ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_more_masters)
        return more_masters ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_set_appl_limit)
        return set_appl_limit ? target : 0;
    if (target == (uint32_t)(uintptr_t)cs_mac_dispos_handle)
        return dispos_handle ? target : 0;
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
    if(target==(uint32_t)(uintptr_t)cs_mac_compact_mem) {
        if (!compact_mem) return 0;
        return word == 0xa44cu ? (uint32_t)(uintptr_t)cs_mac_compact_mem_sys : target;
    }
    if(target==phase.traps.config.get_token)
        return word==0xa146u || word==0xa046u?target:0;
    if(target==phase.traps.config.set_token)return word==0xa047u?target:0;
    if(target==(uint32_t)(uintptr_t)cs_mac_open)return word==0xa000u?target:0;
    if(target==(uint32_t)(uintptr_t)cs_mac_open_rf)return word==0xa00au?target:0;
    if(target==(uint32_t)(uintptr_t)cs_mac_get_eof)return word==0xa011u?target:0;
    if(target==(uint32_t)(uintptr_t)cs_mac_close)return word==0xa001u?target:0;
    if(target==(uint32_t)(uintptr_t)cs_mac_get_file_info)return word==0xa00cu?target:0;
    if(target==(uint32_t)(uintptr_t)cs_mac_mount_vol)return word==0xa00fu?target:0;
    if(target==(uint32_t)(uintptr_t)cs_mac_block_move)return word==0xa02eu?target:0;
    if(target==(uint32_t)(uintptr_t)cs_mac_set_appl_base)return word==0xa057u?target:0;
    if(target==(uint32_t)(uintptr_t)cs_mac_init_appl_zone)return word==0xa02cu?target:0;
    if(target==(uint32_t)(uintptr_t)cs_mac_rdrvr_install)return word==0xa04fu?target:0;
    if(target==(uint32_t)(uintptr_t)cs_mac_flush_events)return word==0xa032u?target:0;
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

/* GetFileInfo by name (SPEC-0167): the shared core fills fifty bytes that are copied over ioFlAttrib through
 * ioFlMdDat only after every check has passed; a deferral writes nothing and stops through the wrapper. */
int32_t cs_mac_get_file_info_request(uint32_t parameter, uint32_t stack_low, uint32_t stack_high)
{
    uint32_t pb = file_parameter(parameter, 80, stack_low, stack_high);
    if (!pb) return CS_STARTUP_OPEN_DEFER;
    uint32_t logical_name = *(const volatile uint32_t *)(uintptr_t)(pb + 18);
    if (!file_ram_span(logical_name, 1, stack_low, stack_high))
        return CS_STARTUP_OPEN_DEFER;
    const uint8_t *name = (const uint8_t *)(uintptr_t)(logical_name & UINT32_C(0x1ffff));
    unsigned length = name[0];
    if (!file_ram_span(logical_name, 1u + length, stack_low, stack_high))
        return CS_STARTUP_OPEN_DEFER;
    uint8_t info[CS_STARTUP_FILE_INFO_BYTES];
    int32_t status = cs_startup_get_file_info(online_vcb ? &volume : NULL, &mount_work, name + 1, length,
        *(const volatile int16_t *)(uintptr_t)(pb + 22), *(const volatile uint8_t *)(uintptr_t)(pb + 26),
        *(const volatile int16_t *)(uintptr_t)(pb + 28), &resource_fork, &data_fork, &fork_candidate.entry, info);
    if (status == CS_STARTUP_OPEN_DEFER) return status;
    if (!status)
        for (unsigned i = 0; i < sizeof info; ++i)
            *(volatile uint8_t *)(uintptr_t)(pb + 30 + i) = info[i];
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
        begin < CS_STARTUP_SYS_ZONE + CS_MM_CELL_BYTES || begin >= CS_STARTUP_SYS_LIMIT)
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

static void put_guest_word(volatile uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)(value >> 8);
    p[1] = (uint8_t)value;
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

/* The same context once an application is running (SPEC-0172 Q3): the application's resident map is on top of the
 * System map and CurMap names the application's file. InitFonts accepts it only through the application map's absence
 * check below. GetResource and DetachResource search the application map first
 * (SPEC-0177 and SPEC-0197). Release still requires the plain context. */
#define LAUNCH_REFERENCE 62u    /* the third file-control-block position: 2 (System), 32 (data fork), 62 (this file) */
static int resource_chain_context(uint32_t frame, uint32_t frame_bytes)
{
    uint32_t system = cs_mac_system_map_handle, application = cs_mac_launch_map - CS_STARTUP_GET_MASTER_BYTES;
    return launched && frame && online_vcb && resource_fork.reference && system && !(system & 1u) &&
        system >= CS_STARTUP_SYS_ZONE + CS_MM_CELL_BYTES && cs_mac_system_ref == resource_fork.reference &&
        cs_mac_launch_map && cs_mac_top_map == application && cs_mac_current_ref == LAUNCH_REFERENCE &&
        finder.fork.reference == LAUNCH_REFERENCE && finder.work.ready &&
        guest_long(GUEST(cs_mac_launch_map + 16u)) == system && cs_mac_resource_load &&
        !overlaps(frame, frame + frame_bytes, CS_RM_TOP_MAP, CS_RM_ERROR + 2u) &&
        !overlaps(frame, frame + frame_bytes, application, cs_mac_launch_map + finder.work.map_length);
}

/* True when the application's map has no resource of this type and ID (the search would fall through to the System
 * map). A resource there, or anything the lookup cannot decide, answers false. */
static cs_get_plan chain_plan __attribute__((section(".map_work"), aligned(2)));   /* scratch: application_lacks never reads it */
static int application_lacks(uint32_t type, int16_t id)
{
    return cs_startup_get_locate(&finder.work, &volume, &mount_work, &finder.fork, (uint8_t *)(uintptr_t)cs_mac_launch_map,
                                 finder.work.map_length, finder.work.staging, finder.work.staging_capacity, type, id,
                                 &chain_plan) == CS_GET_ABSENT;
}

static int caller_pc_ok(uint32_t pc)
{
    return !(pc & 1u) && (pc < 0x400000 ? file_ram_span(pc, 2, 0, 0) : pc < 0x410000);
}

/* Look up (type, id), load it unless it is already resident, and publish.
 * result != 0 serves GetResource: an absent resource or a failed allocation
 * leaves NIL and an error for the caller, and 1 is returned. result == 0 serves
 * InitFonts, which has nowhere to report either, so both stop the profile.
 * `application` (SPEC-0177, GetResource once an application runs) searches the application's resident map first and
 * serves what it holds from the application's file; a type and ID it lacks fall through to the System map, which is
 * the same call with `application` zero. `system` below names the map the call is served from.
 * Returns 1 once the call is complete; 0 stops the profile with no guest byte,
 * handle slot, heap cursor or global changed. */
static uint32_t load_resource(uint32_t frame, uint32_t frame_bytes, uint32_t pc, uint32_t type, int16_t id,
                              uint32_t result, int application)
{
    uint32_t system = application ? cs_mac_launch_map - CS_STARTUP_GET_MASTER_BYTES : cs_mac_system_map_handle;
    cs_startup_get_work *work = application ? &finder.work : &get_state;
    if (!application && !get_ready) {
        cs_startup_get_reset(work);
        get_ready = 1;
    }
    cs_get_plan *const plan = &chain_plan;      /* scratch shared with application_lacks; no use outlives the recursive call */
    cs_get_outcome found = application
        ? cs_startup_get_locate(work, &volume, &mount_work, &finder.fork, (uint8_t *)(uintptr_t)cs_mac_launch_map,
                                work->map_length, work->staging, work->staging_capacity, type, id, plan)
        : cs_startup_get_locate(work, &volume, &mount_work, &resource_fork,
                                map_work[0], sizeof map_work[0], map_work[1], sizeof map_work[1], type, id, plan);
    if (found == CS_GET_STOP) return 0;
    if (application && found == CS_GET_ABSENT) return load_resource(frame, frame_bytes, pc, type, id, result, 0);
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
    volatile uint8_t *record = GUEST(system + CS_STARTUP_GET_MASTER_BYTES + plan->record);
    if (guest_word(record) != plan->id || record[4] != plan->attributes) return 0;

    uint32_t existing = guest_long(record + 8);
    if (existing) {
        if (!cs_startup_get_resident(&heap, existing, plan->length) ||
            (guest_long(GUEST(existing)) & 0x00ffffffu) != existing + CS_STARTUP_GET_MASTER_BYTES)
            return 0;
        if (result) {
            put_guest_long(GUEST(result), existing);
            cs_mac_resource_error = 0;
        }
        return 1;
    }

    cs_startup_heap candidate = heap;
    cs_mm_reply *const reply = &shared_reply;
    if (!cs_startup_get_allocate(&candidate, cs_startup_get_zone(plan->attributes, cs_mac_current_zone),
                                 cs_mac_application_limit, plan->length, reply))
        return 0;
    if (reply->code) {
        if (!result) return 0;
        put_guest_long(GUEST(result), 0);
        cs_mac_resource_error = (uint16_t)reply->code;
        return 1;
    }
    uint32_t block = reply->value, block_end = block + cs_startup_get_extent(plan->length);
    if (overlaps(block, block_end, frame, frame + frame_bytes) ||
        (pc < 0x400000 && overlaps(block, block_end, pc & 0x1ffffu, (pc & 0x1ffffu) + 2u)))
        return 0;
    /* Verify pass first: a late read failure leaves even the free block untouched.
     * A copy-pass failure would mean the medium changed mid-call; it still stops
     * with nothing published, leaving only unreferenced free-heap bytes written. */
    if (!cs_startup_get_stream(work, plan, 0, 0) ||
        !cs_startup_get_stream(work, plan, get_sink, block))
        return 0;
    cs_mac_get_resource_publish(block, (uint32_t)(uintptr_t)record, result, &candidate);
    return 1;
}

uint32_t cs_mac_get_resource_request(uint32_t stack)
{
    uint32_t frame = file_parameter(stack, GET_FRAME_BYTES, 0, 0);
    const int chain = !resource_context(frame, GET_FRAME_BYTES);   /* an application is running: its map comes first */
    if (chain && !resource_chain_context(frame, GET_FRAME_BYTES)) return 0;
    const volatile uint8_t *args = GUEST(frame);
    uint32_t pc = guest_long(args);
    if (!caller_pc_ok(pc)) return 0;
    return load_resource(frame, GET_FRAME_BYTES, pc, guest_long(args + 6), (int16_t)guest_word(args + 4),
                         frame + 10u, chain);
}

/* GetCursor ($A9B9, SPEC-0185): FUNCTION GetCursor(cursorID: INTEGER): CursHandle. Frame at the original SP: the return
 * address (4), the cursor ID (2) and the four-byte result slot. Apple's Toolbox Utilities reference says it returns a
 * handle to the cursor having the given resource ID, reading it into memory if necessary, and NIL when the resource cannot
 * be read. That is GetResource of type 'CURS' (SPEC-0157, SPEC-0177): the same resource chain, handle, zone and ResErr
 * rules apply, and the same refusals stop the profile with no guest byte changed. */
#define CURSOR_TYPE UINT32_C(0x43555253)
#define GET_CURSOR_FRAME_BYTES 10u
uint32_t cs_mac_get_cursor_request(uint32_t stack)
{
    uint32_t frame = file_parameter(stack, GET_CURSOR_FRAME_BYTES, 0, 0);
    const int chain = !resource_context(frame, GET_CURSOR_FRAME_BYTES);
    if (chain && !resource_chain_context(frame, GET_CURSOR_FRAME_BYTES)) return 0;
    const volatile uint8_t *args = GUEST(frame);
    uint32_t pc = guest_long(args);
    if (!caller_pc_ok(pc)) return 0;
    return load_resource(frame, GET_CURSOR_FRAME_BYTES, pc, CURSOR_TYPE, (int16_t)guest_word(args + 4), frame + 6u, chain);
}

/* ReleaseResource ($A9A3, SPEC-0164) and DetachResource ($A992, SPEC-0165): PROCEDURE f(theResource: Handle). Frame
 * at the original SP: return PC (4) and the handle (4). A handle that is not one of the resident map's resource
 * handles does nothing and sets ResErr to resNotFound. Release sets a resource handle's master pointer to NIL (the
 * bump allocator never frees); Detach sets the map record's handle to NIL and keeps the master pointer. Either way
 * ResErr is zero. */
#define RELEASE_FRAME_BYTES 8u
typedef struct {uint32_t handle, map, record;} release_search;
static int release_visit(void *context, uint32_t record)
{
    release_search *search = context;
    if (guest_long(GUEST(search->map + CS_STARTUP_GET_MASTER_BYTES + record + 8u)) != search->handle) return 0;
    search->record = record;
    return 1;
}

/* Match the live handle in this map. The cached map supplies only the
 * reference offsets. A bad map must never fall through to a different one. */
static cs_get_outcome find_owner(release_search *search, uint32_t frame, int application)
{
    const cs_startup_get_work *work = application ? &finder.work : &get_state;
    if (!application && (!get_ready || !work->ready)) return CS_GET_ABSENT;
    uint32_t map = application ? cs_mac_launch_map - CS_STARTUP_GET_MASTER_BYTES : cs_mac_system_map_handle;
    uint32_t data = map + CS_STARTUP_GET_MASTER_BYTES;
    if (!work->ready || work->map_length < 30u || work->map_length > CS_STARTUP_HEAP_END ||
        data + work->map_length > heap.system_next ||
        (application && (uint32_t)(uintptr_t)work->map != data) ||
        (guest_long(GUEST(map)) & 0x00ffffffu) != data ||
        overlaps(frame, frame + RELEASE_FRAME_BYTES, map, data + work->map_length))
        return CS_GET_STOP;
    search->map = map;
    return search->handle ? cs_startup_get_find_record(work, release_visit, search) : CS_GET_ABSENT;
}

static uint32_t release_or_detach(uint32_t stack, int detach)
{
    uint32_t frame = file_parameter(stack, RELEASE_FRAME_BYTES, 0, 0);
    const int chain = !resource_context(frame, RELEASE_FRAME_BYTES);
    if (chain && (!detach || !resource_chain_context(frame, RELEASE_FRAME_BYTES))) return 0;
    const volatile uint8_t *args = GUEST(frame);
    uint32_t pc = guest_long(args), handle = guest_long(args + 4);
    if (!caller_pc_ok(pc)) return 0;
    release_search search = {handle, 0, 0};
    cs_get_outcome found = find_owner(&search, frame, chain);
    if (chain && found == CS_GET_ABSENT) found = find_owner(&search, frame, 0);
    if (found == CS_GET_STOP) return 0;
    if (found == CS_GET_ABSENT) {
        cs_mac_resource_error = (uint16_t)CS_STARTUP_GET_NOT_FOUND;
        return 1;
    }
    if (!cs_startup_get_handle_inside(&heap, handle)) return 0;
    uint32_t master = guest_long(GUEST(handle));
    uint32_t clear = detach ? search.map + CS_STARTUP_GET_MASTER_BYTES + search.record + 8u : handle;
    if ((master != 0 && (master & 0x00ffffffu) != handle + CS_STARTUP_GET_MASTER_BYTES) ||
        overlaps(clear, clear + CS_STARTUP_GET_MASTER_BYTES, frame, frame + RELEASE_FRAME_BYTES) ||
        (pc < 0x400000 && overlaps(clear, clear + CS_STARTUP_GET_MASTER_BYTES, pc & 0x1ffffu, (pc & 0x1ffffu) + 2u)))
        return 0;
    put_guest_long(GUEST(clear), 0);
    cs_mac_resource_error = 0;
    return 1;
}

uint32_t cs_mac_release_resource_request(uint32_t stack) { return release_or_detach(stack, 0); }
uint32_t cs_mac_detach_resource_request(uint32_t stack) { return release_or_detach(stack, 1); }

/* InitFonts ($A8FE): PROCEDURE InitFonts. Frame at the original SP: the return PC. */
static uint8_t application_fonts_ready;
uint32_t cs_mac_init_fonts_request(uint32_t stack)
{
    uint32_t frame = file_parameter(stack, CS_STARTUP_INIT_FONTS_FRAME_BYTES, 0, 0);
    if (!resource_context(frame, CS_STARTUP_INIT_FONTS_FRAME_BYTES) &&
        !(resource_chain_context(frame, CS_STARTUP_INIT_FONTS_FRAME_BYTES) &&
          application_lacks(CS_STARTUP_FONT_TYPE, CS_STARTUP_SYSTEM_FONT_ID)))
        return 0;
    uint32_t pc = guest_long(GUEST(frame));
    if (!caller_pc_ok(pc)) return 0;
    if (!load_resource(frame, CS_STARTUP_INIT_FONTS_FRAME_BYTES, pc, CS_STARTUP_FONT_TYPE,
                       CS_STARTUP_SYSTEM_FONT_ID, 0, 0)) return 0;
    if (launched) application_fonts_ready = 1;
    return 1;
}

/* SysError ($A9C9): the code is in D0.W (the upper word is ignored). The startup profile accepts only the
 * greeting and draws nothing; the call changes no guest state. Anything else stops the profile. */
uint32_t cs_mac_sys_error_request(uint32_t stack, uint32_t code)
{
    uint32_t frame = file_parameter(stack, CS_STARTUP_SYS_ERROR_FRAME_BYTES, 0, 0);
    if (!frame || (code & 0xffffu) != CS_STARTUP_SYS_ERROR_GREETING) return 0;
    return (uint32_t)caller_pc_ok(guest_long(GUEST(frame)));
}

/* Launch ($A9F2, SPEC-0169): A0 points at the launch parameter block, a pointer to the application's name and a
 * parameter word. The stack holds the return PC only, and a successful call never returns: the shared core builds the
 * application's world and this request only publishes the new register state for the assembly entry to load.
 * Anything else stops the profile with no guest change. */
#define LAUNCH_BLOCK_BYTES 6u
static cs_launch_in launch_in __attribute__((section(".map_work"), aligned(2)));
static cs_launch_out launch_out __attribute__((section(".map_work"), aligned(2)));
uint32_t cs_mac_launch_request(uint32_t stack, uint32_t block)
{
    uint32_t frame = file_parameter(stack, 4, 0, 0);
    if (launched || !frame || !resource_context(frame, 4)) return 0;
    uint32_t pc = guest_long(GUEST(frame));
    if (!caller_pc_ok(pc)) return 0;
    uint32_t pb = file_parameter(block, LAUNCH_BLOCK_BYTES, frame, frame + 4);
    if (!pb) return 0;
    uint32_t logical_name = guest_long(GUEST(pb));
    if (guest_word(GUEST(pb + 4)) != 0 || !file_ram_span(logical_name, 1, frame, frame + 4)) return 0;
    const uint8_t *name = (const uint8_t *)(uintptr_t)(logical_name & UINT32_C(0x1ffff));
    unsigned length = name[0];
    if (!file_ram_span(logical_name, 1u + length, frame, frame + 4)) return 0;

    cs_launch_in *const pin = &launch_in;     /* scratch beside the resource buffers keeps this frame small */
    uint8_t *bytes = (uint8_t *)pin;
    for (unsigned i = 0; i < sizeof launch_in; ++i) bytes[i] = 0;
    pin->ram = 0;
    pin->volume = &volume; pin->scratch = &mount_work;
    pin->fork = &finder.fork; pin->work = &finder.work;
    pin->staging = map_work[1]; pin->staging_capacity = sizeof map_work[1];
    pin->name = name + 1; pin->name_length = length;
    pin->heap = heap;
    pin->application_limit = cs_mac_application_limit;
    pin->top = CS_STARTUP_HEAP_END;
    pin->system_map = cs_mac_system_map_handle;
    pin->reference = LAUNCH_REFERENCE;
    pin->return_address = (uint32_t)(uintptr_t)cs_mac_launch_exit;
    pin->keep[0][0] = frame; pin->keep[0][1] = frame + 4;
    pin->keep[1][0] = pb; pin->keep[1][1] = pb + LAUNCH_BLOCK_BYTES;
    pin->keep[2][0] = logical_name & UINT32_C(0x1ffff); pin->keep[2][1] = (logical_name & UINT32_C(0x1ffff)) + 1u + length;
    if (pc < 0x400000) { pin->keep[3][0] = pc & 0x1ffffu; pin->keep[3][1] = (pc & 0x1ffffu) + 2u; }
    cs_startup_get_reset(&finder.work);
    finder.fork.reference = 0;
    cs_launch_out *const pout = &launch_out;
    if (cs_launch_prepare(pin, pout) != CS_LAUNCH_OK) return 0;
    heap = pout->heap;
    cs_mac_current_zone = CS_STARTUP_APP_ZONE;
    cs_mac_launch_a5 = pout->a5;
    cs_mac_launch_sp = pout->sp;
    cs_mac_launch_entry = pout->entry;
    cs_mac_launch_map = pout->map_handle + CS_STARTUP_GET_MASTER_BYTES;
    cs_mac_launch_jump_bytes = pout->jump_bytes;
    launched = 1;
    return 1;
}

/* InitGraf ($A86E, SPEC-0172): PROCEDURE InitGraf(globalPtr: Ptr). The frame at the original SP is the return PC and
 * the pointer to thePort; `a5` is the application's A5 register. The shared core stores the QuickDraw globals below
 * the pointer and the pointer itself at A5 (the A5 world's first cell). The call is served only for a launched
 * application whose A5 is the published CurrentA5, and anything else stops the profile with no guest change. */
#define INIT_GRAF_FRAME_BYTES 8u
#define LOW_SCRN_BASE 0x824u
static cs_quickdraw_in init_graf_in __attribute__((section(".map_work"), aligned(2)));
uint32_t cs_mac_init_graf_request(uint32_t stack, uint32_t a5)
{
    uint32_t frame = file_parameter(stack, INIT_GRAF_FRAME_BYTES, 0, 0);
    if (!launched || !frame || a5 != guest_long(GUEST(CS_LG_CURRENT_A5)) || !caller_pc_ok(guest_long(GUEST(frame))))
        return 0;
    cs_quickdraw_in *in = &init_graf_in;    /* scratch beside the resource buffers: every field is set here */
    in->ram = 0;
    in->global_ptr = guest_long(GUEST(frame + 4));
    in->a5 = a5;
    in->base = guest_long(GUEST(CS_LG_CUR_STACK_BASE));
    in->top = CS_STARTUP_HEAP_END;
    in->screen_base = guest_long(GUEST(LOW_SCRN_BASE));
    in->keep[0][0] = frame; in->keep[0][1] = frame + INIT_GRAF_FRAME_BYTES;
    in->keep[1][0] = 0; in->keep[1][1] = 0;
    return (uint32_t)(cs_quickdraw_init(in) == CS_QD_OK);
}

/* InitWindows ($A912, SPEC-0174): PROCEDURE InitWindows. The frame is the return PC. The call is served once, for a
 * launched application that has already called InitGraf (the pointer at CurrentA5 leads to the screen's QuickDraw
 * record). The Window Manager port and three region handles come from the system zone, the shared core fills them
 * and paints the placeholder desktop, and only then does the allocator cursor advance: any refusal stops the profile
 * with no guest change and an untouched heap. Scratch lives beside the resource buffers to keep the C frame small. */
#define INIT_WINDOWS_FRAME_BYTES 4u
#define QD_SCREEN_BITS (-122)
static cs_window_in windows_in __attribute__((section(".map_work"), aligned(2)));
static cs_startup_heap windows_heap __attribute__((section(".map_work"), aligned(2)));
static uint8_t windows_ready;
uint32_t cs_mac_init_windows_request(uint32_t stack)
{
    uint32_t frame = file_parameter(stack, INIT_WINDOWS_FRAME_BYTES, 0, 0);
    if (!launched || windows_ready || !frame || !caller_pc_ok(guest_long(GUEST(frame)))) return 0;
    uint32_t a5 = guest_long(GUEST(CS_LG_CURRENT_A5));
    if ((a5 & 1u) || a5 < 0x828u + 130u || a5 + 4u > CS_STARTUP_HEAP_END) return 0;
    uint32_t qd = guest_long(GUEST(a5));                    /* InitGraf stored the pointer to thePort here */
    if ((qd & 1u) || qd < 0x828u + 130u || qd + 4u > CS_STARTUP_HEAP_END ||
        guest_long(GUEST(qd + (uint32_t)QD_SCREEN_BITS)) != guest_long(GUEST(LOW_SCRN_BASE))) return 0;
    cs_window_in *in = &windows_in;
    windows_heap = heap;
    in->ram = 0;
    in->ram_bytes = 0x20000u;
    in->screen_base = guest_long(GUEST(LOW_SCRN_BASE));
    in->keep[0][0] = frame; in->keep[0][1] = frame + INIT_WINDOWS_FRAME_BYTES;
    in->keep[1][0] = 0; in->keep[1][1] = 0;
    /* The port, then the three region handles: a handle is a four-byte master pointer and its ten-byte region, so
     * each is a pointer block of 14 bytes from the system zone, and the core writes the master pointers itself. */
    for (unsigned i = 0; i < 4u; ++i) {
        cs_mm_reply *const reply = &shared_reply;
        if (!cs_startup_new_ptr(&windows_heap, cs_mac_current_zone, cs_mac_application_limit, 0xa51eu,
                                i ? CS_WM_HANDLE_BYTES : CS_WM_PORT_BYTES, reply) || reply->code != CS_MM_NO_ERROR)
            return 0;
        in->block[i] = reply->value;
    }
    if (cs_window_init(in) != CS_WM_OK) return 0;
    heap = windows_heap;
    windows_ready = 1;
    return 1;
}

/* _InfoScrap ($A9F9) and _ZeroScrap ($A9FC), SPEC-0178. FUNCTION InfoScrap: PScrapStuff and FUNCTION ZeroScrap:
 * LongInt share one frame: the return address (4) and the four-byte result slot. InfoScrap returns the address of the
 * scrap information record; ZeroScrap returns noErr. Either creates an uninitialized scrap (negative ScrapState) empty
 * in memory, from a zero-size system-zone handle (the published InfoScrap calls ZeroScrap for an uninitialized scrap
 * and ZeroScrap creates a scrap that does not exist, in memory); ZeroScrap also empties a scrap that is in memory. A
 * scrap on disk (ScrapState zero) needs the Clipboard file, which the profile does not serve; it, a failed allocation
 * and a bad stack stop the profile with no guest byte changed. */
#define SCRAP_FRAME_BYTES 8u
uint32_t cs_mac_allocate_startup_ptr(uint32_t size, uint32_t word);
static uint32_t scrap_request(uint32_t stack, int zero)
{
    uint32_t frame = file_parameter(stack, SCRAP_FRAME_BYTES, 0, 0);
    if (!launched || !frame || !caller_pc_ok(guest_long(GUEST(frame)))) return 0;
    volatile uint8_t *const scrap = GUEST(CS_STARTUP_SCRAP_ADDRESS);
    const int16_t state = cs_startup_scrap_state(scrap);
    if (state < 0) {
        const uint32_t handle = cs_mac_allocate_startup_ptr(0, 0xa522u);
        if (handle == UINT32_MAX || cs_mac_memory_error) return 0;
        cs_startup_scrap_create(scrap, handle);
    } else if (!state) {
        return 0;
    } else if (zero) {
        cs_startup_scrap_empty(scrap);
    }
    put_guest_long(GUEST(frame + 4u), zero ? 0 : CS_STARTUP_SCRAP_ADDRESS);
    return 1;
}
uint32_t cs_mac_info_scrap_request(uint32_t stack) { return scrap_request(stack, 0); }
uint32_t cs_mac_zero_scrap_request(uint32_t stack) { return scrap_request(stack, 1); }

/* _LoadSeg ($A9F0, SPEC-0171): an unloaded jump table entry pushed its segment number and trapped, so the stack holds
 * the trap's return address (4), the segment number (2) and the return address of the call that reached the entry (4).
 * The shared core loads the segment and converts its entries; the result is the address of the loaded entry's JMP
 * (the entry plus two), which the assembly entry jumps to with the segment number and the trap's return address
 * removed, so the routine returns to its caller. Anything else returns 0 and stops the profile with no guest change. */
#define LOAD_SEG_FRAME_BYTES 10u
static cs_loadseg_in loadseg_in __attribute__((section(".map_work"), aligned(2)));
static cs_loadseg_out loadseg_out __attribute__((section(".map_work"), aligned(2)));
uint32_t cs_mac_load_seg_request(uint32_t stack)
{
    uint32_t frame = file_parameter(stack, LOAD_SEG_FRAME_BYTES, 0, 0);
    if (!launched || !frame) return 0;
    uint32_t pc = guest_long(GUEST(frame)), user = guest_long(GUEST(frame + 6));
    if (pc < 8u || !caller_pc_ok(user)) return 0;
    cs_loadseg_in *const pin = &loadseg_in;     /* scratch beside the resource buffers keeps this frame small */
    uint8_t *bytes = (uint8_t *)pin;
    for (unsigned i = 0; i < sizeof loadseg_in; ++i) bytes[i] = 0;
    pin->ram = 0;
    pin->volume = &volume; pin->scratch = &mount_work;
    pin->fork = &finder.fork; pin->work = &finder.work;
    pin->heap = heap;
    pin->application_limit = cs_mac_application_limit;
    pin->map = cs_mac_launch_map; pin->a5 = cs_mac_launch_a5; pin->jump_bytes = cs_mac_launch_jump_bytes;
    pin->entry = pc - 8u;
    pin->number = guest_word(GUEST(frame + 4));
    pin->keep[0][0] = frame; pin->keep[0][1] = frame + LOAD_SEG_FRAME_BYTES;
    cs_loadseg_out *const pout = &loadseg_out;
    if (cs_launch_load_segment(pin, pout) != CS_LAUNCH_OK) return 0;
    heap = pout->heap;
    return pc - 6u;
}

/* MoreMasters ($A036, SPEC-0175, SPEC-0176): PROCEDURE MoreMasters, no argument. Apple's Memory Manager reference says the
 * call allocates another block of master pointers in the current heap zone, as many as the zone record's moreMast field
 * says (64 in an application heap and 32 in the system heap by default), and returns the result code in D0. The startup
 * heap keeps each handle's master pointer inside the handle's own block (SPEC-0161), so the block this call takes is
 * never read: it is a four-byte-per-pointer block with no header (the SPEC-0146 convention), and only the allocator's
 * cursor moves. The result is the memory error: zero, or memFullErr with the cursor and everything else unchanged.
 * UINT32_MAX is a contract fault, including a TheZone that names neither startup zone (its record is not read). */
uint32_t cs_mac_more_masters_request(void)
{
    cs_mm_reply *const reply = &shared_reply;
    if (cs_mac_current_zone != CS_STARTUP_SYS_ZONE && cs_mac_current_zone != CS_STARTUP_APP_ZONE)
        return UINT32_MAX;
    const volatile uint8_t *const zone = (const volatile uint8_t *)(uintptr_t)cs_mac_current_zone;
    const uint32_t pointers = ((uint32_t)zone[CS_STARTUP_ZONE_MORE_MASTERS] << 8) | zone[CS_STARTUP_ZONE_MORE_MASTERS + 1u];
    if (!cs_startup_new_ptr(&heap, cs_mac_current_zone, cs_mac_application_limit, 0xa11eu,
                            pointers * CS_STARTUP_HANDLE_MASTER_BYTES, reply))
        return UINT32_MAX;
    cs_mac_memory_error = reply->code;
    return (uint32_t)(int32_t)(int16_t)reply->code;
}

/* SetApplLimit ($A02D, SPEC-0180): PROCEDURE SetApplLimit(zoneLimit: Ptr), A0 = zoneLimit on entry and D0.W = result
 * code on exit. Apple's Memory Manager reference says it sets the application heap limit (the global ApplLimit) to
 * zoneLimit, that the zone can grow only up to the byte before it, and that a zone already extending past the limit is
 * not cut back; its Technical Note IMERRATA02 adds that the call enforces a minimum stack of DefltStack, and TN1070
 * that it silently lowers a limit that would leave less. The profile's stack is the 8 KB that LaunchApplication
 * reserves below CurStackBase (SPEC-0171), so the limit is lowered to CurStackBase - 8 KB when it is higher. The call
 * returns noErr and clears MemErr. A call before an application is launched, an odd limit, or a limit below the
 * allocator's cursor (the profile cannot model a zone that already extends past its limit) returns UINT32_MAX and
 * changes nothing. */
uint32_t cs_mac_set_appl_limit_request(uint32_t limit)
{
    if (!launched || (limit & 1u)) return UINT32_MAX;
    const uint32_t base = guest_long(GUEST(CS_LG_CUR_STACK_BASE));
    if (base < CS_LAUNCH_STACK_BYTES) return UINT32_MAX;
    if (limit > base - CS_LAUNCH_STACK_BYTES) limit = base - CS_LAUNCH_STACK_BYTES;
    if (limit < heap.application_next) return UINT32_MAX;
    cs_mac_application_limit = limit;
    cs_mac_memory_error = 0;
    return 0;
}

/* DisposHandle ($A023, SPEC-0181): PROCEDURE DisposeHandle(h: Handle), A0 = h on entry and D0.W = result code on exit
 * (Apple's Memory Manager reference: noErr or memWZErr). The profile has no block-release path yet, so a call is served
 * only for a NIL handle, which its published result-code table covers as an illegal operation on a NULL handle
 * (nilHandleErr, -109); the call then changes nothing but MemErr and D0. Programs commonly dispose of the NIL that a failed
 * allocation returned, and published guidance describes that as safe. Any other handle returns UINT32_MAX with no change. */
uint32_t cs_mac_dispos_handle_request(uint32_t handle)
{
    if (handle) return UINT32_MAX;
    cs_mac_memory_error = (uint16_t)(int16_t)-109;
    return (uint32_t)(int32_t)-109;
}

/* TEInit ($A9CC, SPEC-0182): PROCEDURE TEInit, no argument. Apple's TextEdit reference says it initializes TextEdit by
 * allocating a handle for the TextEdit scrap and setting up the private scrap (and some hook globals), and that the
 * global TEScrpHandle ($AB4) holds the handle and TEScrpLength ($AB0, a long of which the ROMs use the high word) the scrap's
 * size. The profile allocates one empty relocatable block in the current zone, stores it in TEScrpHandle and clears
 * the length. It serves no TextEdit routine, so the hook globals (TEDoText, TERecal and the like) are left alone: any
 * TextEdit call is refused. A failed allocation returns 0 and stops the profile with no guest byte changed. */
uint32_t cs_mac_te_init_request(void)
{
    const uint32_t handle = cs_mac_allocate_startup_ptr(0, 0xa122u);
    if (handle == UINT32_MAX || cs_mac_memory_error) return 0;
    cs_mac_te_scrap_handle = handle;
    cs_mac_te_scrap_length = 0;
    return 1;
}

/* InitDialogs ($A97B, SPEC-0183): PROCEDURE InitDialogs(resumeProc: ProcPtr). Frame at the original SP: the return
 * address (4) and the resume procedure (4). Apple's Dialog Manager reference says the application passes the address of a
 * resume procedure, or NIL, and lists the global ResumeProc ($A8C) as that address. The profile stores it there. The
 * call's other documented effects (the default alert sound, empty ParamText strings, the alert counters) serve only
 * Dialog Manager routines, none of which the profile serves, so they are not modeled; any such routine is refused. A frame
 * that is not in guest RAM or whose return address is not a caller stops the profile with no guest byte changed. */
#define INIT_DIALOGS_FRAME_BYTES 8u
uint32_t cs_mac_init_dialogs_request(uint32_t stack)
{
    uint32_t frame = file_parameter(stack, INIT_DIALOGS_FRAME_BYTES, 0, 0);
    if (!frame || !caller_pc_ok(guest_long(GUEST(frame)))) return 0;
    put_guest_long(GUEST(0x0a8cu), guest_long(GUEST(frame + 4u)));
    return 1;
}

/* SetCursor ($A851, SPEC-0186): PROCEDURE SetCursor(crsr: Cursor). Frame at the original SP: the return address (4) and
 * the address of the cursor record (4; the record is passed by reference). Apple's QuickDraw reference describes the
 * record as sixteen words of image, sixteen of mask and the hot spot point, 68 bytes, and publishes the global
 * TheCrsr ($844) as the current cursor. The profile copies the record there. It has no mouse, vertical-retrace task
 * or cursor drawing yet, so nothing is displayed and the cursor state, rectangle and hook globals are untouched. A record
 * that is odd, outside RAM or overlapping the ROM's workspace stops the profile with no guest byte changed. */
#define SET_CURSOR_FRAME_BYTES 8u
#define CURSOR_RECORD_BYTES 68u
uint32_t cs_mac_set_cursor_request(uint32_t stack)
{
    uint32_t frame = file_parameter(stack, SET_CURSOR_FRAME_BYTES, 0, 0);
    if (!frame || !caller_pc_ok(guest_long(GUEST(frame)))) return 0;
    uint32_t record = file_parameter(guest_long(GUEST(frame + 4u)), CURSOR_RECORD_BYTES, frame, frame + SET_CURSOR_FRAME_BYTES);
    if (!record || overlaps(record, record + CURSOR_RECORD_BYTES, 0x0844u, 0x0844u + CURSOR_RECORD_BYTES)) return 0;
    const volatile uint8_t *const source = GUEST(record);
    for (unsigned i = 0; i < CURSOR_RECORD_BYTES; ++i) cs_mac_current_cursor[i] = source[i];
    return 1;
}

/* GetNextEvent ($A970) and EventAvail ($A971, SPEC-0188): FUNCTION GetNextEvent(eventMask: INTEGER; VAR theEvent:
 * EventRecord): BOOLEAN, and the same signature for EventAvail. Frame at the original SP: the return address (4), the
 * address of the record (4), the mask (2) and the two-byte result slot, whose first byte is the Boolean. Apple's Event
 * Manager chapter describes the record as what (word), message (long), when (long, ticks since startup), where (a
 * point, vertical word first, in global coordinates) and modifiers (word, bit 7 set while the mouse button is up), and
 * says that when no event of the requested kinds is available the call returns FALSE with a null event (what 0) in the
 * record; that the null event carries the current time, the mouse location and the modifier state; and that EventAvail,
 * unlike GetNextEvent, leaves an available event in the queue. This profile has no event source (no clock interrupt, no
 * mouse, no keyboard, no window update or activate), so the queue is empty by construction: both calls return FALSE and
 * write a null event whose message is 0, whose when is the long at Ticks ($16A, which nothing advances), whose where is
 * the long at Mouse ($830, which nothing moves) and whose modifiers are only the button-up bit. The mask therefore
 * selects nothing. A record that is odd, outside RAM, below $828, overlapping the frame or overlapping Mouse stops the
 * profile with no guest byte changed. When any event source is added this service must be revisited. */
#define EVENT_FRAME_BYTES 12u
#define EVENT_RECORD_BYTES 16u
uint32_t cs_mac_get_next_event_request(uint32_t stack)
{
    uint32_t frame = file_parameter(stack, EVENT_FRAME_BYTES, 0, 0);
    if (!frame || !caller_pc_ok(guest_long(GUEST(frame)))) return 0;
    uint32_t record = file_parameter(guest_long(GUEST(frame + 4u)), EVENT_RECORD_BYTES, frame, frame + EVENT_FRAME_BYTES);
    if (!record || overlaps(record, record + EVENT_RECORD_BYTES, 0x0830u, 0x0834u)) return 0;
    const uint32_t when = guest_long(GUEST(0x016au)), where = guest_long(GUEST(0x0830u));
    put_guest_word(GUEST(record), 0u);
    put_guest_long(GUEST(record + 2u), 0u);
    put_guest_long(GUEST(record + 6u), when);
    put_guest_long(GUEST(record + 10u), where);
    put_guest_word(GUEST(record + 14u), 0x0080u);
    put_guest_word(GUEST(frame + 10u), 0u);
    return 1;
}

/* OpenPort ($A86F), SetPort ($A873) and GetPort ($A874), SPEC-0190: PROCEDURE OpenPort(gp: GrafPtr), PROCEDURE SetPort(gp:
 * GrafPtr) and PROCEDURE GetPort(VAR gp: GrafPtr). Each frame at the original SP is the return address (4) and one
 * four-byte argument. Apple's QuickDraw chapter says OpenPort allocates the port's visRgn and clipRgn, initializes the
 * record as InitPort's table says and makes it the current port, SetPort makes the given port current and GetPort returns
 * the current port; the current port is the QuickDraw global thePort, the long that the pointer stored at A5 points to
 * (InitGraf, SPEC-0172). All three need a launched application whose InitGraf has run. OpenPort takes its two region blocks
 * (14 bytes each: a master pointer and the ten-byte region) from the current zone, the way NewRgn allocates them; a zone
 * without room, a record that is odd, outside RAM, below $828 or overlapping the frame or the regions stops the profile with
 * no guest byte changed and the allocator's cursor where it was. SetPort checks only that the port record lies in RAM at an
 * even address (it does not read it) and writes nothing but thePort. GetPort stores through a variable that is odd, outside
 * RAM or overlapping the frame only after the same checks, and stops otherwise. */
#define PORT_FRAME_BYTES 8u
static cs_quickdraw_port_in open_port_in __attribute__((section(".map_work"), aligned(2)));

static uint32_t port_cell(void)
{
    if (!launched) return 0;
    uint32_t a5 = guest_long(GUEST(CS_LG_CURRENT_A5));
    if ((a5 & 1u) || a5 < 0x828u + 130u || a5 + 4u > CS_STARTUP_HEAP_END) return 0;
    uint32_t qd = guest_long(GUEST(a5));                    /* InitGraf stored the pointer to thePort here */
    if ((qd & 1u) || qd < 0x828u + 130u || qd + 4u > CS_STARTUP_HEAP_END ||
        guest_long(GUEST(qd + (uint32_t)QD_SCREEN_BITS)) != guest_long(GUEST(LOW_SCRN_BASE))) return 0;
    return qd;
}

/* InitMenus (SPEC-0195). Keep the empty list private to the Menu Manager.
 * The bar uses the same monochrome drawing rules as InitWindows. */
#define EMPTY_MENU_BYTES 12u
static uint8_t menus_ready;
static uint32_t menu_list_master, menu_list_data;
volatile uint16_t cs_mac_menu_count;
uint32_t cs_mac_init_menus_request(uint32_t stack)
{
    uint32_t frame = file_parameter(stack, 4u, 0, 0);
    if (!frame || !windows_ready || !application_fonts_ready || menus_ready || !port_cell()) return 0;
    uint32_t pc = guest_long(GUEST(frame));
    uint32_t screen = guest_long(GUEST(LOW_SCRN_BASE));
    uint32_t bar_end = screen + CS_WM_MENU_BAR_HEIGHT * CS_WM_SCREEN_ROW_BYTES;
    uint32_t list = (uint32_t)(uintptr_t)&cs_mac_menu_list;
    if (!caller_pc_ok(pc) || screen != CS_STARTUP_HEAP_END || screen != windows_in.screen_base ||
        overlaps(frame, frame + 4u, screen, bar_end) || overlaps(frame, frame + 4u, list, list + 4u))
        return 0;

    cs_startup_heap next = heap;
    cs_mm_reply reply;
    if (!cs_startup_new_handle(&next, CS_STARTUP_APP_ZONE, cs_mac_application_limit,
                               0xa122u, EMPTY_MENU_BYTES, &reply) || reply.code != CS_MM_NO_ERROR) return 0;
    const uint32_t handle = reply.value;
    if (overlaps(handle, next.application_next, frame, frame + 4u)) return 0;
    if (pc < 0x400000u) {
        const uint32_t caller = pc & 0x1ffffu;
        if (overlaps(caller, caller + 2u, handle, next.application_next) ||
            overlaps(caller, caller + 2u, screen, bar_end) || overlaps(caller, caller + 2u, list, list + 4u))
            return 0;
    }
    const uint32_t data = handle + CS_STARTUP_HANDLE_MASTER_BYTES;
    for (unsigned i = 0; i < EMPTY_MENU_BYTES; ++i) GUEST(data)[i] = 0;
    put_guest_long(GUEST(handle), data);
    cs_window_empty_bar((uint8_t *)(uintptr_t)screen);
    heap = next;
    cs_mac_menu_list = handle;
    menu_list_master = handle;
    menu_list_data = data;
    cs_mac_menu_count = 0;
    menus_ready = 1;
    return 1;
}

uint32_t cs_mac_open_port_request(uint32_t stack)
{
    uint32_t frame = file_parameter(stack, PORT_FRAME_BYTES, 0, 0), cell = port_cell();
    if (!cell || !frame || !caller_pc_ok(guest_long(GUEST(frame)))) return 0;
    uint32_t port = file_parameter(guest_long(GUEST(frame + 4u)), CS_QD_PORT_BYTES, frame, frame + PORT_FRAME_BYTES);
    if (!port) return 0;
    cs_quickdraw_port_in *in = &open_port_in;
    windows_heap = heap;
    in->ram = 0;
    in->ram_bytes = 0x20000u;
    in->port = port;
    in->screen_base = guest_long(GUEST(LOW_SCRN_BASE));
    in->keep[0][0] = frame; in->keep[0][1] = frame + PORT_FRAME_BYTES;
    in->keep[1][0] = 0; in->keep[1][1] = 0;
    for (unsigned i = 0; i < 2u; ++i) {
        cs_mm_reply *const reply = &shared_reply;
        if (!cs_startup_new_ptr(&windows_heap, cs_mac_current_zone, cs_mac_application_limit, 0xa11eu,
                                CS_QD_REGION_BLOCK_BYTES, reply) || reply->code != CS_MM_NO_ERROR)
            return 0;
        if (i) in->clip = reply->value; else in->vis = reply->value;
    }
    if (cs_quickdraw_open_port(in) != CS_QD_OK) return 0;
    heap = windows_heap;
    put_guest_long(GUEST(cell), port);
    return 1;
}

uint32_t cs_mac_set_port_request(uint32_t stack)
{
    uint32_t frame = file_parameter(stack, PORT_FRAME_BYTES, 0, 0), cell = port_cell();
    if (!cell || !frame || !caller_pc_ok(guest_long(GUEST(frame)))) return 0;
    uint32_t port = file_parameter(guest_long(GUEST(frame + 4u)), CS_QD_PORT_BYTES, frame, frame + PORT_FRAME_BYTES);
    if (!port) return 0;
    put_guest_long(GUEST(cell), port);
    return 1;
}

uint32_t cs_mac_get_port_request(uint32_t stack)
{
    uint32_t frame = file_parameter(stack, PORT_FRAME_BYTES, 0, 0), cell = port_cell();
    if (!cell || !frame || !caller_pc_ok(guest_long(GUEST(frame)))) return 0;
    uint32_t variable = file_parameter(guest_long(GUEST(frame + 4u)), 4u, frame, frame + PORT_FRAME_BYTES);
    if (!variable || overlaps(variable, variable + 4u, cell, cell + 4u)) return 0;
    put_guest_long(GUEST(variable), guest_long(GUEST(cell)));
    return 1;
}

/* NewRgn ($A8D8, SPEC-0191): FUNCTION NewRgn: RgnHandle. Frame at the original SP: the return address (4) and the four-byte
 * result. Apple's QuickDraw chapter says it allocates a new region in the current zone, initializes it to the empty region
 * and returns a handle to it; the published region record has only its size word (rgnSize, bytes) and its bounding
 * rectangle (rgnBBox), and the empty region is ten bytes with the rectangle all zero. The profile takes a cleared
 * relocatable block of ten bytes from the current zone (the way NewHandle does, so the master pointer precedes the block
 * and the allocator's cursor moves as NewHandle's would), stores the size and returns the handle; a zone without room stops
 * the profile with no guest byte changed. The current port is not required. */
#define NEW_RGN_FRAME_BYTES 8u
uint32_t cs_mac_new_rgn_request(uint32_t stack)
{
    uint32_t frame = file_parameter(stack, NEW_RGN_FRAME_BYTES, 0, 0);
    if (!frame || !caller_pc_ok(guest_long(GUEST(frame)))) return 0;
    const uint32_t handle = cs_mac_allocate_startup_ptr(10u, 0xa322u);    /* a failed allocation leaves the heap as it was */
    if (handle == UINT32_MAX || !handle || cs_mac_memory_error) return 0;
    put_guest_word(GUEST(guest_long(GUEST(handle))), 10u);
    put_guest_long(GUEST(frame + 4u), handle);
    return 1;
}

/* RectRgn ($A8DF) and SetRectRgn ($A8DE), SPEC-0191: PROCEDURE RectRgn(rgn: RgnHandle; r: Rect) and PROCEDURE
 * SetRectRgn(rgn: RgnHandle; left, top, right, bottom: INTEGER). The frame at the original SP is the return address (4)
 * and then, for RectRgn, the address of the rectangle (4) and the handle (4), and for SetRectRgn bottom, right, top and
 * left (2 each) and the handle (4). Apple's QuickDraw chapter says each destroys the region's previous contents and makes it
 * the rectangle, and that a rectangle that is empty (its right edge at or before its left, or its bottom at or before its
 * top) makes the region the empty region, whose bounding rectangle is all zero; a rectangular region is ten bytes (the
 * size word, ten, and the rectangle). The profile has only regions of ten bytes (NewRgn makes them and nothing else
 * can enlarge one), so a handle whose block does not start with a size word of ten, or that is odd, outside RAM or whose master pointer is
 * NIL or odd, stops the profile with no guest byte changed. */
#define RECT_RGN_FRAME_BYTES 12u
#define SET_RECT_RGN_FRAME_BYTES 16u
static uint32_t region_block(uint32_t handle, uint32_t frame, uint32_t frame_end)
{
    uint32_t master = file_parameter(handle, 4u, frame, frame_end);
    if (!master) return 0;
    uint32_t block = file_parameter(guest_long(GUEST(master)), 10u, frame, frame_end);
    if (!block || guest_word(GUEST(block)) != 10u) return 0;
    return block;
}

static void put_region_rect(uint32_t block, int16_t left, int16_t top, int16_t right, int16_t bottom)
{
    const int empty = right <= left || bottom <= top;
    put_guest_word(GUEST(block + 2u), empty ? 0u : (uint16_t)top);
    put_guest_word(GUEST(block + 4u), empty ? 0u : (uint16_t)left);
    put_guest_word(GUEST(block + 6u), empty ? 0u : (uint16_t)bottom);
    put_guest_word(GUEST(block + 8u), empty ? 0u : (uint16_t)right);
}

uint32_t cs_mac_rect_rgn_request(uint32_t stack)
{
    uint32_t frame = file_parameter(stack, RECT_RGN_FRAME_BYTES, 0, 0);
    if (!frame || !caller_pc_ok(guest_long(GUEST(frame)))) return 0;
    uint32_t rect = file_parameter(guest_long(GUEST(frame + 4u)), 8u, frame, frame + RECT_RGN_FRAME_BYTES);
    uint32_t block = rect ? region_block(guest_long(GUEST(frame + 8u)), frame, frame + RECT_RGN_FRAME_BYTES) : 0;
    if (!block) return 0;
    const volatile uint8_t *r = GUEST(rect);                 /* top, left, bottom, right */
    put_region_rect(block, (int16_t)guest_word(r + 2), (int16_t)guest_word(r), (int16_t)guest_word(r + 6), (int16_t)guest_word(r + 4));
    return 1;
}

uint32_t cs_mac_set_rect_rgn_request(uint32_t stack)
{
    uint32_t frame = file_parameter(stack, SET_RECT_RGN_FRAME_BYTES, 0, 0);
    if (!frame || !caller_pc_ok(guest_long(GUEST(frame)))) return 0;
    uint32_t block = region_block(guest_long(GUEST(frame + 12u)), frame, frame + SET_RECT_RGN_FRAME_BYTES);
    if (!block) return 0;
    const volatile uint8_t *a = GUEST(frame);
    put_region_rect(block, (int16_t)guest_word(a + 10), (int16_t)guest_word(a + 8), (int16_t)guest_word(a + 6), (int16_t)guest_word(a + 4));
    return 1;
}

/* TextFont ($A887), TextFace ($A888), TextMode ($A889) and TextSize ($A88A), SPEC-0192: PROCEDURE TextFont(font: INTEGER),
 * TextFace(face: Style), TextMode(mode: INTEGER) and TextSize(size: INTEGER). The frame at the original SP is the return
 * address (4) and a two-byte argument (a Style is one byte and is passed in the high byte of the word). Apple's QuickDraw
 * chapter says each sets the matching field of the current port (txFont at 68, txFace at 70, txMode at 72, txSize at 74 of
 * the GrafPort record) and does nothing else; drawing text is a different matter (StdText and the DrawChar family) and
 * the profile does not serve it. The call needs a launched application whose thePort holds an even pointer to a port
 * record inside RAM; with no current port (NIL) or a bad pointer the profile stops with no guest byte changed. */
#define TEXT_FRAME_BYTES 6u
static uint32_t text_port_request(uint32_t stack, uint32_t offset, int style)
{
    uint32_t frame = file_parameter(stack, TEXT_FRAME_BYTES, 0, 0), cell = port_cell();
    if (!cell || !frame || !caller_pc_ok(guest_long(GUEST(frame)))) return 0;
    uint32_t port = file_parameter(guest_long(GUEST(cell)), CS_QD_PORT_BYTES, frame, frame + TEXT_FRAME_BYTES);
    if (!port) return 0;
    if (style) GUEST(port + offset)[0] = GUEST(frame + 4u)[0];
    else put_guest_word(GUEST(port + offset), guest_word(GUEST(frame + 4u)));
    return 1;
}

uint32_t cs_mac_text_font_request(uint32_t stack) { return text_port_request(stack, 68u, 0); }
uint32_t cs_mac_text_face_request(uint32_t stack) { return text_port_request(stack, 70u, 1); }
uint32_t cs_mac_text_mode_request(uint32_t stack) { return text_port_request(stack, 72u, 0); }
uint32_t cs_mac_text_size_request(uint32_t stack) { return text_port_request(stack, 74u, 0); }

/* CharWidth ($A88D, SPEC-0193): FUNCTION CharWidth(ch: CHAR): INTEGER. Frame at the original SP: the return address (4), the
 * character (a word, the character in its low byte) and the two-byte result slot. Apple's QuickDraw Text chapter says it
 * returns the width in pixels the pen advances if the character is drawn, which includes the port's style and adds SpaceExtra
 * for a space. The width comes from the 'FONT' resource of the current port's font (SPEC-0193): resource ID 128 times
 * txFont plus txSize (size 0 is the system font's size, 12), looked up the way GetResource looks, application map first and
 * then the System map, and read at run time from the disk the owner selected. The glyph's width is the low byte of its word
 * in the font's offset/width table, and a character the font lacks has the missing glyph's width.
 *
 * Served: font number 0 or 2 and up, an unstyled port (txFace 0) whose spExtra is 0, and a font of exactly the requested
 * size whose record the parser accepts. Anything else stops the profile with the result slot, ResErr and the port as they were: the
 * application font (number 1), a styled port, a nonzero spExtra, a size the disk lacks (the Font Manager would scale another),
 * a record the parser refuses. A font that loads and is then refused stays resident. `cs_mac_font_wanted` holds the last
 * FONT resource ID this call asked for, the profile's own state for the owner to read. */
#define FONT_TYPE UINT32_C(0x464f4e54)
#define CHAR_WIDTH_FRAME_BYTES 8u
static volatile uint32_t font_handle __attribute__((section(".map_work"), aligned(2)));
volatile uint32_t cs_mac_font_wanted __attribute__((section(".map_work"), aligned(2)));

static const uint8_t *port_font(uint32_t frame, uint32_t bytes, uint32_t port, cs_font_header *header)
{
    const unsigned number = guest_word(GUEST(port + 68u));
    if (number == 1u || GUEST(port + 70u)[0] || guest_long(GUEST(port + 76u))) return 0;
    const uint32_t id = cs_font_resource_id(number, guest_word(GUEST(port + 74u)));
    cs_mac_font_wanted = id;
    if (!id) return 0;
    const int chain = !resource_context(frame, bytes);
    if (chain && !resource_chain_context(frame, bytes)) return 0;
    font_handle = 0;
    if (!load_resource(frame, bytes, guest_long(GUEST(frame)), FONT_TYPE, (int16_t)id,
                       (uint32_t)(uintptr_t)&font_handle, chain) || !font_handle)
        return 0;
    const uint8_t *record = (const uint8_t *)(uintptr_t)(guest_long(GUEST(font_handle)) & 0x00ffffffu);
    return cs_font_parse(record, chain_plan.length, header) == CS_FONT_OK ? record : 0;
}

/* SPEC-0196. No external MDEF is loaded or executed. The published MENU
 * layout and the live menu record share the same variable-length tail. */
#define MENU_TYPE UINT32_C(0x4d454e55)
#define GET_MENU_FRAME_BYTES 10u
#define MENU_PROC_FRAME_BYTES 22u
static volatile uint32_t menu_resource __attribute__((section(".map_work"), aligned(2)));
volatile uint32_t cs_mac_menu_last_handle;
static uint32_t menu_last_bytes;

static const uint8_t *menu_font(uint32_t frame, uint32_t bytes, cs_font_header *font)
{
    font_handle = 0;
    if (!load_resource(frame, bytes, guest_long(GUEST(frame)), CS_STARTUP_FONT_TYPE, CS_STARTUP_SYSTEM_FONT_ID,
                       (uint32_t)(uintptr_t)&font_handle, 0) || !font_handle) return 0;
    const uint8_t *bitmap = (const uint8_t *)(uintptr_t)(guest_long(GUEST(font_handle)) & 0x00ffffffu);
    return cs_font_parse(bitmap, chain_plan.length, font) == CS_FONT_OK ? bitmap : 0;
}

static int size_menu(uint32_t frame, uint32_t bytes, uint32_t handle, uint32_t length, int live)
{
    const uint32_t pc = guest_long(GUEST(frame));
    const uint32_t proc = (uint32_t)(uintptr_t)&cs_mac_menu_proc;
    if (!handle || length < 16u || !cs_startup_get_resident(&heap, handle, length)) return 0;
    const uint32_t data = guest_long(GUEST(handle)) & 0x00ffffffu;
    if (data != handle + CS_STARTUP_GET_MASTER_BYTES ||
        overlaps(handle, data + length, frame, frame + bytes) ||
        (pc < 0x400000u && overlaps(data, data + length, pc & 0x1ffffu, (pc & 0x1ffffu) + 2u)) ||
        guest_long(GUEST(data + 6u)) != (live ? proc : 0u)) return 0;

    /* InitFonts established this System FONT. Keep the menu extent in a
     * local because looking up the font reuses the resource plan. */
    cs_font_header font;
    const uint8_t *bitmap = menu_font(frame, bytes, &font);
    cs_menu_size size;
    if (!bitmap || !cs_menu_measure((const uint8_t *)(uintptr_t)data, length, &font, bitmap, &size)) return 0;
    put_guest_word(GUEST(data + 2u), size.width);
    put_guest_word(GUEST(data + 4u), size.height);
    if (!live) put_guest_long(GUEST(data + 6u), proc);
    return 1;
}

uint32_t cs_mac_get_menu_request(uint32_t stack)
{
    const uint32_t frame = file_parameter(stack, GET_MENU_FRAME_BYTES, 0, 0);
    if (!menus_ready || !resource_chain_context(frame, GET_MENU_FRAME_BYTES)) return 0;
    const uint32_t pc = guest_long(GUEST(frame));
    if (!caller_pc_ok(pc)) return 0;
    const uint16_t error = cs_mac_resource_error;
    menu_resource = 0;
    if (!load_resource(frame, GET_MENU_FRAME_BYTES, pc, MENU_TYPE, (int16_t)guest_word(GUEST(frame + 4u)),
                       (uint32_t)(uintptr_t)&menu_resource, 1)) goto refuse;
    const uint32_t length = menu_resource ? chain_plan.length : 0;
    if (menu_resource && !size_menu(frame, GET_MENU_FRAME_BYTES, menu_resource, length, 0)) goto refuse;
    menu_last_bytes = length;
    cs_mac_menu_last_handle = menu_resource;
    put_guest_long(GUEST(frame + 6u), menu_resource);
    return 1;
refuse:
    cs_mac_resource_error = error;
    return 0;
}

uint32_t cs_mac_standard_menu_request(uint32_t stack)
{
    const uint32_t frame = file_parameter(stack, MENU_PROC_FRAME_BYTES, 0, 0);
    if (!menus_ready || !resource_chain_context(frame, MENU_PROC_FRAME_BYTES) ||
        !caller_pc_ok(guest_long(GUEST(frame))) || guest_word(GUEST(frame + 20u)) != 2u ||
        guest_long(GUEST(frame + 16u)) != cs_mac_menu_last_handle) return 0;
    const uint16_t error = cs_mac_resource_error;
    const int ok = size_menu(frame, MENU_PROC_FRAME_BYTES, cs_mac_menu_last_handle, menu_last_bytes, 1);
    cs_mac_resource_error = error;
    return ok;
}

/* SPEC-0198. The list has a stable master pointer. Its first growth
 * replaces the empty payload without moving the master or any menu. */
#define INSERT_MENU_FRAME_BYTES 10u
#define MENU_CAPACITY 16u
#define MENU_ENTRY_BYTES 6u
#define MENU_LIST_BYTES (EMPTY_MENU_BYTES + MENU_CAPACITY * MENU_ENTRY_BYTES)

static int menu_write_safe(uint32_t frame, uint32_t pc, uint32_t at, unsigned bytes)
{
    return !overlaps(frame, frame + INSERT_MENU_FRAME_BYTES, at, at + bytes) &&
           (pc >= 0x400000u || !overlaps(pc & 0x1ffffu, (pc & 0x1ffffu) + 2u, at, at + bytes));
}

static uint32_t menu_record(uint32_t handle, uint32_t length)
{
    if (length < 16u || !cs_startup_get_resident(&heap, handle, length)) return 0;
    uint32_t record = guest_long(GUEST(handle)) & 0x00ffffffu;
    if (record != handle + CS_STARTUP_GET_MASTER_BYTES || !guest_word(GUEST(record)) ||
        guest_long(GUEST(record + 6u)) != (uint32_t)(uintptr_t)&cs_mac_menu_proc) return 0;
    return record;
}

uint32_t cs_mac_insert_menu_request(uint32_t stack)
{
    const uint32_t frame = file_parameter(stack, INSERT_MENU_FRAME_BYTES, 0, 0);
    if (!menus_ready || !resource_chain_context(frame, INSERT_MENU_FRAME_BYTES)) return 0;
    const uint32_t pc = guest_long(GUEST(frame)), handle = guest_long(GUEST(frame + 6u));
    const uint16_t before = guest_word(GUEST(frame + 4u));
    const unsigned count = cs_mac_menu_count;
    if (!caller_pc_ok(pc) || !handle || before == 0xffffu || count > MENU_CAPACITY ||
        cs_mac_menu_list != menu_list_master || guest_long(GUEST(menu_list_master)) != menu_list_data ||
        !menu_write_safe(frame, pc, menu_list_master, 4u) ||
        !menu_write_safe(frame, pc, menu_list_data, count ? MENU_LIST_BYTES : EMPTY_MENU_BYTES)) return 0;

    volatile uint8_t *list = GUEST(menu_list_data);
    const unsigned used = count * MENU_ENTRY_BYTES;
    const unsigned right = count ? guest_word(list + 2) : 8u;
    if (guest_word(list) != used || right > INT16_MAX) return 0;
    unsigned pos = used, left = right, previous = 0;
    for (unsigned at = 0; at < used; at += MENU_ENTRY_BYTES) {
        uint32_t member = guest_long(list + 6u + at);
        uint32_t data = menu_record(member, 16u);
        unsigned x = guest_word(list + 10u + at);
        if (!data || x <= previous || x >= right) return 0;
        if (member == handle) return 1;
        if (guest_word(GUEST(data)) == before) { pos = at; left = x; }
        previous = x;
    }
    if (handle != cs_mac_menu_last_handle) return 0;
    uint32_t data = menu_record(handle, menu_last_bytes);
    if (!data || 15u + GUEST(data)[14] >= menu_last_bytes) return 0;
    for (unsigned at = 0; at < used; at += MENU_ENTRY_BYTES) {
        uint32_t member = guest_long(list + 6u + at);
        if (guest_word(GUEST(member + 4u)) == guest_word(GUEST(data))) return 1;
    }
    if (count == MENU_CAPACITY) return 1;

    const uint16_t error = cs_mac_resource_error;
    cs_font_header font;
    const uint8_t *bitmap = menu_font(frame, INSERT_MENU_FRAME_BYTES, &font);
    cs_mac_resource_error = error;
    if (!bitmap) return 0;
    unsigned advance = 12u;
    for (unsigned i = 0; i < GUEST(data)[14]; ++i) {
        unsigned step;
        if (cs_font_glyph_width(&font, bitmap, GUEST(data)[15u + i], &step) != CS_FONT_OK) return 0;
        advance += step;
    }
    if (advance > INT16_MAX - right) return 0;
    if (!count) {
        cs_startup_heap next = heap;
        cs_mm_reply reply;
        if (!cs_startup_new_ptr(&next, CS_STARTUP_APP_ZONE, cs_mac_application_limit,
                                0xa11eu, MENU_LIST_BYTES, &reply) || reply.code != CS_MM_NO_ERROR ||
            !menu_write_safe(frame, pc, reply.value, MENU_LIST_BYTES)) return 0;
        list = GUEST(reply.value);
        for (unsigned i = 0; i < MENU_LIST_BYTES; ++i) list[i] = 0;
        heap = next;
        menu_list_data = reply.value;
        put_guest_long(GUEST(menu_list_master), menu_list_data);
    }
    for (unsigned at = used; at > pos; at -= MENU_ENTRY_BYTES) {
        put_guest_long(list + 6u + at, guest_long(list + at));
        put_guest_word(list + 10u + at, (uint16_t)(guest_word(list + at + 4u) + advance));
    }
    put_guest_long(list + 6u + pos, handle);
    put_guest_word(list + 10u + pos, (uint16_t)left);
    put_guest_word(list, (uint16_t)(used + MENU_ENTRY_BYTES));
    put_guest_word(list + 2, (uint16_t)(right + advance));
    cs_mac_menu_count = (uint16_t)(count + 1u);
    return 1;
}

uint32_t cs_mac_char_width_request(uint32_t stack)
{
    uint32_t frame = file_parameter(stack, CHAR_WIDTH_FRAME_BYTES, 0, 0), cell = port_cell();
    if (!cell || !frame || !caller_pc_ok(guest_long(GUEST(frame)))) return 0;
    uint32_t port = file_parameter(guest_long(GUEST(cell)), CS_QD_PORT_BYTES, frame, frame + CHAR_WIDTH_FRAME_BYTES);
    if (!port) return 0;
    const uint16_t error = cs_mac_resource_error;
    cs_font_header header;
    unsigned width;
    const uint8_t *record = port_font(frame, CHAR_WIDTH_FRAME_BYTES, port, &header);
    if (!record || cs_font_glyph_width(&header, record, guest_word(GUEST(frame + 4u)) & 0xffu, &width) != CS_FONT_OK) {
        cs_mac_resource_error = error;
        return 0;
    }
    put_guest_word(GUEST(frame + 6u), (uint16_t)width);
    return 1;
}

/* TENew (SPEC-0194). The same Rect may serve both roles. Keep inputs out of
 * either free interval, including space that the font lookup might consume. */
#define TE_NEW_FRAME_BYTES 16u
#define TE_EMPTY_BYTES 98u
static uint32_t te_input(uint32_t logical, unsigned size, uint32_t frame)
{
    uint32_t at = file_parameter(logical, size, frame, frame + TE_NEW_FRAME_BYTES);
    if (!at || overlaps(at, at + size, heap.system_next, CS_STARTUP_SYS_LIMIT) ||
        overlaps(at, at + size, heap.application_next, cs_mac_application_limit)) return 0;
    return at;
}

static uint32_t te_handle(cs_startup_heap *next, uint32_t size)
{
    cs_mm_reply reply;
    if (!cs_startup_new_handle(next, cs_mac_current_zone, cs_mac_application_limit, 0xa122u, size, &reply)
        || reply.code != CS_MM_NO_ERROR) return 0;
    return reply.value;
}

uint32_t cs_mac_te_new_request(uint32_t stack)
{
    uint32_t frame = file_parameter(stack, TE_NEW_FRAME_BYTES, 0, 0), cell = port_cell();
    if (!cell || !frame || !cs_mac_te_scrap_handle) return 0;
    uint32_t pc = guest_long(GUEST(frame));
    if (!caller_pc_ok(pc)) return 0;
    uint32_t port = te_input(guest_long(GUEST(cell)), CS_QD_PORT_BYTES, frame);
    uint32_t view = te_input(guest_long(GUEST(frame + 4u)), 8u, frame);
    uint32_t dest = te_input(guest_long(GUEST(frame + 8u)), 8u, frame);
    if (!port || !view || !dest) return 0;

    const uint16_t error = cs_mac_resource_error;
    cs_font_header font;
    if (!port_font(frame, TE_NEW_FRAME_BYTES, port, &font)) goto refuse;
    int32_t height = (int32_t)font.ascent + font.descent + font.leading;
    if (height <= 0 || height > INT16_MAX || font.ascent <= 0) goto refuse;

    /* Plan both blocks after any font load. No guest handle is written until
     * both allocations and all live-range checks have succeeded. */
    cs_startup_heap next = heap;
    uint32_t edit = te_handle(&next, TE_EMPTY_BYTES);
    if (!edit) goto refuse;
    uint32_t text = te_handle(&next, 0);
    if (!text) goto refuse;
    uint32_t end = cs_mac_current_zone == CS_STARTUP_SYS_ZONE ? next.system_next : next.application_next;
    if (overlaps(edit, end, frame, frame + TE_NEW_FRAME_BYTES) ||
        (pc < 0x400000u && overlaps(edit, end, pc & 0x1ffffu, (pc & 0x1ffffu) + 2u))) goto refuse;

    volatile uint8_t *rec = GUEST(edit + CS_STARTUP_HANDLE_MASTER_BYTES);
    for (unsigned i = 0; i < TE_EMPTY_BYTES; ++i) rec[i] = 0;
    for (unsigned i = 0; i < 8u; ++i) {
        rec[i] = GUEST(dest)[i];
        rec[8u + i] = GUEST(view)[i];
    }
    put_guest_word(rec + 24, (uint16_t)height);
    put_guest_word(rec + 26, (uint16_t)font.ascent);
    put_guest_long(rec + 62, text);
    put_guest_word(rec + 74, guest_word(GUEST(port + 68u)));
    rec[76] = GUEST(port + 70u)[0];
    put_guest_word(rec + 78, guest_word(GUEST(port + 72u)));
    put_guest_word(rec + 80, guest_word(GUEST(port + 74u)));
    put_guest_long(rec + 82, port);
    put_guest_long(GUEST(text), text + CS_STARTUP_HANDLE_MASTER_BYTES);
    put_guest_long(GUEST(edit), edit + CS_STARTUP_HANDLE_MASTER_BYTES);
    heap = next;
    cs_mac_memory_error = 0;
    put_guest_long(GUEST(frame + 12u), edit);
    return 1;
refuse:
    cs_mac_resource_error = error;
    return 0;
}

/* GetWMgrPort ($A910, SPEC-0189): PROCEDURE GetWMgrPort(VAR wPort: GrafPtr). Frame at the original SP: the return address
 * (4) and the address of the variable (4). Apple's Window Manager chapter says it returns the Window Manager port, which
 * InitWindows created and which the global WMgrPort ($9DE) holds. A port that does not exist yet (InitWindows has not run)
 * or a variable that is odd, outside RAM, below $828 or overlapping the frame stops the profile with no guest byte changed. */
#define GET_WMGR_PORT_FRAME_BYTES 8u
uint32_t cs_mac_get_wmgr_port_request(uint32_t stack)
{
    uint32_t frame = file_parameter(stack, GET_WMGR_PORT_FRAME_BYTES, 0, 0);
    if (!frame || !caller_pc_ok(guest_long(GUEST(frame)))) return 0;
    uint32_t variable = file_parameter(guest_long(GUEST(frame + 4u)), 4u, frame, frame + GET_WMGR_PORT_FRAME_BYTES);
    const uint32_t port = guest_long(GUEST(0x09deu));
    if (!variable || !port) return 0;
    put_guest_long(GUEST(variable), port);
    return 1;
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
    cs_mm_reply *const reply = &shared_reply;
    const int handle = (word & 0xf9ffu) == 0xa122u;
    if (!(handle ? cs_startup_new_handle(&heap, cs_mac_current_zone, cs_mac_application_limit,
                       (uint16_t)word, size, reply)
                 : cs_startup_new_ptr(&heap, cs_mac_current_zone, cs_mac_application_limit,
                       (uint16_t)word, size, reply)))
        return UINT32_MAX;
    if (reply->code == CS_MM_NO_ERROR) {
        /* A handle's four-byte master pointer precedes its payload. */
        const uint32_t base = reply->value + (handle ? CS_STARTUP_HANDLE_MASTER_BYTES : 0u);
        if (handle)
            put_guest_long((volatile uint8_t *)(uintptr_t)reply->value, base);
        if (word & 0x0200u) {
            volatile uint8_t *payload = (volatile uint8_t *)(uintptr_t)base;
            for (uint32_t i = 0; i < size; ++i)
                payload[i] = 0;
        }
    }
    cs_mac_memory_error = reply->code;
    return reply->value;
}

/* SPEC-0166, called by the CompactMem stubs: the word is A04C (current zone) or A44C (system zone). The result is the
 * largest allocatable block; UINT32_MAX is a contract fault. */
uint32_t cs_mac_compact_startup_mem(uint32_t word)
{
    uint32_t largest;
    if (!cs_startup_compact_mem(&heap, cs_mac_current_zone, cs_mac_application_limit, (uint16_t)word, &largest))
        return UINT32_MAX;
    cs_mac_memory_error = 0;
    return largest;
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
    cs_startup_zone_records((volatile uint8_t *)(uintptr_t)CS_STARTUP_SYS_ZONE,
                            (volatile uint8_t *)(uintptr_t)CS_STARTUP_APP_ZONE);
    cs_startup_scrap_seed((volatile uint8_t *)(uintptr_t)CS_STARTUP_SCRAP_ADDRESS);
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
        cs_trap_set(&phase.traps,0x0c,(uint32_t)(uintptr_t)cs_mac_get_file_info)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x195,(uint32_t)(uintptr_t)cs_mac_init_resources)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x1a0,(uint32_t)(uintptr_t)cs_mac_get_resource)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x1a3,(uint32_t)(uintptr_t)cs_mac_release_resource)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x192,(uint32_t)(uintptr_t)cs_mac_detach_resource)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x0fe,(uint32_t)(uintptr_t)cs_mac_init_fonts)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x1c9,(uint32_t)(uintptr_t)cs_mac_sys_error)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x1f2,(uint32_t)(uintptr_t)cs_mac_launch)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x1f0,(uint32_t)(uintptr_t)cs_mac_load_seg)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x6e,(uint32_t)(uintptr_t)cs_mac_init_graf)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x112,(uint32_t)(uintptr_t)cs_mac_init_windows)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x130,(uint32_t)(uintptr_t)cs_mac_init_menus)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x1bf,(uint32_t)(uintptr_t)cs_mac_get_menu)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x135,(uint32_t)(uintptr_t)cs_mac_insert_menu)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x1f9,(uint32_t)(uintptr_t)cs_mac_info_scrap)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x1fc,(uint32_t)(uintptr_t)cs_mac_zero_scrap)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x1cc,(uint32_t)(uintptr_t)cs_mac_te_init)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x1d2,(uint32_t)(uintptr_t)cs_mac_te_new)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x17b,(uint32_t)(uintptr_t)cs_mac_init_dialogs)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x1e6,(uint32_t)(uintptr_t)cs_mac_init_all_packs)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x1b9,(uint32_t)(uintptr_t)cs_mac_get_cursor)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x051,(uint32_t)(uintptr_t)cs_mac_set_cursor)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x110,(uint32_t)(uintptr_t)cs_mac_get_wmgr_port)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x06f,(uint32_t)(uintptr_t)cs_mac_open_port)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x073,(uint32_t)(uintptr_t)cs_mac_set_port)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x074,(uint32_t)(uintptr_t)cs_mac_get_port)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x0d8,(uint32_t)(uintptr_t)cs_mac_new_rgn)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x0df,(uint32_t)(uintptr_t)cs_mac_rect_rgn)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x0de,(uint32_t)(uintptr_t)cs_mac_set_rect_rgn)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x087,(uint32_t)(uintptr_t)cs_mac_text_font)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x088,(uint32_t)(uintptr_t)cs_mac_text_face)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x089,(uint32_t)(uintptr_t)cs_mac_text_mode)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x08a,(uint32_t)(uintptr_t)cs_mac_text_size)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x08d,(uint32_t)(uintptr_t)cs_mac_char_width)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x170,(uint32_t)(uintptr_t)cs_mac_get_next_event)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x171,(uint32_t)(uintptr_t)cs_mac_get_next_event)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x36,(uint32_t)(uintptr_t)cs_mac_more_masters)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x2d,(uint32_t)(uintptr_t)cs_mac_set_appl_limit)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x23,(uint32_t)(uintptr_t)cs_mac_dispos_handle)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x1e,(uint32_t)(uintptr_t)cs_mac_new_ptr)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x22,(uint32_t)(uintptr_t)cs_mac_new_handle)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x4c,(uint32_t)(uintptr_t)cs_mac_compact_mem)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x57,(uint32_t)(uintptr_t)cs_mac_set_appl_base)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x2c,(uint32_t)(uintptr_t)cs_mac_init_appl_zone)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x4f,(uint32_t)(uintptr_t)cs_mac_rdrvr_install)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x32,(uint32_t)(uintptr_t)cs_mac_flush_events)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x0f,(uint32_t)(uintptr_t)cs_mac_mount_vol)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x2e,(uint32_t)(uintptr_t)cs_mac_block_move)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x52,(uint32_t)(uintptr_t)cs_mac_hide_cursor)==CS_TRAP_OK &&
        cs_trap_set(&phase.traps,0x53,(uint32_t)(uintptr_t)cs_mac_show_cursor)==CS_TRAP_OK;
}
