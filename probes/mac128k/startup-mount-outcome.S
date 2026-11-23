/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
    .text
    .global __wrap_cs_mac_mount_request
__wrap_cs_mac_mount_request:
    /* Accept only the linked driver's absolute JSR to this wrapper. Leave
       the three C arguments and real helper's stack position unchanged. */
    movea.l (%sp),%a0
    cmpa.l #cs_mac_mount_vol+6,%a0
    bcs.s .Lreal
    cmpa.l #cs_mac_mount_vol_success,%a0
    bcc.s .Lreal
    cmpi.w #0x4eb9,-6(%a0)
    bne.s .Lreal
    cmpi.l #__wrap_cs_mac_mount_request,-4(%a0)
    bne.s .Lreal
    move.l #cs_diag_mount_return,(%sp)
.Lreal:
    jmp __real_cs_mac_mount_request

    .global cs_diag_mount_return
cs_diag_mount_return:
    /* Only D0 from the just-returned project C helper is classified. */
    .macro classify value,name
    cmpi.l #\value,%d0
    beq.w cs_diag_mount_\name
    .endm
    classify 0,noErr
    classify -36,ioErr
    classify -50,paramErr
    classify -55,volOnLinErr
    classify -56,nsDrvErr
    classify -57,noMacDskErr
    classify -60,badMDBErr
    classify -108,memFullErr
    classify 0x10000,contractFault
    bra.w cs_diag_mount_unknown

    .macro terminal name
    .global cs_diag_mount_\name
cs_diag_mount_\name:
    bra.s cs_diag_mount_\name
    .endm
    terminal noErr
    terminal ioErr
    terminal paramErr
    terminal volOnLinErr
    terminal nsDrvErr
    terminal noMacDskErr
    terminal badMDBErr
    terminal memFullErr
    terminal contractFault
    terminal unknown
    .section .note.GNU-stack,"",@progbits
