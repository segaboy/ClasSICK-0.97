/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
/* Original boot-block callers for synchronous PBOpen on the authored MFS disk. */
    .equ ioResult,16
    .equ ioNamePtr,18
    .equ ioVRefNum,22
    .equ ioRefNum,24
    .equ ioVersNum,26
    .equ ioPermssn,27

    .macro begin
    movea.l #0x9100,%a4
    movea.l #0x9300,%a0
    .endm

    .macro mount
    move.w #0x3456,ioResult(%a0)
    move.w #1,ioVRefNum(%a0)
    move.l #0x43215678,%d0
    .word 0xa00f
    tst.w %d0
    bne.w 9f                     /* An unsuccessful mount never publishes the guard. */
    move.l %d0,(%a4)+
    move.w ioResult(%a0),(%a4)+
    move.w ioVRefNum(%a0),(%a4)+
    .endm

    .macro prepare name
    clr.l (%a0)
    clr.l 4(%a0)
    clr.l 8(%a0)
    clr.l 12(%a0)
    move.w #0x3456,ioResult(%a0)
    move.l #\name,ioNamePtr(%a0)
    move.w #-1,ioVRefNum(%a0)
    move.w #0x7788,ioRefNum(%a0)
    move.w #1,ioVersNum(%a0)     /* Version zero, permission one (read). */
    move.l #0x13579bdf,28(%a0)
    .endm

    .macro gone
    move.l #0x04476f6e,0x9400    /* Counted name 'Gone'. */
    move.b #0x65,0x9404
    .endm

    .macro open
    move.w #0x3456,ioResult(%a0)
    move.l #0x12345678,%d0
    ori.b #0x1f,%ccr
    .word 0xa000
    .endm

    .macro capture
    move.w %sr,(%a4)+
    move.l %d0,(%a4)+
    move.w ioResult(%a0),(%a4)+
    move.w ioVRefNum(%a0),(%a4)+
    move.w ioRefNum(%a0),(%a4)+
    .endm

    .macro finish
    move.l %a0,(%a4)+
    move.l %sp,(%a4)+
    move.b #0xac,(%a4)
9:  bra.s 9b
    .endm

    .section .lookup,"ax"
    begin
    mount
    movea.l #0x9110,%a0           /* Live PB is inside the inspected transcript. */
    prepare 0x800a                /* Authored counted name in the first boot block. */
    move.w #0x4f50,(%a4)+
    move.w #0xcccc,(%a4)+
    move.l #0xccfeedcc,(%a4)+
    move.l #0xccccaaaa,0x9130
    move.l #0xccccbbbb,0x9134
    move.b #0x5a,0x9138
    open
    move.w %sr,0x910a
    move.l %d0,0x910c
    movea.l #0x9130,%a4
    finish

    .section .openinvalid,"ax"
    begin
    gone
    prepare 0x9400
    move.w #1,ioVRefNum(%a0)
    bsr.w .Linvalid_call          /* Unmounted. */
    mount
    clr.w ioVRefNum(%a0)          /* Default volume, actual drive and returned vRefNum. */
    bsr.w .Linvalid_call
    move.w #1,ioVRefNum(%a0)
    bsr.w .Linvalid_call
    move.w #-1,ioVRefNum(%a0)
    bsr.w .Linvalid_call
    move.w #-2,ioVRefNum(%a0)     /* Unknown volume. */
    bsr.w .Linvalid_call
    move.w #-1,ioVRefNum(%a0)
    clr.b 0x9400                  /* Empty counted name. */
    bsr.w .Linvalid_call
    move.b #4,0x9400
    move.b #4,ioPermssn(%a0)      /* Unsupported permission. */
    bsr.w .Linvalid_call
    finish
.Linvalid_call:
    open
    capture
    rts

    .section .patchopen,"ax"
    begin
    mount
    gone
    clr.w 0x9408
    moveq #0,%d0
    .word 0xa146                 /* Save the actual native Open token. */
    movea.l %a0,%a2
    move.l %a2,(%a4)+
    lea .Lhook(%pc),%a3
    movea.l %a3,%a0
    .word 0xa047
    moveq #0,%d0
    .word 0xa146
    cmpa.l %a3,%a0
    bne.w 9f
    movea.l #0x9300,%a0
    prepare 0x9400
    clr.w ioVRefNum(%a0)
    open
    capture
    moveq #0,%d0
    movea.l %a2,%a0
    .word 0xa047
    moveq #0,%d0
    .word 0xa146
    cmpa.l %a2,%a0
    bne.w 9f
    movea.l #0x9300,%a0
    move.w #-1,ioVRefNum(%a0)
    open
    capture
    move.w 0x9408,(%a4)+
    finish
.Lhook:
    move.w %sr,-(%sp)            /* The counter belongs to this caller; keep X. */
    addq.w #1,0x9408
    move.w (%sp)+,%ccr
    move.w #0x5522,ioResult(%a0)
    move.w #0x5522,%d0
    rts
