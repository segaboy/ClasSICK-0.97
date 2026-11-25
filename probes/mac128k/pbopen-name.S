/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
/* Only entered by the service-label ROM's OS lookup for PBOpen. The JSR
   return, trap argument and continuation precede saved D0/D1/D2/A0/A1. */
    .text
    .global name_entry
name_entry:
    move.l 24(%sp),%d0
    beq.w .Linvalid
    btst #0,%d0
    bne.w .Linvalid
    cmpi.l #0x20000-22,%d0
    bhi.w .Linvalid
    movea.l %d0,%a0
    move.l 18(%a0),%d0                 /* ioNamePtr */
    beq.w .Lnull
    cmpi.l #0x20000,%d0
    bcc.w .Linvalid
    movea.l %d0,%a0
    moveq #0,%d1
    move.b (%a0)+,%d1
    beq.w .Lempty
    add.l %d1,%d0                       /* Address of last counted byte. */
    cmpi.l #0x20000,%d0
    bcc.w .Linvalid
    move.b .Lmode(%pc),%d0
    bne.w .Lheader_names
    lea .Lnames(%pc),%a1
    moveq #0,%d2
.Lnext:
    moveq #0,%d3
    move.b (%a1)+,%d3
    beq.s .Lunknown
    movea.l %a1,%a2
    adda.l %d3,%a1
    cmp.l %d1,%d3
    bne.s .Lskip
    movea.l %a0,%a3
.Lcompare:
    cmpm.b (%a2)+,(%a3)+
    bne.s .Lskip
    subq.l #1,%d3
    bne.s .Lcompare
    lea .Lfound(%pc),%a1
    add.w %d2,%d2
    jmp (%a1,%d2.w)
.Lskip:
    addq.l #1,%d2
    bra.s .Lnext
.Lunknown:
    cmpi.b #0x2e,(%a0)
    beq.s .Ldot
    bra.s .Lother
.Lnames:
    .byte 6
    .ascii "System"
    .byte 6
    .ascii "Finder"
    .byte 5
    .ascii ".Sony"
    .byte 6
    .ascii ".Sound"
    .byte 6
    .ascii ".Print"
    .byte 0
    .even
.Lfound:
    .macro terminal key
    .global name_\key
name_\key:
1:  bra.s 1b
    .endm
    terminal system
    terminal finder
    terminal sony
    terminal sound
    terminal print
.Ldot:
    terminal other_dot
.Lother:
    terminal other
.Lempty:
    terminal empty
.Lnull:
    terminal null
.Linvalid:
    terminal invalid

    /* Mode 1 compares the full name. Mode 2 compares the final component
       after the last colon. The header slots are the seven loaded Str15
       fields; the host checks their counted contents against the source. */
.Lheader_names:
    cmpi.b #2,%d0
    bne.s .Lheader_start
    movea.l %a0,%a1
    move.w %d1,%d3
.Lcolon:
    subq.w #1,%d3
    cmpi.b #0x3a,(%a1)+
    bne.s .Lmore
    movea.l %a1,%a0
    move.w %d3,%d1
.Lmore:
    tst.w %d3
    bne.s .Lcolon
.Lheader_start:
    moveq #0,%d6                        /* All matching roles, including duplicates. */
    tst.w %d1
    beq.s .Lresult
    cmpi.w #15,%d1
    bhi.s .Lresult
    movea.l #0x800a,%a1
    moveq #0,%d2
.Lfield:
    cmp.b (%a1),%d1
    bne.s .Ladvance
    lea 1(%a1),%a2
    movea.l %a0,%a3
    move.w %d1,%d3
.Lfold_compare:
    move.b (%a2)+,%d4
    move.b (%a3)+,%d5
    .macro fold reg
    cmpi.b #'A',\reg
    bcs.s 9f
    cmpi.b #'Z',\reg
    bhi.s 9f
    ori.b #0x20,\reg
9:
    .endm
    fold %d4
    fold %d5
    cmp.b %d4,%d5
    bne.s .Ladvance
    subq.w #1,%d3
    bne.s .Lfold_compare
    bset %d2,%d6
.Ladvance:
    lea 16(%a1),%a1
    addq.w #1,%d2
    cmpi.w #7,%d2
    bne.s .Lfield
.Lresult:
    lea .Lmask(%pc),%a1
    add.w %d6,%d6
    jmp (%a1,%d6.w)
    .global name_mode
name_mode:
.Lmode:
    .byte 0,0
    .global name_mask
name_mask:
.Lmask:
    .rept 128
    .word 0x60fe
    .endr
    .section .note.GNU-stack,"",@progbits
