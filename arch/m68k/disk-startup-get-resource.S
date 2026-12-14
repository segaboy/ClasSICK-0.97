/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
/* Resource-backed Toolbox entries: GetResource and InitFonts, and the SysError greeting entry. */
    .text
    .even

    /* GetResource: FUNCTION GetResource(theType: ResType; theID: INTEGER): Handle.
       Stack at entry: return PC, theID, theType, result long. The trap path
       leaves the guest return PC at (SP), as for InitResources. All disk and
       heap work runs on the private stack with interrupts masked. The C request
       publishes the result long and ResErr itself, or refuses and changes nothing.
       On success the return PC moves above the six argument bytes, so the caller
       finds its result on top of the stack, as Pascal requires. */
    .global cs_mac_get_resource,cs_mac_get_resource_return
cs_mac_get_resource:
    move.w %sr,__mount_stack_top-2
    ori.w #0x0700,%sr
    movem.l %d0-%d1/%a0-%a1/%a7,__mount_stack_top-22
    movea.l %sp,%a0
    lea __mount_stack_top-22,%sp
    move.l %a0,-(%sp)
    jsr cs_mac_get_resource_request
    tst.l %d0
    beq.s .Lget_refused
    movea.l __mount_stack_top-6,%a0
    move.l (%a0),6(%a0)
    addq.l #6,%a0
    move.l %a0,__mount_stack_top-6
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
cs_mac_get_resource_return:
    rts
.Lget_refused:
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    bra.w cs_mac_startup_stop

    /* ReleaseResource: PROCEDURE ReleaseResource(theResource: Handle). Stack at entry: return PC, then the handle.
       Same private stack and interrupt mask as GetResource; the C request writes ResErr and the master pointer
       itself, or refuses and changes nothing. On success the return PC moves above the four argument bytes. */
    .global cs_mac_release_resource,cs_mac_release_resource_return
cs_mac_release_resource:
    move.w %sr,__mount_stack_top-2
    ori.w #0x0700,%sr
    movem.l %d0-%d1/%a0-%a1/%a7,__mount_stack_top-22
    movea.l %sp,%a0
    lea __mount_stack_top-22,%sp
    move.l %a0,-(%sp)
    jsr cs_mac_release_resource_request
    tst.l %d0
    beq.s .Lrelease_refused
    movea.l __mount_stack_top-6,%a0
    move.l (%a0),4(%a0)
    addq.l #4,%a0
    move.l %a0,__mount_stack_top-6
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
cs_mac_release_resource_return:
    rts
.Lrelease_refused:
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    bra.w cs_mac_startup_stop

    /* DetachResource: PROCEDURE DetachResource(theResource: Handle). Stack at entry: return PC, then the handle.
       Same private stack and interrupt mask as GetResource; the C request writes ResErr and the master pointer
       itself, or refuses and changes nothing. On success the return PC moves above the four argument bytes. */
    .global cs_mac_detach_resource,cs_mac_detach_resource_return
cs_mac_detach_resource:
    move.w %sr,__mount_stack_top-2
    ori.w #0x0700,%sr
    movem.l %d0-%d1/%a0-%a1/%a7,__mount_stack_top-22
    movea.l %sp,%a0
    lea __mount_stack_top-22,%sp
    move.l %a0,-(%sp)
    jsr cs_mac_detach_resource_request
    tst.l %d0
    beq.s .Ldetach_refused
    movea.l __mount_stack_top-6,%a0
    move.l (%a0),4(%a0)
    addq.l #4,%a0
    move.l %a0,__mount_stack_top-6
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
cs_mac_detach_resource_return:
    rts
.Ldetach_refused:
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    bra.w cs_mac_startup_stop

    /* InitFonts: PROCEDURE InitFonts. Stack at entry: the return PC only; there is no
       argument and no result, so the trap-path return needs no adjustment. The C request
       loads the system font like GetResource would, or refuses and changes nothing.
       Same private stack and interrupt mask as above; every register is restored. */
    .global cs_mac_init_fonts,cs_mac_init_fonts_return
cs_mac_init_fonts:
    move.w %sr,__mount_stack_top-2
    ori.w #0x0700,%sr
    movem.l %d0-%d1/%a0-%a1/%a7,__mount_stack_top-22
    movea.l %sp,%a0
    lea __mount_stack_top-22,%sp
    move.l %a0,-(%sp)
    jsr cs_mac_init_fonts_request
    tst.l %d0
    beq.s .Lfonts_refused
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
cs_mac_init_fonts_return:
    rts
.Lfonts_refused:
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    bra.w cs_mac_startup_stop
    /* SysError: PROCEDURE SysError(errorCode: INTEGER), the code in the low word of D0. Stack at
       entry: the return PC only. The C request accepts the startup greeting (40) and refuses every
       other code; either way no register, no stack byte and no guest memory is changed. */
    .global cs_mac_sys_error,cs_mac_sys_error_return
cs_mac_sys_error:
    move.w %sr,__mount_stack_top-2
    ori.w #0x0700,%sr
    movem.l %d0-%d1/%a0-%a1/%a7,__mount_stack_top-22
    movea.l %sp,%a0
    lea __mount_stack_top-22,%sp
    move.l %d0,-(%sp)
    move.l %a0,-(%sp)
    jsr cs_mac_sys_error_request
    tst.l %d0
    beq.s .Lsyserr_refused
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
cs_mac_sys_error_return:
    rts
.Lsyserr_refused:
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    bra.w cs_mac_startup_stop
    /* Launch: A0 points at the launch parameter block; the stack holds the return PC. On success there is no return:
       the C request has built the application's world and published A5, the stack pointer (with the exit stub's
       address already pushed) and the entry address. The application starts with every data and address register
       zero, supervisor mode and all interrupts masked, the same state SPEC-0034 gives a hosted launch. A refusal
       restores everything and stops the profile. */
    .global cs_mac_launch,cs_mac_launch_exit
cs_mac_launch:
    move.w %sr,__mount_stack_top-2
    ori.w #0x0700,%sr
    movem.l %d0-%d1/%a0-%a1/%a7,__mount_stack_top-22
    movea.l %sp,%a1
    lea __mount_stack_top-22,%sp
    move.l %a0,-(%sp)
    move.l %a1,-(%sp)
    jsr cs_mac_launch_request
    tst.l %d0
    beq.s .Llaunch_refused
    move.w #0x2700,%sr
    moveq #0,%d0
    moveq #0,%d1
    moveq #0,%d2
    moveq #0,%d3
    moveq #0,%d4
    moveq #0,%d5
    moveq #0,%d6
    moveq #0,%d7
    suba.l %a0,%a0
    suba.l %a1,%a1
    suba.l %a2,%a2
    suba.l %a3,%a3
    suba.l %a4,%a4
    suba.l %a6,%a6
    movea.l cs_mac_launch_a5,%a5
    movea.l cs_mac_launch_sp,%sp
    move.l cs_mac_launch_entry,-(%sp)
    rts
.Llaunch_refused:
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    bra.w cs_mac_startup_stop
    /* The application's final return lands here: ExitToShell, which this profile does not serve. */
cs_mac_launch_exit:
    .word 0xa9f4
    bra.w cs_mac_startup_stop

    /* InitGraf (SPEC-0172): PROCEDURE InitGraf(globalPtr: Ptr). Stack at entry: return PC, then the pointer. Same
       private stack and interrupt mask as GetResource; the request also receives the application's A5. The C request
       writes the QuickDraw globals itself or refuses and changes nothing. On success the return PC moves above the
       four argument bytes and every register is as it was. */
    .global cs_mac_init_graf
cs_mac_init_graf:
    move.w %sr,__mount_stack_top-2
    ori.w #0x0700,%sr
    movem.l %d0-%d1/%a0-%a1/%a7,__mount_stack_top-22
    movea.l %sp,%a0
    lea __mount_stack_top-22,%sp
    move.l %a5,-(%sp)
    move.l %a0,-(%sp)
    jsr cs_mac_init_graf_request
    tst.l %d0
    beq.s .Linit_graf_refused
    movea.l __mount_stack_top-6,%a0
    move.l (%a0),4(%a0)
    addq.l #4,%a0
    move.l %a0,__mount_stack_top-6
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    rts
.Linit_graf_refused:
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    bra.w cs_mac_startup_stop

    /* InitWindows (SPEC-0174): PROCEDURE InitWindows. Stack at entry: the return PC only; no argument and no result.
       Same private stack and interrupt mask as InitFonts. The C request builds the Window Manager's port, regions and
       globals and paints the placeholder desktop, or refuses and changes nothing. Every register is restored. */
    .global cs_mac_init_windows
cs_mac_init_windows:
    move.w %sr,__mount_stack_top-2
    ori.w #0x0700,%sr
    movem.l %d0-%d1/%a0-%a1/%a7,__mount_stack_top-22
    movea.l %sp,%a0
    lea __mount_stack_top-22,%sp
    move.l %a0,-(%sp)
    jsr cs_mac_init_windows_request
    tst.l %d0
    beq.s .Linit_windows_refused
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    rts
.Linit_windows_refused:
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    bra.w cs_mac_startup_stop

    /* GetCursor (SPEC-0185): FUNCTION GetCursor(cursorID: INTEGER): CursHandle. Stack at entry: return PC, the cursor
       ID, the result long. Same private stack and interrupt mask as GetResource; the C request publishes the result long
       and ResErr itself, or refuses and changes nothing. On success the return PC moves above the two argument bytes. */
    .global cs_mac_get_cursor
cs_mac_get_cursor:
    move.w %sr,__mount_stack_top-2
    ori.w #0x0700,%sr
    movem.l %d0-%d1/%a0-%a1/%a7,__mount_stack_top-22
    movea.l %sp,%a0
    lea __mount_stack_top-22,%sp
    move.l %a0,-(%sp)
    jsr cs_mac_get_cursor_request
    tst.l %d0
    beq.s .Lget_cursor_refused
    movea.l __mount_stack_top-6,%a0
    move.l (%a0),2(%a0)
    addq.l #2,%a0
    move.l %a0,__mount_stack_top-6
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    rts
.Lget_cursor_refused:
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    bra.w cs_mac_startup_stop

    /* SetCursor (SPEC-0186): PROCEDURE SetCursor(crsr: Cursor). Stack at entry: return PC, then the cursor record's
       address. Same private stack and interrupt mask as GetResource; the C request copies the record to TheCrsr, or
       refuses and changes nothing. On success the return PC moves above the four argument bytes. */
    .global cs_mac_set_cursor
cs_mac_set_cursor:
    move.w %sr,__mount_stack_top-2
    ori.w #0x0700,%sr
    movem.l %d0-%d1/%a0-%a1/%a7,__mount_stack_top-22
    movea.l %sp,%a0
    lea __mount_stack_top-22,%sp
    move.l %a0,-(%sp)
    jsr cs_mac_set_cursor_request
    tst.l %d0
    beq.s .Lset_cursor_refused
    movea.l __mount_stack_top-6,%a0
    move.l (%a0),4(%a0)
    addq.l #4,%a0
    move.l %a0,__mount_stack_top-6
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    rts
.Lset_cursor_refused:
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    bra.w cs_mac_startup_stop

    /* GetNextEvent and EventAvail (SPEC-0188): FUNCTION (eventMask: INTEGER; VAR theEvent: EventRecord): BOOLEAN. Stack at
       entry: return PC, the record's address, the mask, the two-byte result slot. Same private stack and interrupt mask
       as GetResource; the C request writes a null event and the FALSE result, or refuses and changes nothing. On success
       the return PC moves above the six argument bytes, directly below the result slot. */
    .global cs_mac_get_next_event
cs_mac_get_next_event:
    move.w %sr,__mount_stack_top-2
    ori.w #0x0700,%sr
    movem.l %d0-%d1/%a0-%a1/%a7,__mount_stack_top-22
    movea.l %sp,%a0
    lea __mount_stack_top-22,%sp
    move.l %a0,-(%sp)
    jsr cs_mac_get_next_event_request
    tst.l %d0
    beq.s .Lget_next_event_refused
    movea.l __mount_stack_top-6,%a0
    move.l (%a0),6(%a0)
    addq.l #6,%a0
    move.l %a0,__mount_stack_top-6
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    rts
.Lget_next_event_refused:
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    bra.w cs_mac_startup_stop

    /* GetWMgrPort (SPEC-0189): PROCEDURE GetWMgrPort(VAR wPort: GrafPtr). Stack at entry: return PC, then the variable's
       address. Same private stack and interrupt mask as GetResource; the C request stores WMgrPort through the variable,
       or refuses and changes nothing. On success the return PC moves above the four argument bytes. */
    .global cs_mac_get_wmgr_port
cs_mac_get_wmgr_port:
    move.w %sr,__mount_stack_top-2
    ori.w #0x0700,%sr
    movem.l %d0-%d1/%a0-%a1/%a7,__mount_stack_top-22
    movea.l %sp,%a0
    lea __mount_stack_top-22,%sp
    move.l %a0,-(%sp)
    jsr cs_mac_get_wmgr_port_request
    tst.l %d0
    beq.s .Lget_wmgr_port_refused
    movea.l __mount_stack_top-6,%a0
    move.l (%a0),4(%a0)
    addq.l #4,%a0
    move.l %a0,__mount_stack_top-6
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    rts
.Lget_wmgr_port_refused:
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    bra.w cs_mac_startup_stop

    /* OpenPort, SetPort and GetPort (SPEC-0190): each takes one four-byte argument and returns nothing. Stack at entry:
       return PC, then the argument. Same private stack and interrupt mask as GetResource; the C request does the whole
       job, or refuses and changes nothing. On success the return PC moves above the four argument bytes. */
    .macro one_long_argument name, request
    .global \name
\name:
    move.w %sr,__mount_stack_top-2
    ori.w #0x0700,%sr
    movem.l %d0-%d1/%a0-%a1/%a7,__mount_stack_top-22
    movea.l %sp,%a0
    lea __mount_stack_top-22,%sp
    move.l %a0,-(%sp)
    jsr \request
    tst.l %d0
    beq.s .L\name\()_refused
    movea.l __mount_stack_top-6,%a0
    move.l (%a0),4(%a0)
    addq.l #4,%a0
    move.l %a0,__mount_stack_top-6
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    rts
.L\name\()_refused:
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    bra.w cs_mac_startup_stop
    .endm
    one_long_argument cs_mac_open_port, cs_mac_open_port_request
    one_long_argument cs_mac_set_port, cs_mac_set_port_request
    one_long_argument cs_mac_get_port, cs_mac_get_port_request

    /* NewRgn (SPEC-0191): FUNCTION NewRgn: RgnHandle. Stack at entry: return PC, then the four-byte result. Same private stack
       and interrupt mask as GetResource; the C request writes the result, or refuses and changes nothing. Every register
       is restored. */
    .global cs_mac_new_rgn
cs_mac_new_rgn:
    move.w %sr,__mount_stack_top-2
    ori.w #0x0700,%sr
    movem.l %d0-%d1/%a0-%a1/%a7,__mount_stack_top-22
    movea.l %sp,%a0
    lea __mount_stack_top-22,%sp
    move.l %a0,-(%sp)
    jsr cs_mac_new_rgn_request
    tst.l %d0
    beq.s .Lnew_rgn_refused
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    rts
.Lnew_rgn_refused:
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    bra.w cs_mac_startup_stop

    /* RectRgn and SetRectRgn (SPEC-0191): procedures with 8 and 12 argument bytes. Stack at entry: return PC, then the
       arguments. Same private stack and interrupt mask as GetResource; the C request rewrites the region, or refuses and
       changes nothing. On success the return PC moves above the argument bytes. */
    .macro procedure_arguments name, request, bytes
    .global \name
\name:
    move.w %sr,__mount_stack_top-2
    ori.w #0x0700,%sr
    movem.l %d0-%d1/%a0-%a1/%a7,__mount_stack_top-22
    movea.l %sp,%a0
    lea __mount_stack_top-22,%sp
    move.l %a0,-(%sp)
    jsr \request
    tst.l %d0
    beq.s .L\name\()_refused
    .if \bytes
    movea.l __mount_stack_top-6,%a0
    move.l (%a0),\bytes(%a0)
    adda.w #\bytes,%a0
    move.l %a0,__mount_stack_top-6
    .endif
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    .global \name\()_return
\name\()_return:
    rts
.L\name\()_refused:
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    bra.w cs_mac_startup_stop
    .endm
    procedure_arguments cs_mac_rect_rgn, cs_mac_rect_rgn_request, 8
    procedure_arguments cs_mac_set_rect_rgn, cs_mac_set_rect_rgn_request, 12
    procedure_arguments cs_mac_text_font, cs_mac_text_font_request, 2
    procedure_arguments cs_mac_text_face, cs_mac_text_face_request, 2
    procedure_arguments cs_mac_text_mode, cs_mac_text_mode_request, 2
    procedure_arguments cs_mac_text_size, cs_mac_text_size_request, 2
    procedure_arguments cs_mac_char_width, cs_mac_char_width_request, 2
    procedure_arguments cs_mac_te_new, cs_mac_te_new_request, 8
    procedure_arguments cs_mac_init_menus, cs_mac_init_menus_request, 0
    procedure_arguments cs_mac_get_menu, cs_mac_get_menu_request, 2
    procedure_arguments cs_mac_insert_menu, cs_mac_insert_menu_request, 6

    /* Read-only master pointer to the original monochrome size procedure. */
    .global cs_mac_menu_proc
cs_mac_menu_proc:
    .long cs_mac_standard_menu
    procedure_arguments cs_mac_standard_menu, cs_mac_standard_menu_request, 18

    /* InitDialogs (SPEC-0183): PROCEDURE InitDialogs(resumeProc: ProcPtr). Stack at entry: return PC, then the resume
       procedure. Same private stack and interrupt mask as GetResource; the C request stores ResumeProc, or refuses and
       changes nothing. On success the return PC moves above the four argument bytes. */
    .global cs_mac_init_dialogs
cs_mac_init_dialogs:
    move.w %sr,__mount_stack_top-2
    ori.w #0x0700,%sr
    movem.l %d0-%d1/%a0-%a1/%a7,__mount_stack_top-22
    movea.l %sp,%a0
    lea __mount_stack_top-22,%sp
    move.l %a0,-(%sp)
    jsr cs_mac_init_dialogs_request
    tst.l %d0
    beq.s .Linit_dialogs_refused
    movea.l __mount_stack_top-6,%a0
    move.l (%a0),4(%a0)
    addq.l #4,%a0
    move.l %a0,__mount_stack_top-6
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    rts
.Linit_dialogs_refused:
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    bra.w cs_mac_startup_stop

    /* InfoScrap (SPEC-0178): FUNCTION InfoScrap: PScrapStuff. Stack at entry: the return PC, then the four-byte result
       slot. Same private stack and interrupt mask as InitWindows; the C request creates an uninitialized scrap, writes
       the record's address into the result slot, or refuses and changes nothing. Every register is restored. */
    .global cs_mac_info_scrap
cs_mac_info_scrap:
    move.w %sr,__mount_stack_top-2
    ori.w #0x0700,%sr
    movem.l %d0-%d1/%a0-%a1/%a7,__mount_stack_top-22
    movea.l %sp,%a0
    lea __mount_stack_top-22,%sp
    move.l %a0,-(%sp)
    jsr cs_mac_info_scrap_request
    tst.l %d0
    beq.s .Linfo_scrap_refused
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    rts
.Linfo_scrap_refused:
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    bra.w cs_mac_startup_stop

    /* ZeroScrap (SPEC-0178): FUNCTION ZeroScrap: LongInt. Stack at entry: the return PC, then the four-byte result
       slot. Same private stack and interrupt mask as InitWindows; the C request creates an uninitialized scrap or
       empties one in memory, writes noErr into the result slot, or refuses and changes nothing. Every register is
       restored. */
    .global cs_mac_zero_scrap
cs_mac_zero_scrap:
    move.w %sr,__mount_stack_top-2
    ori.w #0x0700,%sr
    movem.l %d0-%d1/%a0-%a1/%a7,__mount_stack_top-22
    movea.l %sp,%a0
    lea __mount_stack_top-22,%sp
    move.l %a0,-(%sp)
    jsr cs_mac_zero_scrap_request
    tst.l %d0
    beq.s .Lzero_scrap_refused
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    rts
.Lzero_scrap_refused:
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    bra.w cs_mac_startup_stop

    /* _LoadSeg (SPEC-0171). Entered with the trap's return address at (SP), then the segment number, then the return
     * address of the call that reached the unloaded entry. On success the request returns the address of the loaded
     * entry's JMP; it is written over the trap's return address and the segment number (four bytes at SP+2) so that
     * the final RTS leaves the caller's return address on top and every register as the caller had it. */
    .global cs_mac_load_seg
cs_mac_load_seg:
    move.w %sr,__mount_stack_top-2
    ori.w #0x0700,%sr
    movem.l %d0-%d1/%a0-%a1/%a7,__mount_stack_top-22
    movea.l %sp,%a0
    lea __mount_stack_top-22,%sp
    move.l %a0,-(%sp)
    jsr cs_mac_load_seg_request
    tst.l %d0
    beq.s .Lload_seg_refused
    movea.l __mount_stack_top-6,%a0
    move.l %d0,2(%a0)
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    lea 2(%sp),%sp
    move.w __mount_stack_top-2,%sr
    rts
.Lload_seg_refused:
    movem.l __mount_stack_top-22,%d0-%d1/%a0-%a1/%a7
    move.w __mount_stack_top-2,%sr
    bra.w cs_mac_startup_stop
    .section .note.GNU-stack,"",@progbits
