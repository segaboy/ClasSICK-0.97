/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
/* Independent, synchronous File Manager callers in two authored boot blocks. */
    .equ ioResult,16
    .equ ioRefNum,24
    .equ ioMisc,28
    .equ openPB,0x9300
    .equ eofPB,0x9400
    .equ guard,0x91f0

    .macro begin
    movea.l #openPB,%a0
    move.w #1,22(%a0)
    .word 0xa00f                 /* Mount the authored volume in drive 1. */
    tst.w %d0
    bne.w 9f
    movea.l #0x9100,%a4
    move.l #0x80a0,18(%a0)       /* Pascal name in the authored boot header area. */
    move.w #0x6574,ioRefNum(%a0)
    move.w #1,26(%a0)            /* Version 0, fsRdPerm. */
    clr.l ioMisc(%a0)            /* Use the volume buffer. */
    .endm

    .macro call service
    move.w #0x4567,ioResult(%a0)
    move.l #0x1357abcd,%d0
    ori.b #0x1f,%ccr
    .word \service
    .endm

    .macro capture
    move.w %sr,(%a4)+
    move.l %d0,(%a4)+
    move.w ioResult(%a0),(%a4)+
    move.w ioRefNum(%a0),(%a4)+
    move.l ioMisc(%a0),(%a4)+
    move.l %a0,(%a4)+
    move.l %sp,(%a4)+
    .endm

    .macro finish
    move.b #0xac,guard
9:  bra.s 9b
    .endm

    .section .reference,"ax"
    begin
    call 0xa00a
    capture
    move.w ioRefNum(%a0),%d3     /* Propagate the live result, independent of its number. */
    move.l #0xa55a5aa5,openPB+22 /* Poison the original PB after opening. */
    movea.l #eofPB,%a0
    move.w %d3,ioRefNum(%a0)
    eori.w #0x4000,ioRefNum(%a0)
    move.l #0xcafed00d,ioMisc(%a0)
    call 0xa011
    capture
    move.w %d3,ioRefNum(%a0)
    call 0xa011
    capture
    move.l #0x10203040,ioMisc(%a0)
    call 0xa011
    capture
    finish

    .section .openonly,"ax"
    begin
    call 0xa00a
    capture
    finish

    .section .duplicate,"ax"
    begin
    call 0xa00a
    capture
    move.w #0x6574,ioRefNum(%a0)
    move.b #0x5a,guard
    call 0xa00a
    finish

    .section .callerbuffer,"ax"
    begin
    move.l #0x9700,ioMisc(%a0)
    move.b #0x5a,guard
    call 0xa00a
    finish

    .section .badpb,"ax"
    begin
    move.w #0x4567,ioResult(%a0)
    move.b #0x5a,guard
    movea.l #openPB+1,%a0       /* Odd PB must be refused before publishing anything. */
    .word 0xa00a
    finish

    .section .patches,"ax"
    begin
    moveq #0x0a,%d0
    .word 0xa146
    movea.l %a0,%a2
    lea .LpatchOpen(%pc),%a0
    moveq #0x0a,%d0
    .word 0xa047
    moveq #0x11,%d0
    .word 0xa146
    movea.l %a0,%a3
    lea .LpatchEOF(%pc),%a0
    moveq #0x11,%d0
    .word 0xa047
    movea.l #openPB,%a0
    call 0xa00a
    capture
    call 0xa011
    capture
    movea.l %a2,%a0
    moveq #0x0a,%d0
    .word 0xa047
    movea.l %a3,%a0
    moveq #0x11,%d0
    .word 0xa047
    movea.l #openPB,%a0
    clr.l ioMisc(%a0)
    call 0xa00a
    capture
    call 0xa011
    capture
    finish
.LpatchOpen:
    move.w #0x1177,ioRefNum(%a0)
    move.w #0x3355,ioResult(%a0)
    move.w #0x3355,%d0
    rts
.LpatchEOF:
    move.l #0x53544745,ioMisc(%a0)
    move.w #0x2244,ioResult(%a0)
    move.w #0x2244,%d0
    rts
