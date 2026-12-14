/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
/* Authored A04F calls (SPEC-0163). A04F is a labelled scope boundary: the startup profile accepts it with no
   effect, and these callers check exactly that, not what a real driver installer does (which no usable source
   documents). Each call loads D0 (a size, or a sentinel for A04F), A0, D1 and A1 sentinels, calls by trap word,
   then appends a 24-byte record to the transcript at 0x9100: SR, D0, A0, D1, A1, the memory-error word at 0x220
   and the long at 0x118 (TheZone). A completing block writes 0xac to the guard byte at 0x91f0. The callers write
   TheZone ($118) directly where a block needs the system zone to be current. */
    .macro begin
    movea.l #0x9100,%a4
    move.b #0x5a,0x91f0
    clr.w 0x9408
    move.l #0x2468ace0,%d1
    movea.l #0x9b00,%a1
    .endm

    .macro call kind,size
    move.l #\size,%d0
    movea.l #0x9a00,%a0
    bsr.w \kind
    .endm

    .macro finish
    move.b #0xac,0x91f0
9:  bra.s 9b
    .endm

    /* 3 NewPtr, 5 NewPtr in the system zone, 6 A04F. All end in the shared record at 7. */
    .macro subs
3:  .word 0xa11e
    bra.s 7f
5:  .word 0xa51e
    bra.s 7f
6:  .word 0xa04f
7:  move.w %sr,(%a4)+
    move.l %d0,(%a4)+
    move.l %a0,(%a4)+
    move.l %d1,(%a4)+
    move.l %a1,(%a4)+
    move.w 0x220,(%a4)+
    move.l 0x118,(%a4)+
    rts
    .endm

    .section .plain,"ax"         /* Nothing the call can reach changes: registers, error word, zone, cursors. */
    begin
    call 3f,0x10                 /* Application zone. */
    call 5f,0x18                 /* System zone. */
    call 3f,0x7fffffff           /* memFullErr: the memory-error word is nonzero now. */
    move.l #0x4000,0x118         /* The system zone becomes current. */
    call 6f,0x5a5a0000           /* D0.W zero: the dispatcher's word test sets Z. */
    call 6f,0x5a5a8001           /* D0.W negative: N. */
    call 6f,0x5a5a0001           /* Positive: neither. */
    call 3f,8                    /* Both zones' cursors kept their places. */
    call 5f,4
    finish
    subs

    .section .patch,"ax"         /* A RAM routine owns slot 0x4f and runs in place of the service. */
    begin
    move.l #0x13572468,0x9c00
    lea .Lhook(%pc),%a0
    move.l #0x4f,%d0
    .word 0xa047                 /* SetTrapAddress */
    call 3f,0x10
    call 6f,0x5a5a0000
    call 3f,0x10                 /* The patch changed nothing else. */
    move.w 0x9408,(%a4)+
    finish
.Lhook:
    move.w %sr,-(%sp)
    addq.w #1,0x9408
    move.w (%sp)+,%ccr
    move.w #0x5522,%d0
    movea.l #0x9c00,%a0
    rts
    subs

    .section .independent,"ax"   /* A RAM routine owns InitApplZone's slot; A04F still runs natively. */
    begin
    lea .Lzone(%pc),%a0
    move.l #0x2c,%d0
    .word 0xa047                 /* SetTrapAddress */
    call 3f,8
    call 6f,0x5a5a0001
    call 3f,8
    move.w 0x9408,(%a4)+
    finish
.Lzone:
    addq.w #1,0x9408
    rts
    subs

    .section .service,"ax"       /* Selected-disk observer control: A04F, then a word the test replaces. */
    begin
    call 6f,0x5a5a0000
    .word 0xa9a0
    .word 0x60fe
9:  bra.s 9b
    subs
