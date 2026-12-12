/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
/* Authored InitFonts blocks; the preceding header holds a counted name at $80c0.
   The authored map holds one resource; its reference record is at RecHandle. GetResource calls record 32 bytes
   at their slot as in startup-get-resource.S. An InitFonts call records the same fields with +8 unused (it has no
   result) and +18 the master pointer behind the record's handle; its four registers go to the register area, 16
   bytes per slot: D0, D1, A0, A1, each loaded with a sentinel before the trap. */
    .equ SysMapHndl,0x0a54
    .equ SysResName,0x0ad8
    .equ ResErr,0x0a60
    .equ ApplLimit,0x0130
    .equ RecHandle,46            /* Reference-record handle offset in the authored map. */
    .equ PayloadLength,700
    .equ guard,0x91f0
    .equ T_FONT,0x464f4e54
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

    /* Each caller block is limited to the two startup sectors, so the recording code is shared: a call stores its
       slot address in A4 and branches to one of the two routines every block ends with (local labels 3 and 4). */
    .macro sub_get               /* After GetResource: pops the Handle result, records 32 bytes at (A4). */
3:
    lea 4(%sp),%a0
    move.l %a0,4(%a4)            /* sp after the call, as the caller sees it */
    move.l (%a0),8(%a4)          /* the Handle result */
    move.l 4(%a0),12(%a4)        /* the neighboring caller data */
    movea.l (%sp)+,%a1
    addq.l #4,%sp                /* pop the result */
    move.w ResErr,16(%a4)
    movea.l 8(%a4),%a0
    move.l %a0,%d0
    beq.s 1f
    move.l (%a0),18(%a4)         /* The master pointer behind a returned handle. */
1:  movea.l SysMapHndl,%a0
    move.l %a0,26(%a4)
    move.l %a0,%d0
    beq.s 2f
    movea.l (%a0),%a0
    move.l RecHandle(%a0),22(%a4)
2:  jmp (%a1)
    .endm

    .macro sub_font              /* After InitFonts: nothing was popped. */
4:
    lea 4(%sp),%a0
    move.l %a0,4(%a4)
    move.l (%a0),12(%a4)
    move.w ResErr,16(%a4)
    movea.l SysMapHndl,%a0
    move.l %a0,26(%a4)
    move.l %a0,%d0
    beq.s 2f
    movea.l (%a0),%a0
    move.l RecHandle(%a0),22(%a4)
    move.l RecHandle(%a0),%d0
    beq.s 2f
    movea.l %d0,%a0
    move.l (%a0),18(%a4)         /* The master pointer behind the record's handle. */
2:  rts
    .endm

    .macro request type,id,slot
    move.l #0x5a5a1234,-(%sp)    /* Space for the Pascal Handle result. */
    move.l #\type,-(%sp)
    move.w #\id,-(%sp)
    move.l %sp,\slot
    .word 0xa9a0
    lea \slot,%a4
    bsr.w 3f
    .endm

    .macro sentinels
    move.l #0x13572468,%d0
    move.l #0x2468ace0,%d1
    movea.l #0x00009a00,%a0
    movea.l #0x00009b00,%a1
    .endm

    .macro fonts slot,regs       /* PROCEDURE InitFonts by its trap word. */
    sentinels
    move.l %sp,\slot
    .word 0xa8fe
    movem.l %d0-%d1/%a0-%a1,\regs
    lea \slot,%a4
    bsr.w 4f
    .endm

    .macro fontsj slot,regs      /* The same procedure through a saved entry address in A3. */
    sentinels
    move.l %sp,\slot
    jsr (%a3)
    movem.l %d0-%d1/%a0-%a1,\regs
    lea \slot,%a4
    bsr.w 4f
    .endm

    .macro copy src              /* BlockMove the payload out through a handle stored at src. */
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

    .macro subs
    sub_get
    sub_font
    .endm

    .section .present,"ax"
    prepare 1
    request T_NONE,0,0x9100      /* No such type: ResErr becomes -192, which InitFonts must not clear. */
    fonts 0x9120,0x91b0
    fonts 0x9140,0x91c0          /* The font is already resident: nothing changes. */
    request T_FONT,12,0x9160     /* GetResource now returns the very handle InitFonts loaded. */
    copy 0x9168
    finish
    subs

    .section .absent,"ax"
    prepare 1
    request T_NONE,0,0x9100
    fonts 0x9120,0x91b0          /* The map has no 'FONT' 12. */
    finish
    subs

    .section .nomem,"ax"
    prepare 1
    request T_NONE,0,0x9100
    move.l #0x10100,ApplLimit    /* Only $80 bytes remain in the application zone. */
    fonts 0x9120,0x91b0
    finish
    subs

    .section .corrupt,"ax"
    prepare 1
    movea.l SysMapHndl,%a0
    movea.l (%a0),%a0
    move.l #0x00010001,RecHandle(%a0)   /* An odd handle outside the heap in the resident map. */
    request T_NONE,0,0x9100
    fonts 0x9120,0x91b0
    finish
    subs

    .section .before_init,"ax"
    prepare 0                    /* InitResources never ran: there is no resource map. */
    fonts 0x9100,0x91a0
    finish
    subs

    .section .stub,"ax"          /* A RAM routine owns the trap: nothing is loaded. */
    prepare 1
    move.l #0x0fe,%d0
    .word 0xa146                 /* GetTrapAddress */
    movea.l %a0,%a3
    lea .Lstub(%pc),%a0
    move.l #0x0fe,%d0
    .word 0xa047                 /* SetTrapAddress */
    request T_NONE,0,0x9100
    fonts 0x9120,0x91b0
    finish
    subs
.Lstub:
    rts

    .section .patched,"ax"
    prepare 1
    move.l #0x0fe,%d0
    .word 0xa146                 /* GetTrapAddress */
    movea.l %a0,%a3
    lea .Lpatch(%pc),%a0
    move.l #0x0fe,%d0
    .word 0xa047                 /* SetTrapAddress */
    request T_NONE,0,0x9100
    fonts 0x9120,0x91b0          /* The RAM routine owns this call: no font is loaded. */
    fontsj 0x9140,0x91c0         /* The saved native entry is still callable directly. */
    copy 0x9156
    finish
    subs
.Lpatch:
    rts
