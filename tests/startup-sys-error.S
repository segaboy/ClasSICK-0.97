/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
/* Authored SysError blocks (SPEC-0159). SysError needs no mounted volume or resource map, so these callers run
   directly after the boot loader. Each call loads sentinels (D0 = the error code with a junk upper word, D1,
   A0, A1), calls SysError by trap word or, where marked, through the saved entry address in A3, then records
   D0-D1/A0-A1 at its register slot (16 bytes) and the stack pointer before (+0) and after (+4) the call at its
   trace slot. A completing block writes $AC to the guard byte; a refused call never returns. */
    .equ guard,0x91f0

    .macro begin
    move.l #0x7643c0de,-(%sp)    /* Neighboring caller stack data. */
    move.b #0x5a,guard
    .endm

    .macro sentinels code
    move.l #\code,%d0
    move.l #0x2468ace0,%d1
    movea.l #0x00009a00,%a0
    movea.l #0x00009b00,%a1
    .endm

    .macro record slot,regs
    movem.l %d0-%d1/%a0-%a1,\regs
    move.l %sp,\slot+4
    .endm

    .macro call slot,regs,code   /* By trap word. */
    sentinels \code
    move.l %sp,\slot
    .word 0xa9c9
    record \slot,\regs
    .endm

    .macro callj slot,regs,code  /* Through the saved native entry in A3. */
    sentinels \code
    move.l %sp,\slot
    jsr (%a3)
    record \slot,\regs
    .endm

    .macro finish
    move.b #0xac,guard
9:  bra.s 9b
    .endm

    .macro own label             /* A RAM routine owns the trap; A3 keeps the previous entry. */
    move.l #0x1c9,%d0
    .word 0xa146                 /* GetTrapAddress */
    movea.l %a0,%a3
    lea \label(%pc),%a0
    move.l #0x1c9,%d0
    .word 0xa047                 /* SetTrapAddress */
    .endm

    .section .greeting,"ax"
    begin
    call 0x9100,0x91a0,0x13570028    /* The greeting with a junk upper word. */
    call 0x9108,0x91b0,0x00000028    /* And again with a clean one: nothing remembers the first call. */
    finish

    .section .other,"ax"
    begin
    call 0x9100,0x91a0,0x13570029    /* Any other code is terminal. */
    finish

    .section .zero,"ax"
    begin
    call 0x9100,0x91a0,0x00280000    /* Code 40 in the upper word only: the low word is zero. */
    finish

    .section .stub,"ax"              /* A RAM routine owns the trap: even code 41 returns, nothing is checked. */
    begin
    own .Lstub
    call 0x9100,0x91a0,0x13570029
    finish
.Lstub:
    rts

    .section .patched,"ax"           /* The patch owns the first call; the saved entry then accepts the greeting. */
    begin
    own .Lpatch
    call 0x9100,0x91a0,0x13570029
    callj 0x9108,0x91b0,0x13570028
    finish
.Lpatch:
    rts

    .section .patched_bad,"ax"       /* The saved entry refuses any other code. */
    begin
    own .Lbad
    call 0x9100,0x91a0,0x13570029
    callj 0x9108,0x91b0,0x13570029
    finish
.Lbad:
    rts
