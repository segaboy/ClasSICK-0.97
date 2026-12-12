/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
/* Authored InitApplZone calls (SPEC-0162). The service needs no mounted volume, so these callers run directly
   after the boot loader. Each call loads D0 (a size, or a high-word sentinel for InitApplZone), A0, D1 and A1
   sentinels, calls by trap word, then appends a 24-byte record to the transcript at 0x9100: SR, D0, A0, D1, A1,
   the memory-error word at 0x220 and the long at 0x118 (TheZone). A completing block writes 0xac to the guard
   byte at 0x91f0. The callers write TheZone ($118) and ApplLimit ($130) directly where a block needs another
   current zone or a lower limit. */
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

    /* 3 NewPtr, 4 NewHandle, 5 NewPtr in the system zone, 6 InitApplZone. All end in the shared record at 7. */
    .macro subs
3:  .word 0xa11e
    bra.s 7f
4:  .word 0xa122
    bra.s 7f
5:  .word 0xa51e
    bra.s 7f
6:  .word 0xa02c
7:  move.w %sr,(%a4)+
    move.l %d0,(%a4)+
    move.l %a0,(%a4)+
    move.l %d1,(%a4)+
    move.l %a1,(%a4)+
    move.w 0x220,(%a4)+
    move.l 0x118,(%a4)+
    rts
    .endm

    .section .reset,"ax"         /* Blocks in both zones, a failed request, then InitApplZone. */
    begin
    call 3f,0x10                 /* Application zone. */
    call 4f,0x20                 /* A handle in the application zone. */
    call 5f,0x18                 /* System zone. */
    move.l #0xa000,0x118         /* The system zone becomes current. */
    call 3f,8
    call 3f,0x7fffffff           /* memFullErr: the memory-error word is nonzero now. */
    call 6f,0x5a5a0000           /* Discards the application zone, makes it current, clears the error word. */
    call 3f,0x10                 /* The first application block returns to the zone's start. */
    call 5f,4                    /* The system zone's cursor kept its place. */
    finish
    subs

    .section .limit,"ax"         /* ApplLimit is untouched and exhaustion is forgotten. */
    begin
    move.l #0x10100,0x130
    call 3f,0x40
    call 6f,0x5a5a0000
    call 3f,0x80                 /* Fills the zone to the limit exactly. */
    call 3f,2                    /* No room is left. */
    call 6f,0x5a5a0000
    call 3f,0x80                 /* The same room is there again. */
    call 6f,0x5a5a0000
    call 6f,0x5a5a0000           /* Repeating the call changes nothing more. */
    finish
    subs

    .section .patch,"ax"         /* A RAM routine owns slot 0x2c and runs in place of the service. */
    begin
    move.l #0x13572468,0x9c00
    lea .Lhook(%pc),%a0
    move.l #0x2c,%d0
    .word 0xa047                 /* SetTrapAddress */
    call 3f,0x10
    call 6f,0x5a5a0000
    call 3f,0x10                 /* Not reset: the next block follows the first. */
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

    .section .independent,"ax"   /* A RAM routine owns NewHandle; InitApplZone still runs natively. */
    begin
    lea .Lhandle(%pc),%a0
    move.l #0x22,%d0
    .word 0xa047                 /* SetTrapAddress */
    call 3f,8
    call 6f,0x5a5a0000
    call 3f,8
    move.w 0x9408,(%a4)+
    finish
.Lhandle:
    addq.w #1,0x9408
    rts
    subs

    .section .service,"ax"       /* Selected-disk observer control: InitApplZone, then a word the test replaces. */
    begin
    call 6f,0x5a5a0000
    .word 0xa9a0
    .word 0x60fe
9:  bra.s 9b
    subs
