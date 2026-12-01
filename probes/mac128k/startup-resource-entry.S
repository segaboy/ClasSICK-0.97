/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
    .text
    .global __wrap_cs_mac_trap_target
__wrap_cs_mac_trap_target:
    move.l 4(%sp),-(%sp)
    jsr __real_cs_mac_trap_target
    addq.l #4,%sp
    cmpi.l #cs_mac_init_resources,%d0
    bne.s .Lreturn
    cmpi.l #cs_mac_toolbox_lookup_return,(%sp)
    bne.s .Lreturn
    cmpi.l #0xa995,4(%sp)
    beq.s cs_mac_map_probe_enter
.Lreturn:
    rts

    /* The guest cannot resume after this point. Reserve independent terminal
       work areas between the last boot sector ($83ff) and system zone ($a000).
       The ordinary ROM never defines these symbols or uses these addresses. */
    .global cs_mac_map_probe_name, cs_mac_map_probe_bytes, cs_mac_map_probe_staging
    .set cs_mac_map_probe_name,0xad8
    .set cs_mac_map_probe_bytes,0x8400
    .set cs_mac_map_probe_staging,0x8c00
    .global cs_mac_map_probe_enter, cs_mac_map_probe_success, cs_mac_map_probe_failure
cs_mac_map_probe_enter:
    ori.w #0x0700,%sr
    lea 0xa000,%sp                /* Private 3 KiB stack below the system zone. */
    jsr cs_mac_map_probe_read
    tst.l %d0
    bne.s cs_mac_map_probe_failure
cs_mac_map_probe_success:
    bra.s cs_mac_map_probe_success
cs_mac_map_probe_failure:
    bra.s cs_mac_map_probe_failure
    .section .note.GNU-stack,"",@progbits
