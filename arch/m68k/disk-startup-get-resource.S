/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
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
    .section .note.GNU-stack,"",@progbits
