/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
/* Original boot-block callers for GetFileInfo by name (SPEC-0167) on the authored MFS disk. Each call fills the
 * 80-byte parameter block at 0x9300 with 0xa5, sets only the fields the call names, runs the trap and appends a
 * 102-byte record to the transcript at 0x9100: SR, D0, D1, D2, A0, A1 and the whole block. The counted file name
 * for Open is in the first boot block (0x800a). The guard byte at 0x92f0 is 0xac when a caller finishes and 0x5a
 * while a profile refusal is still expected. */
    .equ ioResult,16
    .equ ioNamePtr,18
    .equ ioVRefNum,22
    .equ ioRefNum,24
    .equ ioPermssn,27
    .equ ioMisc,28

    .macro begin
    movea.l #0x9100,%a4
    movea.l #0x9300,%a0
    move.b #0x5a,0x92f0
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

    .macro finish
    move.b #0xac,0x92f0
9:  bra.s 9b
    .endm

    /* Fill the block, name the file, set the volume reference, call and record. */
    .macro info name,vref
    bsr.w 5f
    lea \name(%pc),%a3
    move.l %a3,ioNamePtr(%a0)
    move.w #\vref,ioVRefNum(%a0)
    bsr.w 3f
    .endm

    /* Open the data fork of "Start" (the name in the boot block), read permission, no buffer. */
    .macro open_start
    bsr.w 5f
    move.l #0x800a,ioNamePtr(%a0)
    move.w #-1,ioVRefNum(%a0)
    clr.l ioMisc(%a0)
    move.b #1,ioPermssn(%a0)
    move.l #0x12345678,%d0
    .word 0xa000
    tst.w %d0
    bne.w 9f
    .endm

    .macro subs
3:  move.l #0x12345678,%d0
    move.l #0x13572468,%d2
    ori.b #0x1f,%ccr
    .word 0xa00c
    move.w %sr,(%a4)+
    move.l %d0,(%a4)+
    move.l %d1,(%a4)+
    move.l %d2,(%a4)+
    move.l %a0,(%a4)+
    move.l %a1,(%a4)+
    movea.l %a0,%a5
    moveq #19,%d2
7:  move.l (%a5)+,(%a4)+
    dbra %d2,7b
    rts
5:  movea.l #0x9300,%a0
    movea.l %a0,%a5
    moveq #19,%d2
6:  move.l #0xa5a5a5a5,(%a5)+
    dbra %d2,6b
    clr.b 26(%a0)
    clr.w 28(%a0)
    rts
    .endm

    .macro names p
.L\p\()start:  .byte 5
          .ascii "Start"
.L\p\()lower:  .byte 5
          .ascii "start"
.L\p\()desk:   .byte 4
          .ascii "Desk"
.L\p\()mixed:  .byte 4
          .ascii "dEsK"
.L\p\()nope:   .byte 4
          .ascii "Nope"
.L\p\()empty:  .byte 0
.L\p\()path:   .byte 3
          .ascii "A:B"
          .balign 2
    .endm

    .section .byname,"ax"
    begin
    mount
    info .Lastart,-1
    info .Lalower,0
    info .Ladesk,1
    info .Lamixed,-1
    finish
    names a
    subs

    .section .errors,"ax"
    begin
    mount
    info .Lbnope,0                /* fnfErr */
    info .Lbempty,0               /* bdNamErr */
    info .Lbstart,5               /* nsvErr */
    info .Lbstart,0               /* the same file is found afterwards */
    finish
    names b
    subs

    .section .typed,"ax"         /* Run on a copy of the authored volume whose "Start" entry is locked and typed. */
    begin
    mount
    info .Lcstart,-1
    info .Lcdesk,0
    finish
    names c
    subs

    .section .openother,"ax"
    begin
    mount
    open_start
    info .Lddesk,-1               /* Another file than the open one. */
    move.w #32,ioRefNum(%a0)
    .word 0xa001                 /* Close. */
    info .Ldstart,-1              /* The fork is closed: the call answers. */
    finish
    names d
    subs

    .section .openself,"ax"
    begin
    mount
    open_start
    info .Lestart,-1              /* An open fork: the profile refuses. */
    finish
    names e
    subs

    .section .path,"ax"
    begin
    mount
    bsr.w 5f
    lea .Lfpath(%pc),%a3
    move.l %a3,ioNamePtr(%a0)
    move.w #-1,ioVRefNum(%a0)
    bsr.w 3f
    finish
    names f
    subs

    .section .version,"ax"
    begin
    mount
    bsr.w 5f
    lea .Lgstart(%pc),%a3
    move.l %a3,ioNamePtr(%a0)
    move.w #-1,ioVRefNum(%a0)
    move.b #1,26(%a0)
    bsr.w 3f
    finish
    names g
    subs

    .section .index,"ax"
    begin
    mount
    bsr.w 5f
    lea .Lhstart(%pc),%a3
    move.l %a3,ioNamePtr(%a0)
    move.w #-1,ioVRefNum(%a0)
    move.w #1,28(%a0)
    bsr.w 3f
    finish
    names h
    subs

    .section .patch,"ax"
    begin
    mount
    clr.w 0x9408
    moveq #12,%d0
    .word 0xa146                 /* Save the actual native entry. */
    movea.l %a0,%a2
    move.l %a2,(%a4)+
    lea .Lhook(%pc),%a3
    movea.l %a3,%a0
    moveq #12,%d0
    .word 0xa047
    moveq #12,%d0
    .word 0xa146
    cmpa.l %a3,%a0
    bne.w 9f
    info .Listart,-1              /* The hook owns this call. */
    movea.l %a2,%a0
    moveq #12,%d0
    .word 0xa047
    moveq #12,%d0
    .word 0xa146
    cmpa.l %a2,%a0
    bne.w 9f
    info .Listart,-1              /* The restored native entry answers for real. */
    move.w 0x9408,(%a4)+
    finish
.Lhook:
    move.w %sr,-(%sp)
    addq.w #1,0x9408
    move.w (%sp)+,%ccr
    move.w #0x5522,ioResult(%a0)
    move.w #0x5522,%d0
    rts
    names i
    subs

    /* The selected-disk observer is checked against this caller: it calls GetFileInfo, then one more word that the
     * test replaces (the placeholder is the only A9A0 in the section) to learn which trap word the observation
     * reads after it. */
    .section .service,"ax"
    begin
    mount
    info .Ljstart,-1
    .word 0xa9a0
    .word 0x60fe
9:  bra.s 9b
    names j
    subs
