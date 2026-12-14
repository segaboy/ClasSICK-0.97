/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
/* Authored CompactMem calls (SPEC-0166). The service needs no mounted volume, so these callers run directly after the
   boot loader. Each call loads D0 (a size, which CompactMem ignores), A0, D1 and A1 sentinels, calls by trap word,
   then appends a 24-byte record to the transcript at 0x9100: SR, D0, A0, D1, A1, the memory-error word at 0x220 and
   the long at 0x118 (TheZone). A completing block writes 0xac to the guard byte at 0x91f0. The callers write TheZone
   ($118) and ApplLimit ($130) directly where a block needs another current zone or a lower limit. */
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

    /* 3 NewPtr, 4 NewHandle, 5 NewPtr in the system zone, 6 CompactMem, 8 CompactMem with SYS. All end in the shared
       record at 7. */
    .macro subs
3:  .word 0xa11e
    bra.s 7f
4:  .word 0xa122
    bra.s 7f
5:  .word 0xa51e
    bra.s 7f
6:  .word 0xa04c
    bra.s 7f
8:  .word 0xa44c
7:  move.w %sr,(%a4)+
    move.l %d0,(%a4)+
    move.l %a0,(%a4)+
    move.l %d1,(%a4)+
    move.l %a1,(%a4)+
    move.w 0x220,(%a4)+
    move.l 0x118,(%a4)+
    rts
    .endm

    .section .zones,"ax"         /* Both zones, empty and then partly used; D0 on entry never matters. */
    begin
    call 6f,0x00020000           /* The selected disk's own size: the application zone is empty. */
    call 8f,0x00020000           /* SYS: the system zone is empty. */
    call 3f,0x7fffffff           /* memFullErr: the memory-error word is nonzero now. */
    call 6f,0x5a5a0000           /* noErr again, whatever D0 held. */
    call 3f,0x10
    call 4f,0x20
    call 5f,0x18
    call 6f,0                    /* Three blocks later. */
    call 8f,0xffffffff           /* A negative size is ignored too. */
    move.l #0x4000,0x118         /* The system zone becomes current. */
    call 6f,0x7fffffff           /* The plain word now names the system zone. */
    call 8f,2
    finish
    subs

    .section .limit,"ax"         /* ApplLimit bounds the application zone and only that. */
    begin
    move.l #0xa100,0x130
    call 3f,0x40
    call 6f,0x00020000
    call 3f,0x40                 /* Fills the zone to the limit exactly. */
    call 6f,0x00020000           /* Nothing is left: zero, Z set. */
    call 8f,0x00020000           /* The system zone is untouched. */
    move.l #0xa080,0x130         /* A limit below the cursor. */
    call 6f,0
    finish
    subs

    .section .patch,"ax"         /* A RAM routine owns slot 0x4c and runs in place of the service for both words. */
    begin
    move.l #0x13572468,0x9c00
    lea .Lhook(%pc),%a0
    move.l #0x4c,%d0
    .word 0xa047                 /* SetTrapAddress */
    call 6f,0x00020000
    call 8f,0x00020000
    call 3f,0x10                 /* NewPtr is not affected. */
    move.w 0x9408,(%a4)+
    finish
.Lhook:
    move.w %sr,-(%sp)
    addq.w #1,0x9408
    move.w (%sp)+,%ccr
    move.l #0x5522,%d0
    movea.l #0x9c00,%a0
    rts
    subs

    .section .independent,"ax"   /* A RAM routine owns NewHandle; CompactMem and NewPtr still run natively. */
    begin
    lea .Lhandle(%pc),%a0
    move.l #0x22,%d0
    .word 0xa047                 /* SetTrapAddress */
    call 3f,8
    call 6f,0x00020000
    call 8f,0x00020000
    move.w 0x9408,(%a4)+
    finish
.Lhandle:
    addq.w #1,0x9408
    rts
    subs

    .section .service,"ax"       /* Selected-disk observer control: CompactMem with SYS, then a word the test replaces. */
    begin
    call 8f,0x00020000
    .word 0xa9a0
    .word 0x60fe
9:  bra.s 9b
    subs
