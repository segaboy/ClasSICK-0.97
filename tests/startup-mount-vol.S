/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
/* Separate boot-block callers. The mounted volume starts in logical block 2.
   Only the caller writes these result bytes. */
    .macro begin
    movea.l #0x9100,%a4
    movea.l #0x9300,%a0
    move.l #0x5a5a5a5a,0x92fc
    .endm

    .macro mount drive
    move.w #0x3456,16(%a0)
    move.w \drive,22(%a0)
    move.l #0x12345678,%d0
    .word 0xa00f
    move.l %d0,(%a4)+
    move.w 16(%a0),(%a4)+
    move.w 22(%a0),(%a4)+
    .endm

    .macro finish
    move.l %a0,(%a4)+
    move.l 0x92fc,(%a4)+
    move.l %sp,(%a4)+
    move.b #0xac,(%a4)
1:  bra.s 1b
    .endm

    .section .mounted,"ax"
    begin
    moveq #15,%d0
    .word 0xa146                   /* Query the normal mount entry. */
    move.l %a0,(%a4)+
    movea.l #0x9300,%a0
    move.l #0xe13380aa,0x2800      /* Bottom of the Mac native service stack. */
    mount 0x0210.w                 /* Read the startup drive from low memory. */
    mount #1                        /* Repeat with the original drive input. */
    move.l 0x352,(%a4)+            /* Default VCB, then queue head and tail. */
    movea.l 0x358,%a2
    move.l %a2,(%a4)+
    move.l 0x35c,(%a4)+
    move.w 8(%a2),(%a4)+
    move.w 18(%a2),(%a4)+          /* Lock attribute follows the input volume. */
    move.l 44(%a2),(%a4)+          /* Counted MFS volume name from the MDB. */
    move.l 48(%a2),(%a4)+
    move.w 72(%a2),(%a4)+
    move.w 74(%a2),(%a4)+
    move.w 78(%a2),(%a4)+
    movea.l 80(%a2),%a1
    move.l %a1,(%a4)+
    move.l 84(%a2),(%a4)+
    move.w 88(%a2),(%a4)+
    move.l (%a1),(%a4)+            /* Read actual packed allocation map. */
    moveq #2,%d0
    .word 0xa51e                   /* A repeated mount allocated no new VCB. */
    move.l %a0,(%a4)+
    movea.l #0x9300,%a0
    move.l 0x2800,(%a4)+
    finish

    .section .refused,"ax"
    begin
    mount #1
    move.l 0x352,(%a4)+
    move.l 0x358,(%a4)+
    move.l 0x35c,(%a4)+
    finish

    .section .wrongdrive,"ax"
    begin
    mount #0
    mount #2
    mount #1                        /* A failed attempt must leave drive 1 usable. */
    finish

    .section .patchmount,"ax"
    begin
    moveq #15,%d0
    .word 0xa146
    movea.l %a0,%a2
    lea .Lreplacement(%pc),%a0
    .word 0xa047
    movea.l #0x9300,%a0
    mount #1
    moveq #15,%d0
    movea.l %a2,%a0
    .word 0xa047
    movea.l #0x9300,%a0
    mount #1
    finish
.Lreplacement:
    move.w #0x5511,16(%a0)
    move.w #0x5511,%d0
    rts

    .section .exhausted,"ax"
    begin
    move.l #0x3580,%d0             /* Exhaust the startup system zone (SPEC-0179: $4080 to $7600). */
    .word 0xa51e
    move.l %a0,(%a4)+
    movea.l #0x9300,%a0
    mount #1
    move.l 0x352,(%a4)+
    move.l 0x358,(%a4)+
    move.l 0x35c,(%a4)+
    finish
