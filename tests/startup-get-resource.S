/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
/* Authored GetResource blocks; the preceding header holds a counted name at $80c0.
   Each call records 32 bytes at its slot: +0 sp at the trap, +4 sp after, +8 result, +12 neighbor,
   +16 ResErr, +18 *result, +22 record handle in the resident map, +26 SysMapHndl. */
    .equ SysMapHndl,0x0a54
    .equ SysResName,0x0ad8
    .equ ResErr,0x0a60
    .equ ApplLimit,0x0130
    .equ RecHandle,46            /* Reference-record handle offset in the authored map. */
    .equ PayloadLength,700
    .equ guard,0x91f0
    .equ T_OWN1,0x4f574e31
    .equ T_NONE,0x4e4f4e45

    .macro prepare init
    movea.l #0x9800,%a0
    move.w #1,22(%a0)
    .word 0xa00f
    tst.w %d0
    bne.w 9f
    movea.l #0x80c0,%a0
    movea.l #SysResName,%a1
    moveq #0,%d0
    move.b (%a0),%d0
    addq.w #1,%d0
    .word 0xa02e                 /* Copy the complete name into live SysResName. */
    movea.l #0xa69e,%a2          /* First free system-heap byte after this cold mount. */
    move.w #515,%d0
1:  move.l #0x6853a4fa,(%a2)+   /* Dirty 2,064 bytes; every refusal must leave them intact. */
    dbra %d0,1b
    .if \init
    move.w #0x6bb6,-(%sp)
    .word 0xa995                 /* InitResources */
    addq.l #2,%sp
    .endif
    move.l #0x7643c0de,-(%sp)    /* Neighboring caller stack data. */
    move.b #0x5a,guard
    .endm

    .macro record slot
    move.l %sp,\slot+4
    move.l (%sp)+,\slot+8
    move.l (%sp),\slot+12
    move.w ResErr,\slot+16
    movea.l \slot+8,%a0
    move.l %a0,%d0
    beq.s 1f
    move.l (%a0),\slot+18        /* The master pointer behind a returned handle. */
1:  movea.l SysMapHndl,%a0
    move.l %a0,\slot+26
    move.l %a0,%d0
    beq.s 2f
    movea.l (%a0),%a0
    move.l RecHandle(%a0),\slot+22
2:
    .endm

    .macro request type,id,slot
    move.l #0x5a5a1234,-(%sp)    /* Space for the Pascal Handle result. */
    move.l #\type,-(%sp)
    move.w #\id,-(%sp)
    move.l %sp,\slot
    .word 0xa9a0
    record \slot
    .endm

    .macro copy src              /* BlockMove the payload out through the returned handle. */
    movea.l \src,%a0
    move.l %a0,%d0
    beq.s 1f
    movea.l (%a0),%a0
    movea.l #0x9400,%a1
    move.l #PayloadLength,%d0
    .word 0xa02e
1:
    .endm

    .macro finish                /* The two NewPtr probes reveal both heap cursors. */
    move.l #2,%d0
    .word 0xa51e
    move.l %a0,0x9180
    move.w %d0,0x9188
    move.l #2,%d0
    .word 0xa11e
    move.l %a0,0x9184
    move.w %d0,0x918a
    move.b #0xac,guard
9:  bra.s 9b
    .endm

    .section .present,"ax"
    prepare 1
    request T_OWN1,-7,0x9100
    request T_OWN1,-7,0x9120     /* A repeated lookup returns the same handle. */
    copy 0x9108
    finish

    .section .absent,"ax"
    prepare 1
    request T_OWN1,5,0x9100      /* No such ID. */
    request T_NONE,-7,0x9120     /* No such type. */
    finish

    .section .nomem,"ax"
    prepare 1
    move.l #0x10100,ApplLimit    /* Only $80 bytes remain in the application zone. */
    request T_OWN1,-7,0x9100
    request T_OWN1,-7,0x9120
    finish

    .section .corrupt,"ax"
    prepare 1
    movea.l SysMapHndl,%a0
    movea.l (%a0),%a0
    move.l #0x00010001,RecHandle(%a0)   /* An odd handle outside the heap in the resident map. */
    request T_OWN1,-7,0x9100
    finish

    .section .before_init,"ax"
    prepare 0                    /* InitResources never ran: there is no resource map. */
    request T_OWN1,-7,0x9100
    finish

    .section .patched,"ax"
    prepare 1
    move.l #0x1a0,%d0
    .word 0xa146                 /* GetTrapAddress */
    movea.l %a0,%a3
    lea .Lpatch(%pc),%a0
    move.l #0x1a0,%d0
    .word 0xa047                 /* SetTrapAddress */
    request T_OWN1,-7,0x9100     /* The RAM routine owns this return. */
    move.l #0x5a5a1234,-(%sp)    /* The saved native entry is still callable directly. */
    move.l #T_OWN1,-(%sp)
    move.w #-7,-(%sp)
    move.l %sp,0x9120
    jsr (%a3)
    record 0x9120
    copy 0x9128
    finish
.Lpatch:
    clr.l 10(%sp)                /* Pascal routine: NIL result, then pop its own arguments. */
    move.l (%sp),6(%sp)
    addq.l #6,%sp
    rts
