/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
/* Disk-only callers. Only a return to the disk program can set its marker. */
    .equ CrsrState,0x08d0
    .equ JHideCursor,0x0800
    .equ JShowCursor,0x0804
    .equ JScrnSize,0x0810
    .macro level
    move.w CrsrState,(%a4)+
    .endm
    .macro hide
    .word 0xa852
    .endm
    .macro show
    .word 0xa853
    .endm
    .macro finish
    move.b #0xac,(%a4)
1:  bra.s 1b
    .endm

    .section .levels,"ax"
    movea.l #0x9100,%a4
    level
    hide
    level
    hide
    level
    show
    level
    show
    level
    show
    level
    show
    level
    hide
    level
    show
    level
    move.w #-32767,CrsrState
    hide
    level
    hide
    level
    show
    level
    move.w #32767,CrsrState
    hide
    level
    move.w #1,CrsrState
    show
    level
    finish

    .section .registers,"ax"
    movem.l .Lregisters(%pc),%d0-%d7/%a0-%a6
    andi.b #0,%ccr
    ori.b #0x1b,%ccr
    hide
    move.w %sr,0x9100
    movem.l %d0-%d7/%a0-%a7,0x9102
    andi.b #0,%ccr
    ori.b #4,%ccr
    show
    move.w %sr,0x9142
    movem.l %d0-%d7/%a0-%a7,0x9144
    move.b #0xac,0x9184
1:  bra.s 1b
.Lregisters:
    .long 0x11001100,0x11011101,0x11021102,0x11031103
    .long 0x11041104,0x11051105,0x11061106,0x11071107
    .long 0x22002200,0x22012201,0x22022202,0x22032203
    .long 0x22042204,0x22052205,0x22062206

    .section .patchcursor,"ax"
    movea.l #0x9100,%a4
    moveq #0x52,%d0
    .word 0xa146
    movea.l %a0,%a2
    move.l %a2,(%a4)+
    moveq #0x53,%d0
    .word 0xa146
    movea.l %a0,%a3
    move.l %a3,(%a4)+
    movea.l JHideCursor,%a5
    movea.l JShowCursor,%a6
    move.l %a5,(%a4)+
    move.l %a6,(%a4)+
    clr.l 0x9480
    clr.w 0x9484
    lea .Lhidehook(%pc),%a0
    move.l %a0,JHideCursor
    lea .Lshowhook(%pc),%a0
    move.l %a0,JShowCursor
    hide
    level
    jsr (%a3)                       /* Saved wrapper follows the current hook. */
    level
    moveq #0x52,%d0
    lea .Ldirectory(%pc),%a0
    .word 0xa047
    hide                            /* Directory patch takes precedence. */
    move.w %sr,(%a4)+
    move.l %d0,(%a4)+
    level
    show
    level
    jsr (%a2)                       /* Bypass directory, still call low hook. */
    level
    jsr (%a5)                       /* Native level entry bypasses both. */
    level
    jsr (%a6)
    level
    moveq #0x52,%d0
    movea.l %a2,%a0
    .word 0xa047
    move.l %a5,JHideCursor
    move.l %a6,JShowCursor
    hide
    level
    move.l 0x9480,(%a4)+
    move.w 0x9484,(%a4)+
    move.l %sp,(%a4)+
    finish
.Lhidehook:
    addq.w #1,0x9480
    jsr (%a5)
    rts
.Lshowhook:
    addq.w #1,0x9482
    jsr (%a6)
    rts
.Ldirectory:
    addq.w #1,0x9484
    move.l #0x52ecb017,%d0
    andi.b #0,%ccr
    ori.b #0x13,%ccr
    rts

    /* Guarded words on the stack and in the upper 64 KiB of guest memory.
       The RAM replacement chains through the saved vector. */
    .section .screensize,"ax"
    movea.l #0x9100,%a4
    movea.l JScrnSize,%a5
    move.l %a5,(%a4)+
    lea .Lscreenhook(%pc),%a0
    move.l %a0,JScrnSize
    movea.l JScrnSize,%a1
    movea.l #0x12345678,%a0
    move.w #0xaabb,0xfffe
    move.w #-1,0x10000
    move.w #0xccdd,0x10002
    move.l #0xffff3344,-(%sp)
    move.l %sp,-(%sp)
    move.l #0x10000,-(%sp)
    jsr (%a1)
    move.l (%sp)+,(%a4)+
    move.l %sp,(%a4)+
    move.l %a0,(%a4)+
    move.w 0xfffe,(%a4)+
    move.w 0x10000,(%a4)+
    move.w 0x10002,(%a4)+
    move.l %a5,JScrnSize
    finish
.Lscreenhook:
    move.w #0x1020,(%a4)+
    jmp (%a5)
