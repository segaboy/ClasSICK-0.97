/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Original 128K standalone boot blocks. All absolute RAM references are
   published interfaces. Unknown callback results never reach the display. */
    .text
    .equ screen,0x1a700
    .equ vector,0x810
    .equ pattern,0x6d6d6d6d
    .equ blocks,64
    .equ saved_args,192
    .equ call_sp,896
.Ldisk:
    .word 0x4c4b
    bra.w .Lstart
    .word 0,0
    .byte 6
    .ascii "System"
    .org 26
    .byte 6
    .ascii "Finder"
    .org 138
.Lstart:
    move.w #0x2700,%sr
    lea screen,%a0
    move.w #5471,%d0
.Lwhite:
    clr.l (%a0)+
    dbra %d0,.Lwhite
    /* Visible single progress bar while a present vector has yet to return. */
    move.l #-1,screen+128
    tst.l vector
    bne.s .Lpresent
    move.b #1,screen+1
    bra.w .Ldraw
.Lpresent:
    /* Reserve a private stack below the incoming SP. If firmware placed its
       two executable sectors in that interval, move below them first. */
    movea.l %sp,%a6
    lea .Ldisk(%pc),%a1
    cmpa.l %a1,%a6
    bls.s .Lworkspace
    lea -1024(%a6),%a0
    lea 1024(%a1),%a2
    cmpa.l %a2,%a0
    bhs.s .Lworkspace
    movea.l %a1,%a6
.Lworkspace:
    lea -1024(%a6),%a6
    lea .Lanchor(%pc),%a1
    move.l %a6,(%a1)
    movea.l %a6,%a1
    moveq #7,%d0
    move.l #0x51510000,%d1
.Ldata_inputs:
    move.l %d1,(%a1)+
    addq.l #1,%d1
    dbra %d0,.Ldata_inputs
    lea blocks(%a6),%a0
    moveq #6,%d0
.Lpointer_inputs:
    move.l %a0,(%a1)+
    move.l #pattern,(%a0)+
    move.l #pattern,(%a0)+
    move.l #pattern,(%a0)+
    move.l #pattern,(%a0)+
    dbra %d0,.Lpointer_inputs
    lea call_sp(%a6),%sp
    lea saved_args(%a6),%a1
    lea blocks(%a6),%a0
    move.l %a0,(%a1)+
    lea 16(%a0),%a0
    move.l %a0,(%a1)+
    move.l #pattern,(%a1)+
    move.l #pattern,(%a1)
    lea saved_args(%a6),%a1
    move.l (%a1)+,(%sp)
    move.l (%a1)+,4(%sp)
    move.l (%a1)+,8(%sp)
    move.l (%a1),12(%sp)
    /* RTS here delivers a genuine JSR-compatible stack and exposes every
       controlled register to the preinstalled callback. */
    pea .Lreturned(%pc)
    move.l vector,-(%sp)
    movem.l (%a6),%d0-%d7/%a0-%a6
    rts
.Lreturned:
    /* Leave the parameter area intact even if the callback popped arguments. */
    lea -128(%sp),%sp
    movem.l %d0-%d7/%a0-%a6,-(%sp)
    movea.l %sp,%a3
    lea 188(%sp),%a1
    movea.l .Lanchor(%pc),%a6
    lea call_sp(%a6),%a0
    suba.l %a0,%a1
    move.l %a1,%d0
    beq.s .Lbalanced
    moveq #1,%d1
    cmpi.l #4,%d0
    beq.s .Limbalance
    addq.b #1,%d1
    cmpi.l #8,%d0
    beq.s .Limbalance
    addq.b #1,%d1
.Limbalance:
    move.b %d1,screen+25
.Lbalanced:
    /* Subroutines below use space below the capture, away from arguments. */
    movea.l %a6,%a4
    lea screen+2,%a5
    moveq #14,%d6
.Lregister:
    move.l (%a3)+,%d0
    move.l (%a4)+,%d1
    bsr.w .Lcategory
    move.b %d0,(%a5)+
    dbra %d6,.Lregister
    lea blocks(%a6),%a3
    lea .Lfill(%pc),%a4
    moveq #6,%d6
.Lscratch:
    bsr.s .Lregion
    move.b %d0,(%a5)+
    lea 16(%a3),%a3
    dbra %d6,.Lscratch
    lea call_sp(%a6),%a3
    lea saved_args(%a6),%a4
    bsr.s .Lregion
    move.b %d0,(%a5)
    move.b #2,screen+1
    /* Clear captured caller values and any unused callback stack contents
       before halting. No calls occur from inside this erase. */
    movea.l %a6,%a0
    move.w #255,%d0
.Lerase:
    clr.l (%a0)+
    dbra %d0,.Lerase
    bra.w .Ldraw
.Lregion:
    /* Recognize writes in the whole 16-byte caller-owned window. */
    movea.l %a3,%a0
    movea.l %a4,%a1
    moveq #3,%d2
.Lmatch:
    cmpm.l (%a0)+,(%a1)+
    bne.s .Lchanged
    dbra %d2,.Lmatch
    moveq #0,%d0
    rts
.Lchanged:
    tst.l (%a3)
    bne.s .Lbitmap
    cmpi.l #0x01560200,4(%a3)
    bne.s .Lscalar
    moveq #10,%d0
    rts
.Lbitmap:
    cmpi.l #screen,(%a3)
    bne.s .Lscalar
    cmpi.w #64,4(%a3)
    bne.s .Lscalar
    tst.l 6(%a3)
    bne.s .Lscalar
    cmpi.l #0x01560200,10(%a3)
    bne.s .Lscalar
    moveq #11,%d0
    rts
.Lscalar:
    move.l (%a3),%d0
    move.l (%a4),%d1
    cmp.l %d1,%d0
    bne.s .Lcategory
    moveq #9,%d0
    rts
.Lcategory:
    cmp.l %d1,%d0
    bne.s .Lnew
    moveq #0,%d0
    rts
.Lnew:
    lea .Lgeometry(%pc),%a0
    moveq #1,%d1
.Lfind:
    cmp.l (%a0)+,%d0
    beq.s .Lfound
    addq.l #1,%d1
    cmpi.b #9,%d1
    bne.s .Lfind
.Lfound:
    move.l %d1,%d0
    rts
.Ldraw:
    /* A fixed black tick at left identifies each row. A second tick, offset
       16 pixels per category, lets a human read results on bare hardware. */
    lea screen+1,%a0
    lea screen+1024,%a1
    moveq #24,%d6
.Lrow:
    moveq #0,%d0
    move.b (%a0)+,%d0
    add.w %d0,%d0
    lea 4(%a1,%d0.w),%a2
    moveq #3,%d1
.Ltick:
    move.b #-1,(%a1)
    move.b #-1,(%a2)
    lea 64(%a1),%a1
    lea 64(%a2),%a2
    dbra %d1,.Ltick
    lea 384(%a1),%a1
    dbra %d6,.Lrow
    move.b #0xac,screen
    move.l #0x53565231,screen+26
.Lstop:
    bra.s .Lstop
.Lgeometry:
    .long 512,342,64,21888,0x01560200,0x02000156,screen,0
.Lfill:
    .long pattern,pattern,pattern,pattern
.Lanchor:
    .long 0
    .org 1024
    .section .note.GNU-stack,"",@progbits
