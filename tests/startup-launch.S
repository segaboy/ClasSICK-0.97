/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
/* Original boot-block callers and an original application for Launch (A9F2, SPEC-0169) on an authored MFS disk. The
 * callers mount the volume, run InitResources and InitApplZone and then launch the file named in their own bytes with
 * a launch parameter block on the stack: the name pointer, then the parameter word. The guard byte at 0x91f0 is 0x5a
 * until the application's last instruction sets it to 0xac. The application is separate position-independent code
 * (it runs wherever Launch loads segment 1), writes only to the transcript at 0x9100 and never reads its own code. */
    .macro start
    movea.l #0x9800,%a0
    move.w #1,0x16(%a0)
    .word 0xa00f                /* MountVol */
    movea.l #0x800a,%a0         /* the counted System file name in the boot block, into live SysResName */
    movea.l #0x0ad8,%a1
    moveq #0,%d0
    move.b (%a0),%d0
    addq.w #1,%d0
    .word 0xa02e                /* BlockMove */
    move.w #0x6bb6,-(%sp)       /* the function result */
    .word 0xa995                /* InitResources */
    addq.l #2,%sp
    .word 0xa02c                /* InitApplZone */
    move.b #0x5a,0x91f0
    .endm

    .macro launch name,param
    move.w #\param,-(%sp)
    pea \name(%pc)
    movea.l %sp,%a0
    .word 0xa9f2                /* Launch */
    move.b #0xee,0x91f1         /* only reached if Launch returned */
9:  bra.s 9b
    .endm

    .section .launch,"ax"
    start
    launch .Lfinder,0
.Lfinder: .byte 6
    .ascii "Finder"

    .section .nofile,"ax"
    start
    launch .Lnope,0
.Lnope: .byte 4
    .ascii "Nope"

    .section .param,"ax"
    start
    launch .Lpfinder,1
.Lpfinder: .byte 6
    .ascii "Finder"

/* The application. Its first routine is at offset 0 after the segment header and the second at 0x200 (jump table
 * rows 0 and 1 of segment 1). Registers must all be zero at entry except A5 and A7; the transcript records them and
 * the low-memory words Launch publishes, the resident map and the handles it holds, the first rows of the jump
 * table, a call through row 1, and FlushEvents with D0 = 0x1234ff7f. */
    .section .app,"ax"
    movem.l %d0-%d7/%a0-%a4/%a6,0x9100
    move.w %sr,0x9148
    move.l %a5,0x9140
    move.l %sp,0x9144
    move.l 0x130,0x914a
    move.w 0x900,0x914e
    move.l 0x904,0x9150
    move.l 0x908,0x9154
    move.w 0x934,0x9158
    move.l 0xa50,0x915a
    move.w 0xa5a,0x915e
    move.l 0xa54,0x9160
    movea.l 0xa50,%a0
    movea.l (%a0),%a0
    move.l %a0,0x9164
    move.l 16(%a0),0x9168
    move.w 20(%a0),0x916c
    move.w 0xa60,0x9170
    move.l 66(%a0),0x9174
    movea.l 66(%a0),%a1
    move.l (%a1),0x9178
    movea.l (%a1),%a1
    move.l (%a1),0x9188
    move.l 4(%a1),0x918c
    movea.l 78(%a0),%a1
    move.l %a1,0x917c
    movea.l (%a1),%a1
    move.l (%a1),0x9180
    move.l 4(%a1),0x9184
    lea 32(%a5),%a1
    lea 0x9190,%a2
    moveq #3,%d1
1:  move.l (%a1)+,(%a2)+
    dbra %d1,1b
    lea 0x910,%a1
    lea 0x91b0,%a2
    moveq #7,%d1
2:  move.l (%a1)+,(%a2)+
    dbra %d1,2b
    jsr 42(%a5)                 /* A5 + 32 + 8 * 1 + 2: the loaded entry of row 1 */
    move.l #0x1234ff7f,%d0
    .word 0xa032                /* FlushEvents */
    move.l %d0,0x91a4
    move.b #0xac,0x91f0
3:  bra.s 3b
    .org 0x200
    move.l #0x5eed5eed,0x91a0
    rts
    .long 0x454e4441

/* A second application for _LoadSeg (SPEC-0171). Segment 1 (this code, jump table row 0) loads every data and address
 * register but A5 and A7 with a distinct value, records SR and the stack pointer, and calls row 1, an unloaded entry
 * of segment 2. Segment 2 (.seg2) records the registers, SR, the stack pointer and its return address as it sees them,
 * and returns; segment 1 records the registers and the stack pointer again, calls row 2 (also segment 2's, so already
 * loaded and not trapping) and sets the caller's guard byte. With ABSENT defined the first call goes to row 3 instead,
 * an entry for a segment the file does not hold, which _LoadSeg must refuse without changing anything. The code is
 * position independent and never reads its own bytes. */
    .macro registers
    move.l #0xd0d0d0d0,%d0
    move.l #0xd1d1d1d1,%d1
    move.l #0xd2d2d2d2,%d2
    move.l #0xd3d3d3d3,%d3
    move.l #0xd4d4d4d4,%d4
    move.l #0xd5d5d5d5,%d5
    move.l #0xd6d6d6d6,%d6
    move.l #0xd7d7d7d7,%d7
    movea.l #0xa0a0a0a0,%a0
    movea.l #0xa1a1a1a1,%a1
    movea.l #0xa2a2a2a2,%a2
    movea.l #0xa3a3a3a3,%a3
    movea.l #0xa4a4a4a4,%a4
    movea.l #0xa6a6a6a6,%a6
    .endm
    .section .app2,"ax"
    pea 1f(%pc)
    move.l (%sp)+,0x92a8        /* the address the first call must return to */
    move.l %sp,0x9290
    move.l %a5,0x92a4
    registers
    move.w %sr,0x92a2
#ifdef ABSENT
    jsr 58(%a5)                 /* A5 + 32 + 8 * 3 + 2 */
#else
    jsr 42(%a5)                 /* A5 + 32 + 8 * 1 + 2 */
#endif
1:  movem.l %d0-%d7/%a0-%a4/%a6,0x9250
    move.l %sp,0x9288
    jsr 50(%a5)                 /* A5 + 32 + 8 * 2 + 2: converted by the same load, no trap */
    move.b #0xac,0x91f0
2:  bra.s 2b
    .long 0x454e4432

/* A third application for InitGraf and the second InitFonts (SPEC-0172). With every register but A5 and A7 set to a
 * distinct value, it calls InitGraf with a pointer to thePort at A5 - 4 (A5 - 2 when BADGRAF is defined, which the
 * service must refuse), then InitFonts (the application's map has no font, so the System map's font is loaded), and
 * records the registers, the stack pointer and the handle in the System map's font record. */
    .section .app3,"ax"
    move.l %sp,0x9290
    move.l %a5,0x92a4
    registers
    move.w %sr,0x92a2
#ifdef BADGRAF
    pea -2(%a5)
#else
    pea -4(%a5)
#endif
    .word 0xa86e                /* InitGraf */
    .word 0xa8fe                /* InitFonts */
    movem.l %d0-%d7/%a0-%a4/%a6,0x9250
    move.l %sp,0x9288
    movea.l 0xa54,%a0           /* SysMapHndl, then the master pointer: the map's data */
    movea.l (%a0),%a0
    move.l 46(%a0),0x9294       /* the handle in the font record (record at 38, handle at +8) */
    move.b #0xac,0x91f0
3:  bra.s 3b
    .long 0x454e4434

    /* The fourth application (SPEC-0174): InitGraf, InitFonts and InitWindows, then copies of what InitWindows made.
     * NOGRAF skips the first two calls (InitWindows must be refused); TWICE calls InitWindows again (refused); A5BAD points CurrentA5 outside the world (refused). */
    .macro copy_bytes count
    move.w #\count-1,%d0
1:  move.b (%a0)+,(%a1)+
    dbra %d0,1b
    .endm
    .section .app4,"ax"
    move.l %sp,0x9290
    move.l %a5,0x92a4
    registers
    move.w %sr,0x92a2
#ifndef NOGRAF
    pea -4(%a5)
    .word 0xa86e                /* InitGraf */
    .word 0xa8fe                /* InitFonts */
#endif
#ifdef A5BAD
    lea -4(%a5),%a0             /* a forged QuickDraw pointer where CurrentA5 will point: inside the screen, past the world */
    move.l %a0,0x1a702
    move.l #0x1a702,0x904       /* CurrentA5 outside the application's world: InitWindows must refuse */
#endif
    movem.l %d0-%d7/%a0-%a4/%a6,0x9250   /* registers before InitWindows (from the first two calls) */
    movea.l #0x9d6,%a0          /* the Window Manager's globals before InitWindows */
    movea.l #0x9400,%a1
    copy_bytes 154
    move.w 0xbaa,0x94a0
    registers                   /* the copies used some: load the known values again */
    .word 0xa912                /* InitWindows */
#ifdef TWICE
    .word 0xa912
#endif
    movem.l %d0-%d7/%a0-%a4/%a6,0x9600   /* registers after InitWindows */
    move.l %sp,0x9288
    movea.l #0x9d6,%a0          /* ... and after */
    movea.l #0x9500,%a1
    copy_bytes 154
    move.w 0xbaa,0x95a0
    movea.l 0x9de,%a0           /* WMgrPort: record it and copy the port */
    move.l %a0,0x92a8
    movea.l #0x9300,%a1
    movea.l 24(%a0),%a2         /* visRgn handle */
    movea.l 28(%a0),%a3         /* clipRgn handle */
    copy_bytes 108
    movea.l %a2,%a0
    copy_bytes 14
    movea.l %a3,%a0
    copy_bytes 14
    movea.l 0x9ee,%a0           /* GrayRgn handle */
    copy_bytes 14
    moveq #16,%d0               /* the next system-zone block shows where the allocator cursor stands */
    .word 0xa51e                /* NewPtr, SYS */
    move.l %a0,0x92ac
    move.b #0xac,0x91f0
3:  bra.s 3b
    .long 0x454e4435

    /* The fifth application (SPEC-0175, SPEC-0176): MoreMasters. It records where NewPtr lands before and after two calls (FULL: after
       one call that must fail because the zone was filled first), the result in D0, the flags and the registers. */
    .section .app5,"ax"
    move.l %sp,0x9290
    move.l %a5,0x92a4
    movea.l #0xa000,%a0        /* SPEC-0176: the application zone's record and the system zone's, before anything changes them */
    movea.l #0x9780,%a1
    copy_bytes 54
    movea.l #0x4000,%a0
    movea.l #0x97c0,%a1
    copy_bytes 54
#ifdef COUNT
    move.w #0x110,0xa014       /* moreMast of the application zone: a program may change it (a count above 255 reads both bytes) */
#endif
#ifdef SYSZONE
    move.l #0x4000,0x118        /* TheZone: the system zone, for both NewPtr calls and both MoreMasters calls */
#endif
#ifdef FULL
    .word 0xa04c                /* CompactMem: D0 = the most the current zone can still give */
    move.l %d0,0x9714
    subi.l #100,%d0
    .word 0xa11e                /* NewPtr: leaves 100 bytes, fewer than a block of master pointers */
#else
    moveq #16,%d0
    .word 0xa11e                /* NewPtr */
#endif
    move.l %a0,0x9718           /* the block just allocated */
    registers
#ifdef BADZONE
    move.l #0x600000,0x118      /* TheZone names no startup zone, and its address maps no RAM: the call must be refused unread */
#endif
    move.w #0x2710,%sr          /* X set */
    .word 0xa036                /* MoreMasters */
#if !defined(FULL) && !defined(BADZONE)
    .word 0xa036
#endif
    move.w %sr,0x9700
    movem.l %d0-%d7/%a0-%a4/%a6,0x9720
    move.l %sp,0x9288
    move.w 0x220,0x9702         /* MemErr */
#ifdef FULL
    moveq #80,%d0
#else
    moveq #16,%d0
#endif
    .word 0xa11e                /* NewPtr: where the cursor stands now */
    move.l %a0,0x971c
    move.b #0xac,0x91f0
3:  bra.s 3b
    .long 0x454e4436

    /* The sixth application (SPEC-0178): the Scrap Manager. It copies the scrap record at $960 as the startup profile
       left it, takes the first system-zone block, then calls InfoScrap (ZEROFIRST: ZeroScrap) on the uninitialized
       scrap, puts data in the scrap and calls ZeroScrap, calls InfoScrap and, with every register set, calls ZeroScrap
       again, copying the record after each call. DISK and DISKINFO set ScrapState to zero (on disk) first, and SYSFULL fills
       the system zone first, so the first call must be refused. */
    .section .app6,"ax"
    move.l %sp,0x9290
    move.l %a5,0x92a4
    movea.l #0x960,%a0
    movea.l #0x9780,%a1
    copy_bytes 16
#if defined(DISK) || defined(DISKINFO)
    clr.w 0x96a                 /* ScrapState zero: the scrap is on disk */
#endif
    moveq #2,%d0
    .word 0xa51e                /* NewPtr, system zone: the first block after the scrap's own */
    move.l %a0,0x9714
#ifdef SYSFULL
    .word 0xa44c                /* CompactMem, system zone: D0 = the most it can still give */
    subq.l #2,%d0
    .word 0xa51e                /* NewPtr, system zone: leaves two bytes, fewer than the scrap's handle needs */
#endif
    move.l #0x5a5a1234,-(%sp)   /* the result slot */
#if defined(ZEROFIRST) || defined(DISK)
    .word 0xa9fc                /* ZeroScrap */
#else
    .word 0xa9f9                /* InfoScrap */
#endif
    move.l (%sp)+,0x9704
    movea.l #0x960,%a0
    movea.l #0x9790,%a1
    copy_bytes 16
    move.l #0x1234,0x960        /* the program puts data in the scrap */
    move.l #0x5a5a5678,-(%sp)
    .word 0xa9fc                /* ZeroScrap: empties the scrap and changes ScrapCount */
    move.l (%sp)+,0x9708
    movea.l #0x960,%a0
    movea.l #0x97a0,%a1
    copy_bytes 16
    move.l #0x5a5a9abc,-(%sp)
    .word 0xa9f9                /* InfoScrap: changes nothing */
    move.l (%sp)+,0x970c
    movea.l #0x960,%a0
    movea.l #0x97b0,%a1
    copy_bytes 16
    registers
    move.w #0x2710,%sr          /* X set */
    move.l #0x5a5adef0,-(%sp)
    .word 0xa9fc                /* ZeroScrap again, with every register set */
    move.w %sr,0x9700
    movem.l %d0-%d7/%a0-%a4/%a6,0x9720
    move.l %sp,0x9288
    move.l (%sp)+,0x9710
    move.w 0x220,0x9702         /* MemErr */
    movea.l #0x960,%a0
    movea.l #0x97c0,%a1
    copy_bytes 16
    movea.l 0x964,%a0
    move.l (%a0),0x971c         /* the scrap handle's master pointer */
    moveq #2,%d0
    .word 0xa51e                /* NewPtr, system zone: what the scrap cost */
    move.l %a0,0x9718
    move.b #0xac,0x91f0
3:  bra.s 3b
    .long 0x454e4437

    /* The seventh application (SPEC-0177): _GetResource searches the application's own resource map first and falls
       through to the System map. Each call records the handle, ResErr, the master pointer and the first twelve payload
       bytes in a 32-byte row at $9900: an application-only resource, one the application shares with the System file
       (the application's wins), a System-only one, an application resource with the sysHeap attribute, the first
       again (the same handle), an absent one and the application's preloaded ICON. */
    .macro getres n,type,id
    move.l #0x5a5a1234,-(%sp)
    move.l #\type,-(%sp)
    move.w #\id,-(%sp)
    .word 0xa9a0
    move.l (%sp)+,%a0
    movea.l #0x9900+32*\n,%a1
    move.l %a0,(%a1)
    move.w 0xa60,4(%a1)
    move.l %a0,%d0
    beq.s 2f
    movea.l (%a0),%a2
    move.l %a2,8(%a1)
    move.l (%a2),12(%a1)
    move.l 4(%a2),16(%a1)
    move.l 8(%a2),20(%a1)
2:
    .endm
    .section .app7,"ax"
    move.l %sp,0x9290
    move.l %a5,0x92a4
    getres 0,0x43484150,7       /* CHAP 7 */
    getres 1,0x464f4e54,12      /* FONT 12 */
    getres 2,0x53595352,3       /* SYSR 3 */
    getres 3,0x43484153,9       /* CHAS 9 */
    getres 4,0x43484150,7       /* CHAP 7 again */
    getres 5,0x4e4f4e45,1       /* NONE 1 */
    getres 6,0x49434f4e,128     /* ICON 128 */
    move.l %sp,0x9288
    move.b #0xac,0x91f0
3:  bra.s 3b
    .long 0x454e4438

    /* The eighth application (SPEC-0180): _SetApplLimit. It records ApplLimit and CurStackBase, the allocator's cursor, then
       asks for a limit 4 KB below ApplLimit (ODD: one byte more, an odd limit; LOW: a limit below the cursor, both of which the
       profile refuses). The call's flags, registers, ApplLimit and MemErr go to $9700 and up. A NewPtr that exactly fills the
       zone under the old limit fails under the lowered one; a request far above the stack clamps to CurStackBase - 8 KB, and the
       same NewPtr then succeeds again. */
    .section .app8,"ax"
    move.l %sp,0x9290
    move.l %a5,0x92a4
    move.l 0x130,0x9714         /* ApplLimit before */
    move.l 0x908,0x9710         /* CurStackBase */
    moveq #2,%d0
    .word 0xa11e                /* NewPtr: the allocator's cursor */
    move.l %a0,0x9718
    registers
    movea.l 0x9714,%a0
    suba.l #0x1000,%a0
#ifdef ODD
    addq.l #1,%a0
#endif
#ifdef LOW
    movea.l #0xa000,%a0
#endif
    move.l %a0,0x971c           /* the limit asked for */
    move.w #0x2710,%sr          /* X set */
    .word 0xa02d                /* SetApplLimit */
    move.w %sr,0x9700
    movem.l %d0-%d7/%a0-%a4/%a6,0x9720
    move.w 0x220,0x9702
    move.l 0x130,0x9704         /* ApplLimit after */
    move.l 0x9714,%d0
    sub.l 0x9718,%d0
    subq.l #2,%d0               /* what the old limit left after the two-byte block */
    move.l %d0,0x9758
    .word 0xa11e                /* NewPtr of exactly that: too much for the lowered limit */
    move.l %a0,0x9708
    move.w 0x220,0x975c
    movea.l #0x100000,%a0       /* far above the stack: clamped */
    .word 0xa02d
    move.l 0x130,0x970c
    move.l 0x9758,%d0
    .word 0xa11e                /* the same NewPtr now fits */
    move.l %a0,0x9760
    move.w 0x220,0x9764
    move.l %sp,0x9288
    move.b #0xac,0x91f0
3:  bra.s 3b
    .long 0x454e4439

    /* The ninth application (SPEC-0185): _GetCursor. Each call records the handle, ResErr, the master pointer and the first
       twelve payload bytes in a 32-byte row at $9900: a cursor only the application holds, one only the System file holds, the
       first again (the same handle), an application cursor with the sysHeap attribute and an absent one. */
    .macro getcurs n,id
    move.l #0x5a5a1234,-(%sp)
    move.w #\id,-(%sp)
    .word 0xa9b9
    move.l (%sp)+,%a0
    movea.l #0x9900+32*\n,%a1
    move.l %a0,(%a1)
    move.w 0xa60,4(%a1)
    move.l %a0,%d0
    beq.s 2f
    movea.l (%a0),%a2
    move.l %a2,8(%a1)
    move.l (%a2),12(%a1)
    move.l 4(%a2),16(%a1)
    move.l 8(%a2),20(%a1)
2:
    .endm
    .section .app9,"ax"
    move.l %sp,0x9290
    move.l %a5,0x92a4
    getcurs 0,4                 /* application only */
    getcurs 1,5                 /* System file only */
    getcurs 2,4                 /* again */
    getcurs 3,6                 /* application, sysHeap */
    getcurs 4,9                 /* absent */
    move.l %sp,0x9288
    move.b #0xac,0x91f0
3:  bra.s 3b
    .long 0x454e4442

    /* The tenth application (SPEC-0188 to SPEC-0192): the port services, regions, the text setters and GetWMgrPort after InitGraf.
       Variants the profile must refuse: NOGRAF (OpenPort before InitGraf), ODD (a port record at an odd address), NOPORT (TextFont
       with thePort NIL), BADRGN (RectRgn of NIL), NOWM (GetWMgrPort before InitWindows). Transcript at $9700 (512 bytes); the port
       record is at $9C00 and a rectangle at $9C80. */
    .section .app10,"ax"
    move.l %sp,0x9290
    move.l %a5,0x92a4
#ifndef NOGRAF
    pea -4(%a5)
    .word 0xa86e                /* InitGraf */
#endif
    moveq #2,%d0
    .word 0xa11e                /* NewPtr: the allocator's cursor */
    move.l %a0,0x971c
#ifndef NOGRAF
    movea.l (%a5),%a2
    move.l (%a2),0x9704         /* thePort after InitGraf */
#endif
#ifdef NOPORT
    move.w #3,-(%sp)
    .word 0xa887                /* TextFont with no current port */
#endif
    registers
#ifdef ODD
    pea 0x9c01
#else
    pea 0x9c00
#endif
    move.w #0x2710,%sr          /* X set */
    .word 0xa86f                /* OpenPort */
    move.w %sr,0x9700
    movem.l %d0-%d7/%a0-%a4/%a6,0x9720
    movea.l (%a5),%a2
    move.l (%a2),0x9708         /* thePort after OpenPort */
    pea 0x970c
    .word 0xa874                /* GetPort */
    movea.l #0x9c00,%a0
    movea.l #0x9760,%a1
    copy_bytes 108              /* the port record */
    movea.l 0x9c18,%a0
    movea.l #0x97cc,%a1
    copy_bytes 14               /* visRgn's handle block */
    movea.l 0x9c1c,%a0
    copy_bytes 14               /* clipRgn's (the destination continues) */
    clr.l -(%sp)
    .word 0xa8d8                /* NewRgn */
    move.l (%sp)+,0x9758
    movea.l 0x9758,%a0
    movea.l #0x97e8,%a1
    copy_bytes 14
    move.w #10,0x9c80
    move.w #20,0x9c82
    move.w #30,0x9c84
    move.w #40,0x9c86           /* top 10, left 20, bottom 30, right 40 */
#ifdef BADRGN
    clr.l -(%sp)
#else
    move.l 0x9758,-(%sp)
#endif
    pea 0x9c80
    .word 0xa8df                /* RectRgn */
    movea.l 0x9758,%a0
    movea.l (%a0),%a0
    movea.l #0x9800,%a1
    copy_bytes 10
    move.l 0x9758,-(%sp)
    move.w #100,-(%sp)          /* left */
    move.w #50,-(%sp)           /* top */
    move.w #300,-(%sp)          /* right */
    move.w #200,-(%sp)          /* bottom */
    .word 0xa8de                /* SetRectRgn */
    movea.l 0x9758,%a0
    movea.l (%a0),%a0
    copy_bytes 10
    move.l 0x9758,-(%sp)
    move.w #5,-(%sp)
    move.w #6,-(%sp)
    move.w #5,-(%sp)            /* right at left: empty */
    move.w #9,-(%sp)
    .word 0xa8de
    movea.l 0x9758,%a0
    movea.l (%a0),%a0
    copy_bytes 10
    registers
    move.w #3,-(%sp)
    move.w #0x2710,%sr
    .word 0xa887                /* TextFont */
    move.w #0x0300,-(%sp)
    .word 0xa888                /* TextFace: bold and italic, in the high byte */
    move.w #2,-(%sp)
    .word 0xa889                /* TextMode */
    move.w #12,-(%sp)
    .word 0xa88a                /* TextSize */
    move.w %sr,0x9858
    movem.l %d0-%d7/%a0-%a4/%a6,0x9820
    movea.l #0x9c00,%a0
    movea.l #0x9860,%a1
    copy_bytes 108
#ifndef NOWM
    .word 0xa912                /* InitWindows */
#endif
    move.l 0x9de,0x9714
    pea 0x9718
    .word 0xa910                /* GetWMgrPort */
    move.l 0x9de,-(%sp)
    .word 0xa873                /* SetPort(WMgrPort) */
    pea 0x9710
    .word 0xa874                /* GetPort */
    move.l %sp,0x9288
    move.b #0xac,0x91f0
3:  bra.s 3b
    .long 0x454e4443

    /* SPEC-0193. Snapshot the whole GrafPort before the first call. On a refusal
       the host can still check the live result slot, ResErr and port. */
    .section .app11,"ax"
    pea -4(%a5)
    .word 0xa86e                /* InitGraf */
    pea 0x9c00
    .word 0xa86f                /* OpenPort */
#ifdef APPLICATION_FONT
    move.w #1,-(%sp)
#else
    move.w #3,-(%sp)
#endif
    .word 0xa887                /* TextFont */
#ifdef DEFAULT_SIZE
    clr.w -(%sp)
#elif defined(ABSENT_SIZE)
    move.w #13,-(%sp)
#else
    move.w #12,-(%sp)
#endif
    .word 0xa88a                /* TextSize */
#ifdef STYLED
    move.w #0x0100,-(%sp)
    .word 0xa888                /* TextFace */
#endif
#ifdef SPACED
    move.l #0x00010000,0x9c4c   /* spExtra */
#endif
    movea.l #0x9c00,%a0
    movea.l #0x9720,%a1
    copy_bytes 108
    move.w #0x7d13,0xa60
    move.l %sp,0x9700
    .macro width_sample code, dest
    move.w #0x6bb6,-(%sp)
    move.w #\code,-(%sp)
    .word 0xa88d                /* CharWidth */
    move.w (%sp)+,\dest
    .endm
    width_sample 0x20,0x9704
    width_sample 0x21,0x9706
    width_sample 0x7f,0x9708
    move.l %sp,0x970a
    move.b #0xac,0x91f0
3:  bra.s 3b
    .long 0x454e4444

    /* SPEC-0194. Supply our own rectangles and keep a pre-call port snapshot.
       Copy the two master pointers and the entire empty record on return. */
    .section .app12,"ax"
    pea -4(%a5)
    .word 0xa86e                /* InitGraf */
    .word 0xa9cc                /* TEInit */
    pea 0x9c00
    .word 0xa86f                /* OpenPort */
    move.w #3,-(%sp)
    .word 0xa887                /* TextFont */
    move.w #2,-(%sp)
    .word 0xa889                /* TextMode */
    move.w #12,-(%sp)
    .word 0xa88a                /* TextSize */
    move.l #0xfffc0005,0x9d00
    move.l #0x00400080,0x9d04
    move.l #0x0008000a,0x9d08
    move.l #0x00200070,0x9d0c
#ifdef TE_FULL
    /* Cache the font and leave space for only the first handle. */
    width_sample 0x20,0x9718
    moveq #2,%d0
    .word 0xa11e                /* NewPtr */
    addq.l #2,%a0
    move.l %a0,0x9714
    move.l #0x51e17a11,(%a0)
    lea 102(%a0),%a0
    move.l %a0,0x130
#endif
    movea.l #0x9c00,%a0
    movea.l #0x9720,%a1
    copy_bytes 108
    move.w #0x7d13,0xa60
    move.l %sp,0x9700
    move.l #0x6bb60ee0,-(%sp)
    pea 0x9d00
#ifdef TE_SAME
    pea 0x9d00
#elif defined(TE_ODD)
    pea 0x9d09
#else
    pea 0x9d08
#endif
    .word 0xa9d2                /* TENew */
    movea.l (%sp)+,%a0
    move.l %sp,0x9704
    move.l %a0,0x9708
    movea.l (%a0),%a0
    move.l %a0,0x970c
    movea.l 62(%a0),%a1
    move.l (%a1),0x9710
    movea.l #0x9790,%a1
    copy_bytes 98
    move.b #0xac,0x91f0
3:  bra.s 3b
    .long 0x454e4445

    /* SPEC-0195. Mark the whole bar, plus a separate byte below its lower
       edge. Only the former may be repainted. Poison the next free block. */
    .section .app13,"ax"
    pea -4(%a5)
    .word 0xa86e                /* InitGraf */
#ifndef MENU_NOFONTS
    .word 0xa8fe                /* InitFonts */
#endif
#ifndef MENU_NOWM
    .word 0xa912                /* InitWindows */
#endif
    moveq #2,%d0
    .word 0xa11e                /* NewPtr */
    addq.l #2,%a0
    move.l %a0,0x9704
    moveq #3,%d0
1:  move.l #0xa56af00d,(%a0)+
    dbra %d0,1b
#ifdef MENU_FULL
    subq.l #2,%a0
    move.l %a0,0x130
#endif
    move.l #0x7db61c66,0xa1c
    movea.l 0x824,%a0
    move.w #319,%d0
1:  move.l #0xff00ff00,(%a0)+
    dbra %d0,1b
    move.b #0x3c,(%a0)
    move.l %sp,0x9700
    move.l 0x118,0x9708
#ifdef MENU_SYSTEM
    move.l #0x4000,0x118
#endif
    movea.l (%a5),%a0
    move.l (%a0),0x970c
    registers
    movem.l %d0-%d7/%a0-%a4/%a6,0x9720
    .word 0xa930                /* InitMenus */
    movem.l %d0-%d7/%a0-%a4/%a6,0x9760
    move.l %sp,0x9710
    move.l 0x118,0x9714
    movea.l (%a5),%a0
    move.l (%a0),0x9718
#ifdef MENU_TWICE
    .word 0xa930
#endif
    move.l 0x9708,0x118
    moveq #2,%d0
    .word 0xa11e                /* NewPtr after the menu list */
    move.l %a0,0x971c
    move.b #0xac,0x91f0
3:  bra.s 3b
    .long 0x454e4446

    /* SPEC-0196. Original menu resource and size callback, no drawing. */
    .section .app14,"ax"
    pea -4(%a5)
    .word 0xa86e
    .word 0xa8fe
    .word 0xa912
#ifndef GETMENU_EARLY
    .word 0xa930
#endif
    move.l %sp,0x9700
    move.l 0xa1c,0x9704
    move.w #0x7d13,0xa60
    move.l #0x6bb60ee0,-(%sp)
    move.w #37,-(%sp)
    .word 0xa9bf
    move.l (%sp)+,0x9708
    move.l %sp,0x970c
    tst.l 0x9708
    beq.w 2f
    movea.l 0x9708,%a0
    movea.l (%a0),%a0
    move.l %a0,0x9710
    movea.l #0x9720,%a1
    copy_bytes 32
    movea.l 0x9710,%a0
    clr.l 2(%a0)             /* require the size procedure to refill both fields */
    movea.l 6(%a0),%a1
    movea.l (%a1),%a1
    move.l %a1,0x9714
#ifdef GETMENU_DRAW
    clr.w -(%sp)
#else
    move.w #2,-(%sp)
#endif
    move.l 0x9708,-(%sp)
    pea 0x9d00
    clr.l -(%sp)
    pea 0x9d08
    jsr (%a1)
    move.l %sp,0x9718
    movea.l 0x9710,%a0
    movea.l #0x9740,%a1
    copy_bytes 32
    clr.l -(%sp)
    move.l #0x4d454e55,-(%sp)
    move.w #37,-(%sp)
    .word 0xa9a0             /* the resource map must own the returned handle */
    move.l (%sp)+,0x971c
#ifdef MENU_DETACH
    move.l 0x9708,-(%sp)
    .word 0xa992
    move.w 0xa60,0x9760
    move.l 0x9708,-(%sp)
    .word 0xa992
    move.w 0xa60,0x9762
    clr.l -(%sp)
    move.l #0x4d454e55,-(%sp)
    move.w #37,-(%sp)
    .word 0xa9a0
    move.l (%sp)+,0x9764
    move.l %sp,0x9768
    movea.l 0x9708,%a0
    move.l (%a0),0x976c
    movea.l (%a0),%a0
    movea.l #0x9770,%a1
    copy_bytes 32
    movea.l 0x9764,%a0
    movea.l (%a0),%a0
    movea.l #0x9790,%a1
    copy_bytes 32
#endif
2:  move.b #0xac,0x91f0
3:  bra.s 3b
    .long 0x454e4447

    /* SPEC-0198. Three independently authored pull-down menus. */
    .section .app15,"ax"
    pea -4(%a5)
    .word 0xa86e
    .word 0xa8fe
    .word 0xa912
    .word 0xa930
    move.l %sp,0x9700
    move.l 0xa1c,0x9704
    movea.l 0xa1c,%a0
    move.l (%a0),0x9708
    .macro fetch_menu number,dest
    clr.l -(%sp)
    move.w #\number,-(%sp)
    .word 0xa9bf
    move.l (%sp)+,\dest
    move.l \dest,-(%sp)
    .word 0xa992
    .endm
    .macro insert_menu cell,where
    move.w #0x7d13,0xa60
    move.l \cell,-(%sp)
    move.w #\where,-(%sp)
    .word 0xa935
    .endm
    fetch_menu 37,0x970c
#ifdef INS_FULL
    moveq #2,%d0
    .word 0xa11e
    addq.l #2,%a0
    move.l %a0,0x130
#endif
#ifdef INS_SUBMENU
    insert_menu 0x970c,-1
#elif defined(INS_BAD)
    move.l #0x9d00,0x9710
    insert_menu 0x9710,0
#else
    insert_menu 0x970c,0
#endif
    move.w 0xa60,0x9720
    fetch_menu 38,0x9710
    insert_menu 0x9710,0
    move.w 0xa60,0x9722
    fetch_menu 39,0x9714
#ifdef INS_MISSING
    insert_menu 0x9714,99
#else
    insert_menu 0x9714,52
#endif
    move.w 0xa60,0x9724
    insert_menu 0x970c,0         /* duplicate handle, no effect */
    move.l %sp,0x9718
    movea.l 0xa1c,%a0
    move.l (%a0),0x971c
    movea.l (%a0),%a0
    movea.l #0x9740,%a1
    copy_bytes 30
    move.b #0xac,0x91f0
3:  bra.s 3b
    .long 0x454e4448

    .section .seg2,"ax"
    move.w %sr,0x92a0
    movem.l %d0-%d7/%a0-%a4/%a6,0x9200
    move.l %sp,0x9238
    move.l (%sp),0x923c
    move.l #0x5ec0d002,0x9240
    rts
    .org 0x40
    move.l #0x5ec0d003,0x928c
    rts
    .long 0x454e4433
    .section .note.GNU-stack,"",@progbits
