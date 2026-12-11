/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
    .macro body mode
    moveq #4,%d0
    .word 0xa11e
    move.l #0x76543210,(%a0)
    moveq #4,%d0
    .word 0xa51e
    move.l #0x456789ab,(%a0)
    .if \mode
    moveq #0x57,%d0
    .word 0xa146
    movea.l %a0,%a3
    moveq #0x57,%d0
    lea handler\@(%pc),%a0
    .word 0xa047
    .endif
    move.w #0x5a3c,0x220
    movea.l #0xe300,%a0
    movea.l #0x13579bdf,%a1
    move.l #0x1234aaaa,%d0
    move.l #0x24681357,%d1
    move.l #0x11223344,%d2
    ori.b #0x1f,%ccr
    .if \mode == 2
    jsr (%a3)
    .else
    .word 0xa057
    .endif
    move.w %sr,0x9118
    move.w 0x220,0x9124
    movem.l %d0-%d2/%a0-%a1/%a7,0x9100
    moveq #2,%d0
    .word 0xa11e
    move.l %a0,0x911a
    moveq #2,%d0
    .word 0xa51e
    move.l %a0,0x911e
    move.b #0xac,0x9122
1:  bra.s 1b
handler\@:
    move.w #0x4321,%d0
    rts
    .endm
    .section .ignored,"ax"
    body 0
    .section .patched,"ax"
    body 1
    .section .direct,"ax"
    body 2
