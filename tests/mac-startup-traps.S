/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
/* Independently authored boot-disk caller. Assembled into the two startup
   blocks only by the host test; all result bytes belong to this fixture. */
    .text
    move.l %sp,0x9100
    moveq #0x46,%d0
    moveq #17,%d1
    moveq #18,%d2
    moveq #19,%d3
    movea.l #0x11112222,%a1
    move.w #0x271f,%sr
    .word 0xa146
    move.w %sr,0x9104
    move.l %a0,0x9106
    movea.l %a0,%a2

    moveq #0x47,%d0
    move.w #0x271f,%sr
    jsr (%a2)                   /* direct Get returns the actual Set routine */
    move.w %sr,0x910a
    move.l %a0,0x910c
    movea.l %a0,%a3

    moveq #0,%d0
    lea .Lpatch(%pc),%a0
    move.w #0x271b,%sr
    jsr (%a3)                   /* direct Set installs slot 0 */
    move.w %sr,0x9110
    movea.l #0x12345678,%a0
    .word 0xa046
    move.w %sr,0x9112           /* low D0=0; Z=1, X retained */
    move.l %a0,0x9114

    move.w #0x2710,%sr
    .word 0xa000                /* OS handler has no A0 result */
    move.w %sr,0x9118
    move.l %a0,0x911a
    move.w #0x2710,%sr
    .word 0xa100                /* same slot, returns A0 */
    move.w %sr,0x911e
    move.l %a0,0x9120
    move.l %d0,0x9124
    move.l %d1,0x9128
    move.l %d2,0x912c
    move.l %d3,0x9130
    move.l %a1,0x9134
    move.l %sp,0x9138
    move.b #0xbc,0x913c
.Lend:
    bra.s .Lend
.Lpatch:
    /* Prove nesting: reenter Get from inside the installed handler. */
    moveq #0x47,%d0
    .word 0xa146
    move.l %a0,0x9140
    moveq #33,%d1
    moveq #34,%d2
    movea.l #0x87654320,%a1
    movea.l #0xabcdef,%a0
    moveq #-1,%d0
    rts

    .section .new_ptr,"ax"
    moveq #0x1e,%d0
    .word 0xa146
    movea.l %a0,%a2               /* Save the ROM address supplied to guest code. */
    move.l #0x55a3ffff,0x10080
    moveq #17,%d1
    moveq #18,%d2
    movea.l #0x11223344,%a1
    moveq #3,%d0
    move.w #0x271f,%sr
    jsr (%a2)
    move.w %sr,0x9100
    move.l %d0,0x9102
    move.l %a0,0x9106
    move.w 0x220,0x910a
    move.l (%a0),0x910c           /* Plain allocation leaves all four bytes. */
    move.l %d1,0x9110
    move.l %a1,0x9114
    move.l %d2,0x9118
    move.l %sp,0x911c
    move.l #0x12340000,%d0
    move.w #0x270f,%sr
    jsr (%a2)
    move.w %sr,0x9120
    move.l %d0,0x9122
    move.l %a0,0x9126
    move.w 0x220,0x912a
    move.b #0xbc,0x913c
1:  bra.s 1b

    .section .mount_call,"ax"
    moveq #15,%d0
    .word 0xa146
    movea.l %a0,%a2
    lea -24(%sp),%sp
    movea.l %sp,%a0
    move.w #2,22(%a0)
    move.l #0x87654321,%d0
    move.w #0x271f,%sr
    jsr (%a2)                    /* A stack PB above the active return slot. */
    move.w %sr,0x9100
    move.l %d0,0x9102
    move.w 16(%a0),0x9106
    move.w 22(%a0),0x9108
    move.l %a0,0x910a
    lea 24(%sp),%sp
    movea.l #0x29300,%a0         /* Same physical RAM as $9300. */
    move.w #1,22(%a0)
    move.l #0x12345678,%d0
    .word 0xa00f                  /* This generated disk has no MFS signature. */
    move.w %sr,0x910e
    move.l %d0,0x9110
    move.w 0x9310,0x9114
    move.w 0x9316,0x9116
    move.l %a0,0x9118
    move.l %sp,0x911c
    move.b #0xbc,0x913c
1:  bra.s 1b

    .section .block_move,"ax"
    /* The large overlapping copy crosses $8000. Relocate its caller and
       stack first so the test itself stays above the destination. */
    lea .Lmove_caller(%pc),%a0
    movea.l #0x18000,%a1
    move.l #.Lmove_end-.Lmove_caller,%d0
    .word 0xa02e
    jmp 0x18000
.Lmove_caller:
    movea.l #0x1fa00,%sp
    moveq #0x2e,%d0
    .word 0xa146
    movea.l %a0,%a2
    movea.l #0x19212,%a1
    moveq #5,%d0
    move.w #0x271f,%sr
    jsr (%a2)                     /* Read the actual callable ROM, then record it. */
    move.w %sr,0x19200
    move.l %d0,0x19202
    move.l %a0,0x19206
    move.l %a1,0x1920a
    move.l %sp,0x1920e
    move.l #0x11223344,0x3100
    move.l #0xaabbccdd,0x13100
    move.b #0xce,0x13108
    movea.l #0x23100,%a0
    movea.l #0x3104,%a1
    move.l #0x10004,%d0
    move.w #0x270f,%sr
    jsr (%a2)                     /* 65,540 bytes, backward through RAM aliases. */
    move.w %sr,0x19218
    move.l %d0,0x1921a
    move.l %a0,0x1921e
    move.l %a1,0x19222
    move.l 0x3104,0x19226
    move.l 0x13104,0x1922a
    move.b 0x13108,0x1922e
    movea.l #0x19200,%a0
    movea.l #0x9100,%a1
    moveq #68,%d0
    .word 0xa02e
    move.b #0xbc,0x913c
1:  bra.s 1b
.Lmove_end:
