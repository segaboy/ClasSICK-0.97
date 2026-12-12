/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
/* Authored NewHandle blocks (SPEC-0161). NewHandle needs no mounted volume, so these callers run directly after
   the boot loader. Each call loads D0 (the size), A0, D1 and A1 sentinels, calls NewHandle by trap word, then
   appends a 24-byte record to the transcript at 0x9100: SR, D0, A0, D1, A1, the memory-error word at 0x220 and
   the long that the returned handle points to (zero for a NIL handle). A completing block writes 0xac to the
   guard byte at 0x91f0. Heap bytes filled with 0xa5 before a CLEAR call show exactly which bytes it zeroes. */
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

    .macro fill at,count
    movea.l #\at,%a2
    move.w #\count-1,%d3
1:  move.b #0xa5,(%a2)+
    dbra %d3,1b
    .endm

    .macro finish
    move.b #0xac,0x91f0
9:  bra.s 9b
    .endm

    /* 3 plain, 4 clear, 5 sys, 6 sys+clear. All four end in the shared record at 7. */
    .macro subs
3:  .word 0xa122
    bra.s 7f
4:  .word 0xa322
    bra.s 7f
5:  .word 0xa522
    bra.s 7f
6:  .word 0xa722
7:  move.w %sr,(%a4)+
    move.l %d0,(%a4)+
    move.l %a0,(%a4)+
    move.l %d1,(%a4)+
    move.l %a1,(%a4)+
    move.w 0x220,(%a4)+
    move.l %a0,%d4
    beq.s 8f
    move.l (%a0),(%a4)+
    rts
8:  clr.l (%a4)+
    rts
    .endm

    .section .sizes,"ax"
    begin
    call 3f,0x23                 /* Odd size: app zone, rounded up. */
    fill 0x100ac,16
    call 4f,8                    /* CLEAR zeroes exactly the requested payload bytes. */
    call 3f,0                    /* A zero-length handle still reserves two payload bytes. */
    call 5f,5                    /* System zone. */
    fill 0xa08e,16
    call 6f,12                   /* System zone and CLEAR. */
    finish
    subs

    .section .exhaust,"ax"
    begin
    call 3f,0x7fffffff           /* Larger than any heap. */
    call 6f,0xffffff00           /* Negative as a signed long. */
    call 3f,0xa67d               /* One byte over the application zone's capacity once the master pointer is added. */
    call 3f,0xa67c               /* Exactly fills the zone. */
    call 3f,0                    /* No room is left. */
    finish
    subs

    .section .patch,"ax"         /* A RAM routine owns slot 0x22 and runs in place of the service. */
    begin
    move.l #0x13572468,0x9c00
    lea .Lhook(%pc),%a0
    move.l #0x22,%d0
    .word 0xa047                 /* SetTrapAddress */
    call 3f,0x40
    call 6f,0x40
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

    .section .independent,"ax"   /* A RAM routine owns NewPtr; NewHandle still runs natively. */
    begin
    lea .Lptr(%pc),%a0
    move.l #0x1e,%d0
    .word 0xa047                 /* SetTrapAddress */
    call 3f,8
    move.w 0x9408,(%a4)+
    finish
.Lptr:
    addq.w #1,0x9408
    rts
    subs

    .section .service,"ax"       /* Selected-disk observer control: NewHandle (sys + clear), then a word the test replaces. */
    begin
    call 6f,12
    .word 0xa9a0
    .word 0x60fe
9:  bra.s 9b
    subs
