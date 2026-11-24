/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Synthetic firmware for qualification of the independently loaded caller. */
    .text
    .global cs_mac_enter_boot_image
cs_mac_enter_boot_image:
    move.l #0x7800,%sp
    move.w #0x2700,%sr
#if CS_REFERENCE_FIXTURE == 0
    clr.l 0x810
#else
    move.l #.Lfixture,0x810
#endif
    jmp 0x8002
.Lfixture:
#if CS_REFERENCE_FIXTURE == 1
    move.l #0x01560200,%d0
    moveq #64,%d1
#elif CS_REFERENCE_FIXTURE == 2
    move.l #512,%d2
    clr.l (%a0)
    move.l #0x01560200,4(%a0)
    clr.b 15(%a1)
    move.l #0x02000156,4(%sp)
#elif CS_REFERENCE_FIXTURE == 3
    move.l #0x1a700,(%a2)
    move.w #64,4(%a2)
    clr.l 6(%a2)
    move.l #0x01560200,10(%a2)
    move.l (%sp),4(%sp)
    addq.l #4,%sp
#elif CS_REFERENCE_FIXTURE != 0
#error unsupported synthetic firmware
#endif
    rts
    .section .note.GNU-stack,"",@progbits
