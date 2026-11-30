/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
/* A diagnostic-only replacement translation unit. The medium and the MFS
 * volume below are the ones actually installed by the normal startup path. */
#include "../../platform/mac128k/disk-startup.c"
#include "../../personality/system1/startup-resource-map.h"

extern const uint8_t cs_mac_map_probe_name[20];
extern uint8_t cs_mac_map_probe_bytes[2048], cs_mac_map_probe_staging[2048];
volatile uint32_t cs_mac_map_probe_report[4];

uint32_t cs_mac_map_probe_read(void)
{
    cs_startup_resource_map description;
    unsigned length = cs_mac_map_probe_name[0];
    cs_mfsv_result status = online_vcb ? CS_MFSV_ARGUMENT : CS_MFSV_UNAVAILABLE;
    if (online_vcb && length > 0 && length < sizeof cs_mac_map_probe_name) {
        status = cs_startup_resource_map_open(&volume, &mount_work,
            cs_mac_map_probe_name + 1, length,
            cs_mac_map_probe_bytes, sizeof cs_mac_map_probe_bytes,
            cs_mac_map_probe_staging, sizeof cs_mac_map_probe_staging, &description, &resource_fork);
    }
    uint32_t eof = 0;
    if (status == CS_MFSV_OK && cs_startup_fork_eof(&resource_fork, resource_fork.reference, &eof))
        status = CS_MFSV_ARGUMENT;
    cs_mac_map_probe_report[0] = (uint32_t)status;
    cs_mac_map_probe_report[1] = eof;
    cs_mac_map_probe_report[2] = status == CS_MFSV_OK ? description.map_length : 0;
    cs_mac_map_probe_report[3] = resource_fork.reference;
    return (uint32_t)status;
}
