/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
/* Original boot-block callers for read-only data-fork PBOpen/PBClose on the authored MFS disk.
 * The counted file name is in the first boot block (0x800a). Transcript at 0x9100, guard byte at 0x91f0:
 * 0xac when a caller finishes, 0x5a while a profile refusal is still expected. */
    .equ ioResult,16
    .equ ioNamePtr,18
    .equ ioVRefNum,22
    .equ ioRefNum,24
    .equ ioPermssn,27
    .equ ioMisc,28

    .macro begin
    movea.l #0x9100,%a4
    movea.l #0x9300,%a0
    move.b #0x5a,0x91f0
    move.l #0x2468ace0,%d1
    movea.l #0x9b00,%a1
    .endm

    .macro mount
    move.w #0x3456,ioResult(%a0)
    move.w #1,ioVRefNum(%a0)
    move.l #0x43215678,%d0
    .word 0xa00f
    tst.w %d0
    bne.w 9f
    move.l %d0,(%a4)+
    move.w ioResult(%a0),(%a4)+
    move.w ioVRefNum(%a0),(%a4)+
    .endm

    .macro prepare misc,perm
    clr.l (%a0)
    clr.l 4(%a0)
    clr.l 8(%a0)
    clr.l 12(%a0)
    move.w #0x3456,ioResult(%a0)
    move.l #0x800a,ioNamePtr(%a0)
    move.w #-1,ioVRefNum(%a0)
    move.w #0x7788,ioRefNum(%a0)
    move.b #0,26(%a0)
    move.b #\perm,ioPermssn(%a0)
    move.l #\misc,ioMisc(%a0)
    .endm

    .macro capture
    move.w %sr,(%a4)+
    move.l %d0,(%a4)+
    move.w ioResult(%a0),(%a4)+
    move.w ioVRefNum(%a0),(%a4)+
    move.w ioRefNum(%a0),(%a4)+
    move.l %d1,(%a4)+
    move.l %a1,(%a4)+
    .endm

    .macro finish
    move.l %a0,(%a4)+
    move.l %sp,(%a4)+
    move.b #0xac,0x91f0
9:  bra.s 9b
    .endm

    /* One call, then capture. Both targets must leave identical guest state. */
    .macro call trap
    move.w #0x3456,ioResult(%a0)
    move.l #0x12345678,%d0
    ori.b #0x1f,%ccr
    .word \trap
    capture
    .endm

    .section .openclose,"ax"
    begin
    mount
    prepare 0x11000,1
    bsr.w 3f
    bsr.w 4f
    bsr.w 3f
    bsr.w 4f
    finish
3:  call 0xa000
    rts
4:  call 0xa001
    rts

    .section .nobuffer,"ax"
    begin
    mount
    prepare 0,1
    bsr.w 3f
    bsr.w 4f
    finish
3:  call 0xa000
    rts
4:  call 0xa001
    rts

    .section .twice,"ax"
    begin
    mount
    prepare 0x11000,1
    call 0xa000
    movea.l #0x9340,%a0
    prepare 0x11000,1
    call 0xa000                  /* The only slot is live: the profile refuses. */
    finish

    .section .badbuffer,"ax"
    begin
    mount
    prepare 0x13579bdf,1
    call 0xa000
    finish

    .section .badperm,"ax"
    begin
    mount
    prepare 0x11000,2
    call 0xa000
    finish

    .section .closebad,"ax"
    begin
    mount
    prepare 0x11000,1
    move.w #32,ioRefNum(%a0)     /* Never opened. */
    call 0xa001
    clr.w ioRefNum(%a0)
    call 0xa001
    move.w #99,ioRefNum(%a0)
    call 0xa001
    call 0xa000                  /* Open, then close a wrong reference and the right one. */
    move.w #99,ioRefNum(%a0)
    call 0xa001
    move.w #32,ioRefNum(%a0)
    call 0xa001
    move.w #32,ioRefNum(%a0)     /* Already closed. */
    call 0xa001
    finish

    .section .patchclose,"ax"
    begin
    mount
    clr.w 0x9408
    prepare 0x11000,1
    call 0xa000
    moveq #1,%d0
    .word 0xa146                 /* Save the actual native Close token. */
    movea.l %a0,%a2
    move.l %a2,(%a4)+
    lea .Lhook(%pc),%a3
    movea.l %a3,%a0
    moveq #1,%d0
    .word 0xa047
    moveq #1,%d0
    .word 0xa146
    cmpa.l %a3,%a0
    bne.w 9f
    movea.l #0x9300,%a0
    call 0xa001                  /* The hook owns this call. */
    moveq #1,%d0
    movea.l %a2,%a0
    .word 0xa047
    moveq #1,%d0
    .word 0xa146
    cmpa.l %a2,%a0
    bne.w 9f
    movea.l #0x9300,%a0
    call 0xa001                  /* The saved native entry closes for real. */
    move.w 0x9408,(%a4)+
    finish
.Lhook:
    move.w %sr,-(%sp)
    addq.w #1,0x9408
    move.w (%sp)+,%ccr
    move.w #0x5522,ioResult(%a0)
    move.w #0x5522,%d0
    rts

    /* The selected-disk observer is checked against this caller: it opens and closes "Start", then runs one
     * more word that the test replaces (the placeholder is the only A9A0 in the section) to learn which
     * trap word the observation reads after a Close. */
    .section .service,"ax"
    begin
    mount
    prepare 0x11000,1
    call 0xa000
    call 0xa001
    .word 0xa9a0
    .word 0x60fe
9:  bra.s 9b
