/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
/* Authored DetachResource blocks (SPEC-0165); the preceding header holds a counted name at $80c0. The setup, GetResource
   and heap-probe macros are those of startup-get-resource.S. A GetResource call records 32 bytes at its slot: +0 sp at
   the trap, +4 sp after, +8 result, +12 neighbor, +16 ResErr, +18 *result, +22 record handle in the resident map,
   +26 SysMapHndl. Slots are 32 bytes from $9200. A ReleaseResource or DetachResource call records +0 sp at the trap, +4 sp after, +8 ResErr, +10 the master pointer
   behind the handle (0 for a NIL handle), +14 the reference record's handle in the resident map, +18 neighbor. */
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
    movea.l #0x469e,%a2          /* First free system-heap byte after this cold mount. */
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

    .macro release slot,src      /* ReleaseResource(handle at \src), then the record described above. */
    move.l \src,-(%sp)
    move.l %sp,\slot
    .word 0xa9a3
    rrecord \slot,\src
    .endm

    .macro detach slot,src       /* DetachResource(handle at \src), then the same record. */
    move.l \src,-(%sp)
    move.l %sp,\slot
    .word 0xa992
    rrecord \slot,\src
    .endm

    .macro rrecord slot,src      /* The record described above; a subroutine keeps each section inside two sectors. */
    lea \slot,%a4
    lea \src,%a5
    bsr.w 8f
    .endm

    .macro rsub                  /* a4: slot; a5: the handle's address; the stack top is the caller's return address. */
8:
    lea 4(%sp),%a0
    move.l %a0,4(%a4)
    move.w ResErr,8(%a4)
    clr.l 10(%a4)
    movea.l (%a5),%a0
    move.l %a0,%d0
    beq.s 1f
    move.l (%a0),10(%a4)
1:  movea.l SysMapHndl,%a0
    movea.l (%a0),%a0
    move.l RecHandle(%a0),14(%a4)
    move.l 4(%sp),18(%a4)
    rts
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

    .section .detach,"ax"        /* GetResource, Detach (once, twice), reload to a new handle, Release old and new. */
    prepare 1
    request T_OWN1,-7,0x9200
    detach 0x9220,0x9208
    detach 0x9240,0x9208
    request T_OWN1,-7,0x9260
    release 0x9280,0x9208        /* The detached handle is no longer a resource handle. */
    release 0x92a0,0x9268
    finish
    rsub

    .section .after_release,"ax" /* Release, then Detach the released handle: the map entry is cleared, and a reload works. */
    prepare 1
    request T_OWN1,-7,0x9200
    release 0x9220,0x9208
    detach 0x9240,0x9208
    request T_OWN1,-7,0x9260
    finish
    rsub

    .section .absent,"ax"        /* Handles that are not resource handles, before and after GetResource has run. */
    prepare 1
    clr.l 0x9190                 /* A NIL handle. */
    detach 0x9200,0x9190
    move.l #8,%d0
    .word 0xa122                 /* NewHandle: not a resource handle; the map has not been cached yet. */
    move.l %a0,0x9194
    detach 0x9220,0x9194
    request T_OWN1,-7,0x9240
    detach 0x9260,0x9194         /* The map is cached now; the handle is still not in it. */
    finish
    rsub

    .section .patched,"ax"       /* A RAM routine owns slot $192; the saved native entry still detaches directly. */
    prepare 1
    move.l #0x192,%d0
    .word 0xa146                 /* GetTrapAddress */
    movea.l %a0,%a3
    lea .Lpatch(%pc),%a0
    move.l #0x192,%d0
    .word 0xa047                 /* SetTrapAddress */
    clr.w 0x9408
    request T_OWN1,-7,0x9200
    detach 0x9220,0x9208         /* The RAM routine owns this return and detaches nothing. */
    move.w 0x9408,0x9260
    move.l 0x9208,-(%sp)         /* Call the saved native entry directly. */
    move.l %sp,0x9240
    jsr (%a3)
    rrecord 0x9240,0x9208
    finish
    rsub
.Lpatch:
    addq.w #1,0x9408
    move.l (%sp),4(%sp)          /* Pascal procedure: pop its own argument. */
    addq.l #4,%sp
    rts

    .section .before_init,"ax"   /* InitResources never ran: there is no resource map and the call is refused. */
    prepare 0
    clr.l 0x9190
    detach 0x9200,0x9190
    finish
    rsub

    .section .service,"ax"       /* Selected-disk observer control: DetachResource, then a word the test replaces. */
    prepare 1
    clr.l -(%sp)                 /* A NIL handle: no GetResource has run, so the call fails with resNotFound and returns. */
    .word 0xa992
    .word 0xa9a0
    .word 0x60fe
9:  bra.s 9b
