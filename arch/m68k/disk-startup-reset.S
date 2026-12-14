/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
    .global cs_mac_current_zone,cs_mac_application_limit,cs_mac_memory_error
    .set cs_mac_current_zone,0x0118
    .set cs_mac_application_limit,0x0130
    .set cs_mac_memory_error,0x0220
    .global cs_mac_default_vcb,cs_mac_vcb_flags,cs_mac_vcb_head,cs_mac_vcb_tail
    .set cs_mac_default_vcb,0x0352
    .set cs_mac_vcb_flags,0x0356
    .set cs_mac_vcb_head,0x0358
    .set cs_mac_vcb_tail,0x035c
    .global cs_mac_jhide_cursor,cs_mac_jshow_cursor,cs_mac_cursor_level
    .set cs_mac_jhide_cursor,0x0800
    .global cs_mac_jscrn_size
    .set cs_mac_jscrn_size,0x0810
    .set cs_mac_jshow_cursor,0x0804
    .set cs_mac_cursor_level,0x08d0
    .global cs_mac_top_map,cs_mac_system_map_handle,cs_mac_system_ref,cs_mac_current_ref
    .set cs_mac_top_map,0xa50
    .set cs_mac_system_map_handle,0xa54
    .set cs_mac_system_ref,0xa58
    .set cs_mac_current_ref,0xa5a
    .global cs_mac_resource_load,cs_mac_resource_error,cs_mac_system_filename
    .set cs_mac_resource_load,0xa5e
    .set cs_mac_resource_error,0xa60
    .global cs_mac_menu_list
    .set cs_mac_menu_list,0xa1c
    .global cs_mac_te_scrap_length,cs_mac_te_scrap_handle,cs_mac_current_cursor
    .set cs_mac_te_scrap_length,0xab0
    .set cs_mac_te_scrap_handle,0xab4
    .set cs_mac_current_cursor,0x844
    .set cs_mac_system_filename,0xad8
    .section .vectors,"a"
    .global cs_mac_startup_vectors
cs_mac_startup_vectors:
    .long 0x4000,cs_mac_reset
    .rept 8
    .long cs_mac_startup_stop
    .endr
    .long cs_mac_startup_line_a
    .rept 53
    .long cs_mac_startup_stop
    .endr
    .section .seal,"a"
    .long 0

    .text
    .global cs_mac_reset
cs_mac_reset:
    move.w #0x2700,%sr
    /* Reset enters at the permanent ROM address. Release the low overlay
       before publishing the RAM exception vectors or using the C stack. */
    move.b #0x48,0xEFFFFE
    move.b #0x58,0xEFE7FE
    lea cs_mac_startup_vectors,%a0
    suba.l %a1,%a1
    moveq #63,%d0
.Lvectors:
    move.l (%a0)+,(%a1)+
    dbra %d0,.Lvectors
    lea __data_load,%a0
    lea __data_start,%a1
    lea __data_end,%a2
.Lcopy:
    cmpa.l %a2,%a1
    bcc.s .Lzero_start
    move.b (%a0)+,(%a1)+
    bra.s .Lcopy
.Lzero_start:
    lea __bss_start,%a1
    lea __bss_end,%a2
.Lzero:
    cmpa.l %a2,%a1
    bcc.s .Lload
    clr.b (%a1)+
    bra.s .Lzero
.Lload:
    jsr cs_mac_load_startup_disk
    tst.l %d0
    beq.w cs_mac_startup_stop

    /* Development handoff profile. The disk takes control directly. */
    move.l #0x7800,%sp
    movea.l #0x8000,%a0
    suba.l %a1,%a1
    suba.l %a2,%a2
    suba.l %a3,%a3
    suba.l %a4,%a4
    suba.l %a5,%a5
    suba.l %a6,%a6
    moveq #0,%d0
    moveq #0,%d1
    moveq #0,%d2
    moveq #0,%d3
    moveq #0,%d4
    moveq #0,%d5
    moveq #0,%d6
    moveq #0,%d7
    move.w #0x2700,%sr
    jmp 0x8002

    /* With D0-D2/A0-A1 saved, SR and the faulting PC are at 20/22(SP).
       Select the continuation before calling guest code: the routine may
       update its own entry or the caller's trap word before returning. */
    .global cs_mac_startup_line_a
cs_mac_startup_line_a:
    movem.l %d0-%d2/%a0-%a1,-(%sp)
    move.w 20(%sp),%d1
    andi.w #0xa000,%d1
    cmpi.w #0x2000,%d1
    bne.w cs_mac_startup_stop
    move.l 22(%sp),%d1
    btst #0,%d1
    bne.w cs_mac_startup_stop
    cmpi.l #0x410000,%d1
    bcc.w cs_mac_startup_stop
    movea.l %d1,%a0
    moveq #0,%d1
    move.w (%a0),%d1
    addq.l #2,22(%sp)
    btst #11,%d1
    bne.s .Ltoolbox
    btst #8,%d1
    bne.s .Lreturns_a0
    pea .Lrestore_a0
    bra.s .Llookup
.Lreturns_a0:
    pea .Lrestore_regs
.Llookup:
    move.l %d1,-(%sp)
    jsr cs_mac_trap_target
    .global cs_mac_os_lookup_return
cs_mac_os_lookup_return:
    addq.l #4,%sp
    tst.l %d0
    beq.w cs_mac_startup_stop
    move.l %d0,-(%sp)
    movem.l 8(%sp),%d0-%d2/%a0-%a1
    rts                         /* enter handler; its RTS pops our continuation */
.Lrestore_a0:
    movea.l 12(%sp),%a0
.Lrestore_regs:
    tst.w %d0
    move.w %sr,%d1
    andi.w #0x000f,%d1
    andi.w #0xfff0,20(%sp)
    or.w %d1,20(%sp)
    move.l 4(%sp),%d1
    move.l 8(%sp),%d2
    movea.l 16(%sp),%a1
    lea 20(%sp),%sp
    .global cs_mac_startup_service_return
cs_mac_startup_service_return:
    rte

    /* A no-argument Toolbox procedure sees the guest's return PC at (SP).
       Slide the exception frame down four bytes, keeping that PC above it.
       RTE restores the caller's SR and enters the chosen procedure. */
.Ltoolbox:
    move.l %d1,-(%sp)
    jsr cs_mac_trap_target
    .global cs_mac_toolbox_lookup_return
cs_mac_toolbox_lookup_return:
    addq.l #4,%sp
    tst.l %d0
    beq.w cs_mac_startup_stop
    movea.l 16(%sp),%a1
    move.w 20(%sp),16(%sp)
    move.l %d0,18(%sp)
    movem.l (%sp)+,%d0-%d2/%a0
    rte

    /* Actual ROM addresses returned by GetTrapAddress. The only C result
       allowed out of the direct Get wrapper is A0; direct calls retain CCR. */
    .global cs_mac_get_trap_address
cs_mac_get_trap_address:
    move.w %sr,-(%sp)
    movem.l %d0-%d1/%a1,-(%sp)
    move.l %d0,-(%sp)
    jsr cs_mac_trap_get_value
    addq.l #4,%sp
    tst.l %d0
    beq.s cs_mac_startup_stop
    movea.l %d0,%a0
    movem.l (%sp)+,%d0-%d1/%a1
    move.w (%sp)+,%ccr
    rts

    .global cs_mac_set_trap_address
cs_mac_set_trap_address:
    move.w %sr,-(%sp)
    movem.l %d0-%d1/%a0-%a1,-(%sp)
    move.l %a0,-(%sp)
    move.l %d0,-(%sp)
    jsr cs_mac_trap_set_value
    addq.l #8,%sp
    tst.l %d0
    beq.s cs_mac_startup_stop
    movem.l (%sp)+,%d0-%d1/%a0-%a1
    move.w (%sp)+,%ccr
    rts

    .global cs_mac_startup_stop
cs_mac_startup_stop:
    stop #0x2700
    bra.s cs_mac_startup_stop

    /* SPEC-0155. Caller-owned height and width, Pascal argument cleanup.
       Keep this leaf position independent for the installed 286. */
    .global cs_mac_screen_size,cs_mac_screen_size_end
cs_mac_screen_size:
    move.l %a0,-(%sp)
    movea.l 8(%sp),%a0
    move.w #342,(%a0)
    movea.l 12(%sp),%a0
    move.w #512,(%a0)
    movea.l (%sp)+,%a0
    move.l (%sp),8(%sp)
    addq.l #8,%sp
    rts
cs_mac_screen_size_end:

    /* SPEC-0156: a start below the current system-zone end is ignored.
       The fixed startup profile cannot grow or reset the application zone. */
    .global cs_mac_set_appl_base
cs_mac_set_appl_base:
    cmpa.l #0xa000,%a0
    bcc.w cs_mac_startup_stop
    move.w #0,%d0
    move.w %d0,cs_mac_memory_error
    rts

    /* The trap directory holds the wrappers. A saved wrapper reads the
       current low-memory hook even if the directory has since been patched. */
    .macro cursor_hook slot
    subq.l #4,%sp
    move.w %sr,-(%sp)
    move.l \slot,2(%sp)
    move.w (%sp)+,%ccr
    rts
    .endm
    .global cs_mac_hide_cursor,cs_mac_show_cursor
cs_mac_hide_cursor:
    cursor_hook cs_mac_jhide_cursor
cs_mac_show_cursor:
    cursor_hook cs_mac_jshow_cursor

    /* This startup profile owns no drawn cursor or saved background.
       Only the guest's signed nesting level changes. */
    .global cs_mac_hide_cursor_level,cs_mac_show_cursor_level
cs_mac_hide_cursor_level:
    move.w %sr,-(%sp)
    tst.w cs_mac_cursor_level
    bmi.s .Lhide_negative
    move.w #-1,cs_mac_cursor_level
    bra.s .Lcursor_done
.Lhide_negative:
    cmpi.w #-32768,cs_mac_cursor_level
    beq.s .Lcursor_done
    subq.w #1,cs_mac_cursor_level
    bra.s .Lcursor_done
cs_mac_show_cursor_level:
    move.w %sr,-(%sp)
    tst.w cs_mac_cursor_level
    bmi.s .Lshow_negative
    clr.w cs_mac_cursor_level
    bra.s .Lcursor_done
.Lshow_negative:
    addq.w #1,cs_mac_cursor_level
.Lcursor_done:
    move.w (%sp)+,%ccr
    .global cs_mac_cursor_level_return
cs_mac_cursor_level_return:
    rts

    /* Pascal function without arguments. The caller has reserved a word
       immediately above the return PC. Use only our stack for disk I/O. */
    .global cs_mac_init_resources,cs_mac_init_resources_return
cs_mac_init_resources:
    move.w %sr,__mount_stack_top-2
    ori.w #0x0700,%sr
    movem.l %d0-%d1/%a0-%a1/%a7,__mount_stack_top-22
    movea.l %sp,%a0
    lea __mount_stack_top-22,%sp
    move.l %a0,-(%sp)
    jsr cs_mac_initialize_resources
    tst.l %d0
    beq.s .Linit_refused
    movea.l __mount_stack_top-6,%a0
    move.w %d0,4(%a0)
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
cs_mac_init_resources_return:
    rts
.Linit_refused:
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    bra.w cs_mac_startup_stop

    /* The directory publishes the plain entry for direct JSR. The selector
       for a mediated call comes from its actual instruction. */
    .global cs_mac_new_ptr
cs_mac_new_ptr:
    move.l #0xa11e,-(%sp)
    bra.s .Lnew_ptr
    .global cs_mac_new_ptr_clear
cs_mac_new_ptr_clear:
    move.l #0xa31e,-(%sp)
    bra.s .Lnew_ptr
    .global cs_mac_new_ptr_sys
cs_mac_new_ptr_sys:
    move.l #0xa51e,-(%sp)
    bra.s .Lnew_ptr
    .global cs_mac_new_ptr_sys_clear
cs_mac_new_ptr_sys_clear:
    move.l #0xa71e,-(%sp)
    .global cs_mac_new_ptr_dispatch
cs_mac_new_ptr_dispatch:
.Lnew_ptr:
    move.w %sr,-(%sp)
    movem.l %d0-%d1/%a1,-(%sp)
    move.l 14(%sp),-(%sp)
    move.l %d0,-(%sp)
    jsr cs_mac_allocate_startup_ptr
    lea 8(%sp),%sp
    cmpi.l #-1,%d0
    beq.w cs_mac_startup_stop
    movea.l %d0,%a0
    movem.l (%sp)+,%d0-%d1/%a1
    move.w (%sp)+,%ccr
    addq.l #4,%sp
    cmpa.l #0,%a0
    beq.s cs_mac_new_ptr_failure
    .global cs_mac_new_ptr_success
cs_mac_new_ptr_success:
    clr.w %d0
    rts
    .global cs_mac_new_ptr_failure
cs_mac_new_ptr_failure:
    move.w cs_mac_memory_error,%d0
    rts

    /* NewHandle shares the allocation path: the pushed word selects the handle rules and the SYS and CLEAR flags. */
    .global cs_mac_new_handle
cs_mac_new_handle:
    move.l #0xa122,-(%sp)
    bra.s .Lnew_ptr
    .global cs_mac_new_handle_clear
cs_mac_new_handle_clear:
    move.l #0xa322,-(%sp)
    bra.s .Lnew_ptr
    .global cs_mac_new_handle_sys
cs_mac_new_handle_sys:
    move.l #0xa522,-(%sp)
    bra.s .Lnew_ptr
    .global cs_mac_new_handle_sys_clear
cs_mac_new_handle_sys_clear:
    move.l #0xa722,-(%sp)
    bra.s .Lnew_ptr

    /* SPEC-0162: InitApplZone. The C helper discards the application zone, makes it current and
       clears the memory-error word; every register and the caller's flags are preserved except D0. */
    .global cs_mac_init_appl_zone
cs_mac_init_appl_zone:
    move.w %sr,-(%sp)
    movem.l %d0-%d1/%a0-%a1,-(%sp)
    jsr cs_mac_reset_application_zone
    movem.l (%sp)+,%d0-%d1/%a0-%a1
    move.w (%sp)+,%ccr
    clr.w %d0
    rts

    /* SPEC-0166: CompactMem. D0 on entry is ignored (nothing can move). D0 on exit is the largest allocatable block of
       the zone the pushed word names; every other register and the caller's X flag are preserved, and N and Z follow
       the low word of D0 (SPEC-0023). The C helper writes the memory-error word; a refused word stops the profile. */
    .global cs_mac_compact_mem
cs_mac_compact_mem:
    move.l #0xa04c,-(%sp)
    bra.s .Lcompact_mem
    .global cs_mac_compact_mem_sys
cs_mac_compact_mem_sys:
    move.l #0xa44c,-(%sp)
.Lcompact_mem:
    move.w %sr,-(%sp)
    movem.l %d1/%a0-%a1,-(%sp)
    move.l 14(%sp),-(%sp)
    jsr cs_mac_compact_startup_mem
    addq.l #4,%sp
    cmpi.l #-1,%d0
    beq.w cs_mac_startup_stop
    movem.l (%sp)+,%d1/%a0-%a1
    move.w (%sp)+,%ccr
    addq.l #4,%sp
    tst.w %d0
    rts

    /* SPEC-0175: MoreMasters (A036). No argument. The C helper takes one block of master pointers from the current zone
       and returns the memory error, zero or memFullErr, sign-extended: D0 on exit. A0, D1, A1 and every other register
       are preserved, as is the caller's X flag; N and Z follow the result like the other Memory Manager traps. */
    .global cs_mac_more_masters
cs_mac_more_masters:
    move.w %sr,-(%sp)
    movem.l %d1/%a0-%a1,-(%sp)
    jsr cs_mac_more_masters_request
    cmpi.l #-1,%d0
    beq.w cs_mac_startup_stop
    movem.l (%sp)+,%d1/%a0-%a1
    move.w (%sp)+,%ccr
    tst.w %d0
    rts

    /* SPEC-0180: SetApplLimit (A02D). A0 = zoneLimit. The C helper lowers an over-high limit to the profile's minimum
       stack, stores ApplLimit and returns noErr, or returns -1 for what the profile cannot model. D0.W is the result
       code on exit; A0, D1, A1 and every other register are preserved, as is the caller's X flag; N and Z follow D0. */
    .global cs_mac_set_appl_limit
cs_mac_set_appl_limit:
    move.w %sr,-(%sp)
    movem.l %d1/%a0-%a1,-(%sp)
    move.l %a0,-(%sp)
    jsr cs_mac_set_appl_limit_request
    addq.l #4,%sp
    cmpi.l #-1,%d0
    beq.w cs_mac_startup_stop
    movem.l (%sp)+,%d1/%a0-%a1
    move.w (%sp)+,%ccr
    tst.w %d0
    rts

    /* SPEC-0181: DisposHandle (A023). A0 = handle. The C helper returns the result code sign-extended in D0 (a NIL
       handle: nilHandleErr) or -1 for a handle the profile cannot release. A0, D1, A1 and every other register are
       preserved, as is the caller's X flag; N and Z follow D0.W. */
    .global cs_mac_dispos_handle
cs_mac_dispos_handle:
    move.w %sr,-(%sp)
    movem.l %d1/%a0-%a1,-(%sp)
    move.l %a0,-(%sp)
    jsr cs_mac_dispos_handle_request
    addq.l #4,%sp
    cmpi.l #-1,%d0
    beq.w cs_mac_startup_stop
    movem.l (%sp)+,%d1/%a0-%a1
    move.w (%sp)+,%ccr
    tst.w %d0
    rts

    /* SPEC-0182: TEInit (A9CC). No argument and no result. The C helper allocates the TextEdit scrap handle; it
       returns 0 for what the profile cannot do and the profile stops. Every register and the caller's flags are
       preserved. */
    .global cs_mac_te_init
cs_mac_te_init:
    move.w %sr,-(%sp)
    movem.l %d0-%d1/%a0-%a1,-(%sp)
    jsr cs_mac_te_init_request
    tst.l %d0
    beq.w cs_mac_startup_stop
    movem.l (%sp)+,%d0-%d1/%a0-%a1
    move.w (%sp)+,%ccr
    rts

    /* SPEC-0184: InitAllPacks (A9E6). No argument and no result. Apple's Package Manager reference says it loads the
       packages into memory (and the call is made for every launch). The profile serves no package routine, so none
       can be called and no package is loaded: the call is accepted with no effect. No register, flag or memory byte is
       changed. */
    .global cs_mac_init_all_packs
cs_mac_init_all_packs:
    rts

    /* SPEC-0163: A04F. Trap tables in several public toolchains name it _RDrvrInstall, but no source this
       project may use documents what it does. It is accepted as a scope boundary with no effect: no register,
       flag or memory byte is changed here (the dispatcher's own D0 word test still sets the flags). */
    .global cs_mac_rdrvr_install
cs_mac_rdrvr_install:
    rts

    /* SPEC-0170: FlushEvents (A032), D0.W = whichMask, D0 high word = stopMask. No component of this profile posts or
       queues an event, so the Operating System event queue is empty by construction and every event the call would
       remove is already gone: D0.W is 0 ("all events were removed", Inside Macintosh: Toolbox Essentials), nothing else
       changes. When any event source is added this service must honor the masks and be revisited. */
    .global cs_mac_flush_events
cs_mac_flush_events:
    clr.w %d0
    rts

    /* Synchronous file services use the private IWM stack. Pass the
       exact live guest return span so their parameter writes cannot alias it. */
    .macro file_request routine, selector
    move.w %sr,-(%sp)
    ori.w #0x0700,%sr           /* IWM reads require masked interrupts. */
    movem.l %d0-%d1/%a0-%a1,-(%sp)
    move.l %sp,%d0
    cmpi.l #0x400000,%d0
    bcc.w cs_mac_startup_stop
    andi.l #0x1ffff,%d0
    move.l %d0,%d1
    addi.l #22,%d1              /* Caller top for a direct JSR. */
    cmpi.l #.Lrestore_a0,18(%sp)
    bne.s .Lfile_stack\@
    addi.l #26,%d1              /* Additional saved registers and exception frame. */
.Lfile_stack\@:
    cmpi.l #0x20000,%d1
    bhi.w cs_mac_startup_stop
    cmpi.l #0x828,%d0
    bcs.w cs_mac_startup_stop
    cmpi.l #__map_work_end,%d0
    bcc.s .Lfile_call\@
    cmpi.l #0xb00,%d1
    bhi.w cs_mac_startup_stop
.Lfile_call\@:
    movea.l %sp,%a1
    lea __mount_stack_top,%sp
    move.l %a1,-(%sp)           /* Original stack and active guest return span. */
    .ifnb \selector
    move.l #\selector,-(%sp)
    .endif
    move.l %d1,-(%sp)
    move.l %d0,-(%sp)
    move.l %a0,-(%sp)
    jsr \routine
    lea 12(%sp),%sp
    .ifnb \selector
    addq.l #4,%sp
    .endif
    movea.l (%sp)+,%a1
    movea.l %a1,%sp
    cmpi.l #0x10000,%d0
    beq.w cs_mac_startup_stop
    .endm

    .global cs_mac_mount_vol
cs_mac_mount_vol:
    file_request cs_mac_mount_request
    tst.w %d0
    bne.s cs_mac_mount_vol_failure
    .global cs_mac_mount_vol_success
cs_mac_mount_vol_success:
    clr.w 2(%sp)                /* Write noErr into saved D0 low. */
    bra.s .Lmount_return
    .global cs_mac_mount_vol_failure
cs_mac_mount_vol_failure:
    move.w %d0,2(%sp)
.Lmount_return:
    movem.l (%sp)+,%d0-%d1/%a0-%a1
    move.w (%sp)+,%sr
    tst.w %d0
    rts

    .global cs_mac_open
cs_mac_open:
    file_request cs_mac_open_request,0
    cmpi.w #-43,%d0
    bne.s .Lfile_status
    .global cs_mac_open_not_found
cs_mac_open_not_found:
    move.w #-43,2(%sp)          /* Only replace the saved low word of D0. */
    bra.s .Lopen_restore
.Lfile_status:
    move.w %d0,2(%sp)
.Lopen_restore:
    movem.l (%sp)+,%d0-%d1/%a0-%a1
    move.w (%sp)+,%sr
    tst.w %d0
    .global cs_mac_open_return
cs_mac_open_return:
    rts

    .global cs_mac_open_rf,cs_mac_get_eof
cs_mac_open_rf:
    file_request cs_mac_open_request,1
    bra.w .Lfile_status
cs_mac_get_eof:
    file_request cs_mac_get_eof_request
    bra.w .Lfile_status

    .global cs_mac_get_file_info
cs_mac_get_file_info:
    file_request cs_mac_get_file_info_request
    bra.w .Lfile_status

    .global cs_mac_close
cs_mac_close:
    file_request cs_mac_close_request
    bra.w .Lfile_status

    /* D0 has a validated positive count. D2/D3 delimit this invocation's
       physical stack. Canonicalize both RAM operands before choosing the
       copy direction so that different logical aliases still overlap. */
    .macro check_move_ram pointer
    move.l \pointer,%d1
    cmpi.l #0x400000,%d1
    bcc.w cs_mac_startup_stop
    andi.l #0x1ffff,%d1
    movea.l %d1,\pointer
    add.l %d0,%d1
    cmpi.l #0x20000,%d1
    bhi.w cs_mac_startup_stop
    cmpa.l #__map_work_end,\pointer
    bcc.s .Lmove_private_ok\@
    cmpi.l #0xb00,%d1
    bhi.w cs_mac_startup_stop
.Lmove_private_ok\@:
    cmpa.l %d3,\pointer
    bcc.s .Lmove_stack_ok\@
    cmp.l %d2,%d1
    bhi.w cs_mac_startup_stop
.Lmove_stack_ok\@:
    .endm

    /* D1 is the remaining byte count. Use long transfers only when both
       operands are even, then copy the final zero to three bytes. */
    .macro copy_move_bytes source,dest
    move.l %a0,%d2
    move.l %a1,%d3
    or.l %d2,%d3
    btst #0,%d3
    bne.s .Lmove_bytes\@
    move.l %d1,%d2
    lsr.l #2,%d2
    beq.s .Lmove_bytes\@
.Lmove_longs\@:
    move.l \source,\dest
    subq.l #1,%d2
    bne.s .Lmove_longs\@
    andi.l #3,%d1
    beq.s .Lmove_done
.Lmove_bytes\@:
    move.b \source,\dest
    subq.l #1,%d1
    bne.s .Lmove_bytes\@
    .endm

    .global cs_mac_block_move
cs_mac_block_move:
    move.w %sr,-(%sp)
    movem.l %d1-%d3/%a0-%a1,-(%sp)
    tst.l %d0
    beq.w .Lmove_done
    bmi.w .Lmove_negative
    cmpi.l #0x20000,%d0
    bhi.w cs_mac_startup_stop
    move.l %sp,%d2
    cmpi.l #0x400000,%d2
    bcc.w cs_mac_startup_stop
    andi.l #0x1ffff,%d2
    move.l %d2,%d3
    addi.l #26,%d3              /* Caller top for a direct JSR. */
    cmpi.l #.Lrestore_a0,22(%sp)
    bne.s .Lmove_frame
    addi.l #26,%d3              /* Vector 10 frame and saved dispatch registers. */
.Lmove_frame:
    cmpi.l #0x20000,%d3
    bhi.w cs_mac_startup_stop
    check_move_ram %a1
    cmpa.l #0x400000,%a0
    bcs.s .Lmove_ram_source
    cmpa.l #0x410000,%a0
    bcc.w cs_mac_startup_stop
    move.l %a0,%d1
    add.l %d0,%d1
    cmpi.l #0x410000,%d1
    bhi.w cs_mac_startup_stop
    bra.s .Lmove_forward
.Lmove_ram_source:
    check_move_ram %a0
    cmpa.l %a0,%a1
    beq.s .Lmove_done
    bcs.s .Lmove_forward
    move.l %a1,%d1
    sub.l %a0,%d1
    cmp.l %d0,%d1
    bcc.s .Lmove_forward
    adda.l %d0,%a0
    adda.l %d0,%a1
    move.l %d0,%d1
    copy_move_bytes -(%a0),-(%a1)
    bra.s .Lmove_done
.Lmove_forward:
    move.l %d0,%d1
    copy_move_bytes (%a0)+,(%a1)+
.Lmove_done:
    movem.l (%sp)+,%d1-%d3/%a0-%a1
    move.w (%sp)+,%ccr
    .global cs_mac_block_move_success
cs_mac_block_move_success:
    clr.w %d0
    .global cs_mac_block_move_return
cs_mac_block_move_return:
    rts
.Lmove_negative:
    movem.l (%sp)+,%d1-%d3/%a0-%a1
    move.w (%sp)+,%ccr
    .global cs_mac_block_move_error
cs_mac_block_move_error:
    move.w #-111,%d0
    rts
    .section .mount_stack,"aw",@nobits
    .space 1024
    .section .note.GNU-stack,"",@progbits
