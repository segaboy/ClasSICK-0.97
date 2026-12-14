/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#ifndef CLASSICK_SYSTEM1_BANKED_SERVICES_H
#define CLASSICK_SYSTEM1_BANKED_SERVICES_H
#include "../../core/cpu/m68k-transfer.h"

/* SPEC-0124. Explicit GetTrapAddress-only opt-in; all other A-lines refuse.
 * Ordinary instructions delegate after a guarded routing fetch. The native
 * directory, complete backend/guard contexts and every control are stable,
 * aligned, live, disjoint and excluded from guest backing. No active manager,
 * reentry, DMA, hidden references or pointer retention. Current directory is
 * read-only. Final six-byte scratch commit is atomic before frame publication.
 * Existing guarded execution entry points continue to refuse all A-lines. */
cs_m68k_result cs_s1_banked_step(const cs_m68k_transfer_backend *backend,
    const cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard);
/* SPEC-0129: separate explicit Get+canonical A047 Set profile. Same native
 * envelope and immutable/exclusive call lifetime. Set prepares one directory
 * delta; after the final atomic six-byte RAM write, its directory assignment
 * and frame publication cannot fail. No guest patch dispatch, active manager,
 * A147 or other A-line expansion. The Get-only entry above is unchanged. */
cs_m68k_result cs_s1_banked_trap_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard);
/* SPEC-0135. Each CPU owner supplies a zero-initialized, disjoint private
 * state and retains it with the same directory, guest memory and stack. */
#define CS_S1_PATCH_DEPTH 4
typedef struct {
    uint32_t slot,continuation,a0,a1,d1,d2;
    uint16_t word;
} cs_s1_patch_call;
typedef struct {
    unsigned depth;
    cs_s1_patch_call calls[CS_S1_PATCH_DEPTH];
} cs_s1_patch_state;
cs_m68k_result cs_s1_banked_patch_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state);

/* SPEC-0146. The standalone 286 runtime owns the exclusive fixed RAM map,
 * heap and service callback. Admission precedes delegation: a RAM patch
 * takes priority and only the bound original NewPtr token enters native C.
 * The callback preflights all of its writes before publishing the result. */
#define CS_S1_STARTUP_NEW_PTR_TOKEN UINT32_C(0x400004)
typedef cs_m68k_result (*cs_s1_startup_newptr_fn)(const cs_trap_frame *before,
    cs_trap_frame *proposed,cs_m68k_bus_report *report,uint32_t scratch,
    const cs_m68k_guard *guard);
cs_m68k_result cs_s1_banked_startup_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_newptr_fn newptr);

/* The disk-startup profile also admits synchronous PBMountVol to its bound
 * directory token. Both callbacks run after RAM patch precedence and
 * preflight of the exception scratch area. */
#define CS_S1_STARTUP_MOUNT_VOL_TOKEN UINT32_C(0x400006)
typedef cs_s1_startup_newptr_fn cs_s1_startup_service_fn;
cs_m68k_result cs_s1_banked_volume_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount);

/* Native disk-startup entry with BlockMove. Guest RAM replacements are
 * resolved before any native callback. Existing profiles keep their scope. */
#define CS_S1_STARTUP_BLOCK_MOVE_TOKEN UINT32_C(0x400008)
/* Four immutable 68k entries exposed only by the installed 286 profile. */
#define CS_S1_HIDE_CURSOR_TOKEN UINT32_C(0x40000a)
#define CS_S1_SHOW_CURSOR_TOKEN UINT32_C(0x40000e)
#define CS_S1_HIDE_LEVEL_TOKEN UINT32_C(0x400012)
#define CS_S1_SHOW_LEVEL_TOKEN UINT32_C(0x400016)
#define CS_S1_CURSOR_STATE UINT32_C(0x08d0)
#define CS_S1_STARTUP_OPEN_TOKEN UINT32_C(0x40001a)
#define CS_S1_STARTUP_OPEN_RF_TOKEN UINT32_C(0x40001c)
#define CS_S1_STARTUP_GET_EOF_TOKEN UINT32_C(0x40001e)
#define CS_S1_STARTUP_CLOSE_TOKEN UINT32_C(0x400020)
cs_m68k_result cs_s1_banked_disk_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount,cs_s1_startup_service_fn move);
/* The installed file profile also admits synchronous PBOpen after patch lookup. */
cs_m68k_result cs_s1_banked_file_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount,
    cs_s1_startup_service_fn move,cs_s1_startup_service_fn open_file);
/* File callback also receives exact PBOpenRF and PBGetEOF words routed to
 * the corresponding native tokens. Guest RAM patches take precedence. */
cs_m68k_result cs_s1_banked_fork_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount,
    cs_s1_startup_service_fn move,cs_s1_startup_service_fn file);
/* InitResources uses the caller's Pascal result word. The last callback
 * receives that result address in place of OS-trap exception scratch. */
#define CS_S1_INIT_RESOURCES_TOKEN UINT32_C(0x400022)
/* SPEC-0156. Only the resource-startup profile admits A057. Its existing
 * heap callback handles this word as well as NewPtr. Other profiles refuse. */
#define CS_S1_SET_APPL_BASE_TOKEN UINT32_C(0x400026)
cs_m68k_result cs_s1_banked_resource_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount,
    cs_s1_startup_service_fn move,cs_s1_startup_service_fn file,cs_s1_startup_service_fn init_resources);

/* GetResource ($A9A0). The last callback receives the address of the caller's result
 * long; the ID word lies 6 bytes below it and the type long 4 bytes below it. A RAM
 * patch on slot 0x1a0 takes priority, otherwise only this token enters native code.
 * A trap-word call finishes with its arguments popped (a7 + 6). A token call has its
 * return PC moved over them, so the entry's RTS lands on the result. */
#define CS_S1_GET_RESOURCE_TOKEN UINT32_C(0x40002a)
cs_m68k_result cs_s1_banked_get_resource_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount,
    cs_s1_startup_service_fn move,cs_s1_startup_service_fn file,
    cs_s1_startup_service_fn init_resources,cs_s1_startup_service_fn get_resource);
/* InitFonts ($A8FE): a Pascal procedure with no argument and no result. The last callback
 * receives the address just past the call's own return PC (the caller's stack top once it
 * returns). A RAM patch on slot 0x0fe takes priority, otherwise only this token enters native
 * code. Both a trap-word call and a token call finish with the stack as it was. */
#define CS_S1_INIT_FONTS_TOKEN UINT32_C(0x40002e)
cs_m68k_result cs_s1_banked_init_fonts_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount,
    cs_s1_startup_service_fn move,cs_s1_startup_service_fn file,
    cs_s1_startup_service_fn init_resources,cs_s1_startup_service_fn get_resource,
    cs_s1_startup_service_fn init_fonts);
/* SysError ($A9C9): a Pascal procedure whose single INTEGER argument arrives in D0. The last callback receives
 * the address just past the call's own return PC. A RAM patch on slot 0x1c9 takes priority, otherwise only this
 * token enters native code. Both a trap-word call and a token call finish with the stack as it was. */
#define CS_S1_SYS_ERROR_TOKEN UINT32_C(0x400032)
cs_m68k_result cs_s1_banked_sys_error_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount,
    cs_s1_startup_service_fn move,cs_s1_startup_service_fn file,
    cs_s1_startup_service_fn init_resources,cs_s1_startup_service_fn get_resource,
    cs_s1_startup_service_fn init_fonts,cs_s1_startup_service_fn sys_error);
/* NewHandle ($A122 with the SYS and CLEAR flags, SPEC-0161). Only this profile admits it: the existing heap
 * callback handles the word as well as NewPtr. A RAM patch on slot 0x22 takes priority, otherwise only this
 * token enters native code. Other profiles refuse the word as before. */
#define CS_S1_STARTUP_NEW_HANDLE_TOKEN UINT32_C(0x400034)
cs_m68k_result cs_s1_banked_new_handle_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount,
    cs_s1_startup_service_fn move,cs_s1_startup_service_fn file,
    cs_s1_startup_service_fn init_resources,cs_s1_startup_service_fn get_resource,
    cs_s1_startup_service_fn init_fonts,cs_s1_startup_service_fn sys_error);

/* InitApplZone ($A02C, SPEC-0162). A superset of the NewHandle profile: the same heap callback also
 * handles this word. A RAM patch on slot 0x2c takes priority, otherwise only this token enters native
 * code. Other profiles refuse the word as before. */
#define CS_S1_STARTUP_INIT_APPL_ZONE_TOKEN UINT32_C(0x400036)
cs_m68k_result cs_s1_banked_init_appl_zone_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount,
    cs_s1_startup_service_fn move,cs_s1_startup_service_fn file,
    cs_s1_startup_service_fn init_resources,cs_s1_startup_service_fn get_resource,
    cs_s1_startup_service_fn init_fonts,cs_s1_startup_service_fn sys_error);

/* A04F (SPEC-0163). The trap tables of several public toolchains name it _RDrvrInstall; no source this project may
 * use documents its arguments, result or effects. This profile therefore only ACCEPTS the word as a labelled scope
 * boundary: it changes no register except the condition codes (set from D0.W as for any OS trap), no zone and no
 * guest memory beyond the trap-return frame, and it does not install a driver. A superset of the InitApplZone
 * profile: the same heap callback is entered. A RAM patch on slot 0x4f takes priority, otherwise only this token
 * enters native code. Other profiles refuse the word as before. */
#define CS_S1_STARTUP_RDRVR_INSTALL_TOKEN UINT32_C(0x400038)
cs_m68k_result cs_s1_banked_rdrvr_install_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount,
    cs_s1_startup_service_fn move,cs_s1_startup_service_fn file,
    cs_s1_startup_service_fn init_resources,cs_s1_startup_service_fn get_resource,
    cs_s1_startup_service_fn init_fonts,cs_s1_startup_service_fn sys_error);

/* ReleaseResource ($A9A3, SPEC-0164). A superset of the A04F profile: the GetResource callback also handles this
 * word, with the handle argument at `result`. A RAM patch on slot 0x1a3 takes priority and pops the four argument
 * bytes like any Pascal procedure; otherwise only this token enters native code, and a saved-entry call (the token's
 * own thunk, A9A3 followed by RTS) has its return PC above the handle. Other profiles refuse the word as before. */
#define CS_S1_RELEASE_RESOURCE_TOKEN UINT32_C(0x40003a)
cs_m68k_result cs_s1_banked_release_resource_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount,
    cs_s1_startup_service_fn move,cs_s1_startup_service_fn file,
    cs_s1_startup_service_fn init_resources,cs_s1_startup_service_fn get_resource,
    cs_s1_startup_service_fn init_fonts,cs_s1_startup_service_fn sys_error);

/* DetachResource ($A992, SPEC-0165). A superset of the ReleaseResource profile: the same callback handles this word
 * with the handle argument at `result`; a RAM patch on slot 0x192 takes priority, and only this token enters native
 * code. A saved-entry call (the token's own thunk, A992 followed by RTS) has its return PC above the handle. Other
 * profiles refuse the word as before. */
#define CS_S1_DETACH_RESOURCE_TOKEN UINT32_C(0x40003e)
cs_m68k_result cs_s1_banked_detach_resource_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount,
    cs_s1_startup_service_fn move,cs_s1_startup_service_fn file,
    cs_s1_startup_service_fn init_resources,cs_s1_startup_service_fn get_resource,
    cs_s1_startup_service_fn init_fonts,cs_s1_startup_service_fn sys_error);

/* CompactMem ($A04C current zone, $A44C system zone; SPEC-0166). A superset of the DetachResource profile: the heap
 * callback that serves NewPtr also handles these two words, reading D0 (ignored) and TheZone/ApplLimit and returning
 * the largest allocatable block in D0 with every other register kept. A RAM patch on slot 0x4c takes priority,
 * otherwise only this token enters native code; it has no thunk bytes, like the NewPtr token. Other profiles refuse
 * both words as before. */
#define CS_S1_STARTUP_COMPACT_MEM_TOKEN UINT32_C(0x400042)
cs_m68k_result cs_s1_banked_compact_mem_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount,
    cs_s1_startup_service_fn move,cs_s1_startup_service_fn file,
    cs_s1_startup_service_fn init_resources,cs_s1_startup_service_fn get_resource,
    cs_s1_startup_service_fn init_fonts,cs_s1_startup_service_fn sys_error);

/* GetFileInfo ($A00C, by name; SPEC-0167). A superset of the CompactMem profile: the callback that serves Open and
 * the fork calls also serves this word (it reads the parameter block, so it needs the 80-byte block in guest RAM and
 * writes only ioResult and the fifty output bytes). A RAM patch on slot 0x0c wins, otherwise only this token enters
 * native code; it has no thunk bytes. Other profiles refuse the word as before. */
#define CS_S1_STARTUP_GET_FILE_INFO_TOKEN UINT32_C(0x400044)
cs_m68k_result cs_s1_banked_get_file_info_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount,
    cs_s1_startup_service_fn move,cs_s1_startup_service_fn file,
    cs_s1_startup_service_fn init_resources,cs_s1_startup_service_fn get_resource,
    cs_s1_startup_service_fn init_fonts,cs_s1_startup_service_fn sys_error);
#endif
