/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
/* Authored callers for the Mac startup profile's services that need neither a mounted volume nor a launched
   application: SPEC-0181 DisposHandle, SPEC-0182 TEInit, SPEC-0183 InitDialogs, SPEC-0184 InitAllPacks and SPEC-0186
   SetCursor. They run straight after the boot loader. The transcript is at 0x9100; a block that completes writes 0xac
   to the guard byte at 0x91f0, and a refused call leaves the guard at 0x5a with the profile stopped. D1 and A1 carry
   sentinels so a service that clobbers them shows. */
    .macro begin
    movea.l #0x9100,%a4
    move.b #0x5a,0x91f0
    move.l %sp,0x91e0               /* the stack pointer the block started with */
    .endm

    .macro regs
    move.l #0x5a5a1234,%d0
    move.l #0x2468ace0,%d1
    movea.l #0x9a00,%a0
    movea.l #0x9b00,%a1
    .endm

    /* SR, D0, A0, D1, A1, SP: 22 bytes. */
    .macro rec
    move.w %sr,(%a4)+
    move.l %d0,(%a4)+
    move.l %a0,(%a4)+
    move.l %d1,(%a4)+
    move.l %a1,(%a4)+
    move.l %sp,(%a4)+
    .endm

    .macro finish
    move.b #0xac,0x91f0
9:  bra.s 9b
    .endm

    .section .dispose,"ax"           /* DisposHandle (A023) of NIL: nilHandleErr, nothing else changes. */
    begin
    move.l #0x7fffffff,%d0
    .word 0xa11e                     /* NewPtr that cannot succeed: MemErr is memFullErr first */
    regs
    suba.l %a0,%a0
    move.w #0x2710,%sr               /* X set */
    .word 0xa023
    rec
    move.w 0x220,(%a4)+              /* MemErr */
    moveq #16,%d0
    .word 0xa11e                     /* NewPtr: the zone's cursor did not move */
    move.l %a0,(%a4)+
    regs
    suba.l %a0,%a0
    move.w #0x2700,%sr               /* no flag set */
    .word 0xa023                     /* again */
    rec
    finish

    .section .dispose_live,"ax"      /* A handle that is not NIL: the profile has no block release, so it stops. */
    begin
    regs
    .word 0xa023
    finish

    .section .teinit,"ax"            /* TEInit (A9CC): one empty relocatable block in the current zone. */
    begin
    clr.l 0x0ab4
    move.l #0x12345678,0x0ab0
    regs
    move.w #0x2710,%sr
    .word 0xa9cc
    rec
    move.l 0x0ab4,(%a4)+             /* TEScrpHandle */
    move.l 0x0ab0,(%a4)+             /* TEScrpLength */
    movea.l 0x0ab4,%a2
    move.l (%a2),(%a4)+              /* its master pointer */
    move.w 0x220,(%a4)+              /* MemErr */
    moveq #16,%d0
    .word 0xa11e                     /* NewPtr: lands after the block */
    move.l %a0,(%a4)+
    move.l #0x4000,0x118             /* TheZone: the system zone */
    .word 0xa9cc
    move.l 0x0ab4,(%a4)+
    movea.l 0x0ab4,%a2
    move.l (%a2),(%a4)+
    finish

    .section .teinit_full,"ax"       /* No room for the block: the profile stops and TEScrpHandle is untouched. */
    begin
    move.l #0x5a5a5a5a,0x0ab4
    move.l #0x1067c,%d0
    .word 0xa11e                     /* NewPtr: fills the application zone exactly */
    regs
    .word 0xa9cc
    finish

    .section .initdialogs,"ax"       /* InitDialogs (A97B): the resume procedure goes to ResumeProc ($A8C). */
    begin
    move.l #0x5a5a5a5a,0x0a8c
    regs
    move.l #0x00009c80,-(%sp)
    move.w #0x2710,%sr
    .word 0xa97b
    rec
    move.l 0x0a8c,(%a4)+
    clr.l -(%sp)                     /* NIL */
    .word 0xa97b
    move.l %sp,(%a4)+
    move.l 0x0a8c,(%a4)+
    finish

    .section .initallpacks,"ax"      /* InitAllPacks (A9E6): accepted with no effect. */
    begin
    move.l #0x22222222,%d2
    move.l #0x33333333,%d3
    move.l #0x44444444,%d4
    move.l #0x55555555,%d5
    move.l #0x66666666,%d6
    move.l #0x77777777,%d7
    movea.l #0x9a80,%a2
    move.l #0x5a5a5a5a,0x0a8c
    regs
    move.w #0x2710,%sr
    .word 0xa9e6
    rec
    movem.l %d2-%d7/%a2,(%a4)
    lea 28(%a4),%a4
    move.l 0x0a8c,(%a4)+
    finish

    /* A 68-byte cursor record at 0x9a00 (bytes 0x40 to 0x83) and the 148 bytes at $840 filled with 0xee: TheCrsr
       (68 bytes at $844) and the neighbours the profile must not touch. */
    .macro cursor_setup
    movea.l #0x9a00,%a2
    moveq #0x40,%d2
    moveq #67,%d3
1:  move.b %d2,(%a2)+
    addq.b #1,%d2
    dbra %d3,1b
    movea.l #0x840,%a2
    moveq #-18,%d2
    move.w #147,%d3
2:  move.b %d2,(%a2)+
    dbra %d3,2b
    .endm

    .section .setcursor,"ax"         /* SetCursor (A851): the record is copied to TheCrsr. */
    begin
    cursor_setup
    regs
    pea 0x9a00
    move.w #0x2710,%sr
    .word 0xa851
    rec
    movea.l #0x9200,%a2              /* the span as the call left it */
    movea.l #0x840,%a0
    move.w #147,%d3
3:  move.b (%a0)+,(%a2)+
    dbra %d3,3b
    finish

    .section .setcursor_odd,"ax"     /* A record at an odd address: the profile stops with TheCrsr untouched. */
    begin
    cursor_setup
    regs
    pea 0x9a01
    .word 0xa851
    finish

    .section .setcursor_over,"ax"    /* A record that overlaps TheCrsr itself: refused. */
    begin
    cursor_setup
    regs
    pea 0x850
    .word 0xa851
    finish

    /* 32 bytes of 0xee at 0x9300: room for two event records. */
    .macro event_setup
    move.l #0x00001234,0x016a        /* Ticks */
    move.l #0x00640032,0x0830        /* Mouse: vertical 100, horizontal 50 */
    movea.l #0x9300,%a2
    moveq #31,%d3
1:  move.b #0xee,(%a2)+
    dbra %d3,1b
    .endm

    .section .event,"ax"             /* GetNextEvent (A970) and EventAvail (A971) with no event source: FALSE and a null event. */
    begin
    event_setup
    regs
    move.w #0x0100,-(%sp)            /* the Boolean result slot: TRUE, so a call that does not store FALSE shows */
    move.w #-1,-(%sp)                /* everyEvent */
    pea 0x9300
    move.w #0x2710,%sr
    .word 0xa971
    rec                              /* the result slot is still on the stack */
    move.w (%sp)+,(%a4)+
    move.w #0x0100,-(%sp)
    move.w #0x0008,-(%sp)            /* keyDownMask: with no events the mask selects nothing */
    pea 0x9310
    .word 0xa970
    move.w (%sp)+,(%a4)+
    move.l %sp,(%a4)+
    finish

    .section .event_odd,"ax"         /* A record at an odd address: refused with the record untouched. */
    begin
    event_setup
    regs
    clr.w -(%sp)
    move.w #-1,-(%sp)
    pea 0x9301
    .word 0xa971
    finish

    .section .event_low,"ax"         /* A record in the low-memory globals page (below $828): refused. */
    begin
    event_setup
    movea.l #0x700,%a2
    moveq #15,%d3
1:  move.b #0xee,(%a2)+
    dbra %d3,1b
    regs
    clr.w -(%sp)
    move.w #-1,-(%sp)
    pea 0x700
    .word 0xa970
    finish

    .section .event_mouse,"ax"       /* A record overlapping Mouse itself: refused. */
    begin
    event_setup
    movea.l #0x82c,%a2
    moveq #15,%d3
1:  move.b #0xee,(%a2)+
    dbra %d3,1b
    move.l #0x00640032,0x0830
    regs
    clr.w -(%sp)
    move.w #-1,-(%sp)
    pea 0x82c
    .word 0xa971
    finish

    .section .wmgr,"ax"              /* GetWMgrPort (A910) returns the global WMgrPort ($9DE) through the variable. */
    begin
    move.l #0x00012345,0x09de
    move.l #0x5a5a5a5a,0x9300
    regs
    pea 0x9300
    move.w #0x2710,%sr
    .word 0xa910
    rec
    move.l 0x9300,(%a4)+
    finish

    .section .wmgr_noport,"ax"       /* No Window Manager port yet: the profile stops and the variable is untouched. */
    begin
    clr.l 0x09de
    move.l #0x5a5a5a5a,0x9300
    regs
    pea 0x9300
    .word 0xa910
    finish

    .section .wmgr_odd,"ax"          /* A variable at an odd address: refused. */
    begin
    move.l #0x00012345,0x09de
    move.l #0x5a5a5a5a,0x9300
    regs
    pea 0x9301
    .word 0xa910
    finish

    .section .note.GNU-stack,"",@progbits
