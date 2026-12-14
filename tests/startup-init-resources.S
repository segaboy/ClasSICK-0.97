/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
/* Two authored startup blocks; the preceding header holds a counted name at $80c0. */
    .equ SysMapHndl,0x0a54
    .equ SysResName,0x0ad8
    .equ guard,0x91f0
    .macro prepare mount
    .if \mount
    movea.l #0x9800,%a0
    move.w #1,22(%a0)
    .word 0xa00f
    tst.w %d0
    bne.w 9f
    .endif
    movea.l #0x80c0,%a0
    movea.l #SysResName,%a1
    moveq #0,%d0
    move.b (%a0),%d0
    addq.w #1,%d0
    .word 0xa02e                 /* Copy the complete name into live SysResName. */
    movea.l #0x469e,%a2          /* First free system-heap byte after this cold mount. */
    move.w #515,%d0
1:  move.l #0x6853a4fa,(%a2)+   /* Dirty 2,064 bytes; a refusal must leave them intact. */
    dbra %d0,1b
    .endm

    .macro request patch
    .if \patch
    move.l #0x195,%d0
    .word 0xa146
    movea.l %a0,%a3
    lea .Lpatch(%pc),%a0
    move.l #0x195,%d0
    .word 0xa047
    move.w #0x6bb6,-(%sp)
    .word 0xa995
    move.w (%sp)+,0x9122         /* The installed RAM routine owns this first return. */
    .endif
    move.l #0x7643c0de,-(%sp)    /* Neighboring caller stack data. */
    move.w #0x6bb6,-(%sp)        /* Space for Pascal INTEGER result. */
    move.l %sp,0x9100
    move.b #0x5a,guard
    .if \patch
    jsr (%a3)                    /* The previously saved native entry is still callable. */
    .else
    .word 0xa995
    .endif
    .endm

    .macro run mount, occupied, patch=0
    prepare \mount
    .if \occupied
    move.l #0x9680,0x0a50        /* An independently owned top map is already present. */
    .endif
    request \patch
    move.l %sp,0x9104
    move.w (%sp)+,0x9108
    move.l (%sp)+,0x910a
    move.l %sp,0x910e

    movea.l SysMapHndl,%a0       /* Follow the handle in guest code and copy its actual map. */
    move.l %a0,0x9112
    movea.l (%a0),%a0
    move.l %a0,0x9116
    move.l 12(%a0),%d0
    movea.l #0x9400,%a1
    .word 0xa02e
    movea.l #0x9800,%a0
    move.w 0x9108,24(%a0)       /* Reuse the returned access path without assuming its value. */
    move.w #0x7744,16(%a0)
    move.l #0x13579bdf,28(%a0)
    .word 0xa011
    move.w %d0,0x911a
    move.w 16(%a0),0x911c
    move.l 28(%a0),0x911e
    move.b #0xac,guard
9:  bra.s 9b
    .endm

    .section .mounted,"ax"
    run 1,0
    .section .unmounted,"ax"
    run 0,0
    .section .occupied,"ax"
    run 1,1
    .section .patched,"ax"
    run 1,0,1
.Lpatch:
    move.w #0x4321,4(%sp)
    rts
