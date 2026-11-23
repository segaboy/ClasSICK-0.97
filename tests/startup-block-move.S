/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
/* Disk-only register callers. Every success marker is written after the
   caller resumes, independently of the ROM and installed native payload. */
    .macro finish
    move.b #0xac,(%a4)
1:  bra.s 1b
    .endm
    .macro snapshot
    move.l (%a3),(%a4)+
    move.l 4(%a3),(%a4)+
    move.l 8(%a3),(%a4)+
    move.l 12(%a3),(%a4)+
    move.w 16(%a3),(%a4)+
    .endm

    .section .overlap,"ax"
    movea.l #0x9100,%a4
    moveq #0x2e,%d0
    .word 0xa146                       /* Save native GetTrapAddress(46). */
    move.l %a0,(%a4)+
    movea.l #0x17ff8,%a3
    move.b #0xa5,(%a3)
    move.w #0x5a5b,16(%a3)
    lea .Lodd(%pc),%a0
    movea.l #0x17ff9,%a1              /* Odd count, crosses the 32K bank. */
    moveq #15,%d0
    ori.b #0x1f,%ccr
    .word 0xa02e
    move.w %sr,(%a4)+
    snapshot
    movea.l #0x17ff9,%a0              /* Rightward overlap through an alias. */
    movea.l #0x37ffc,%a1
    moveq #11,%d0
    .word 0xa02e
    move.l %a0,(%a4)+
    move.l %a1,(%a4)+
    snapshot
    movea.l #0x37ffe,%a0              /* Leftward overlap, opposite aliases. */
    movea.l #0x17ffa,%a1
    moveq #7,%d0
    .word 0xa02e
    snapshot
    move.l %sp,(%a4)+
    finish
    .even
    .byte 0x99
.Lodd:
    .ascii "ABCDEFGHIJKLMNO"

    .section .wide,"ax"
    lea .Lwide(%pc),%a0
    movea.l #0x9101,%a1
    move.b #0xa5,0x9100
    move.b #0x5a,0x9184
    move.l #131,%d0
    .word 0xa02e
    movea.l #0x9185,%a4
    finish
.Lwide:
    .set n,0
    .rept 131
    .byte (n*13+7)&255
    .set n,n+1
    .endr

    .section .lengths,"ax"
    movea.l #0x9100,%a4
    movea.l #0xff000001,%a0           /* Neither pointer is usable. */
    movea.l #0xfffffff1,%a1
    move.w #0xc151,0x220
    moveq #0,%d0
    ori.b #0x1f,%ccr
    .word 0xa02e
    move.w %sr,(%a4)+
    move.l %d0,(%a4)+
    move.l %a0,(%a4)+
    move.l %a1,(%a4)+
    move.l #0xff127654,%d0            /* Preserve high D0 and report -111. */
    ori.b #0x1f,%ccr
    .word 0xa02e
    move.w %sr,(%a4)+
    move.l %d0,(%a4)+
    move.l %a0,(%a4)+
    move.l %a1,(%a4)+
    move.w 0x220,(%a4)+
    finish

    .section .refusal,"ax"
    move.l #0x55667788,0x9100
    move.w #0xaabb,0x1fffe
    movea.l #0x1fffe,%a0              /* Two valid bytes precede the end. */
    movea.l #0x9100,%a1
    moveq #4,%d0
    .word 0xa02e                       /* No partial copy or continuation. */
    move.l #0xdeadbeef,0x9100
1:  bra.s 1b

    .section .patchmove,"ax"
    movea.l #0x9100,%a4
    moveq #0x2e,%d0
    .word 0xa146
    movea.l %a0,%a2
    lea .Lpatch(%pc),%a0
    .word 0xa047
    movea.l #0x9410,%a0
    movea.l #0x9420,%a1
    move.w #0xf3e4,(%a0)
    moveq #2,%d0
    .word 0xa02e
    move.w (%a1),(%a4)+
    move.l %d0,(%a4)+
    moveq #0x2e,%d0
    movea.l %a2,%a0
    .word 0xa047
    movea.l #0x9410,%a0
    movea.l #0x9420,%a1
    moveq #2,%d0
    .word 0xa02e
    move.w (%a1),(%a4)+
    move.l %d0,(%a4)+
    finish
.Lpatch:
    move.w #0x22e1,(%a1)
    move.l #0x3456,%d0
    rts
