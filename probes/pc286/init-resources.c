/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
/* Disposable installed-286 observer. Run the normal interpreter first; its
 * decoded refusal, mounted volume, and live guest SysResName are the inputs. */
#include "../../personality/system1/banked-services.h"
#include "../../personality/system1/startup-resource-map.h"

static cs_m68k_result observe_refusal(cs_m68k_result result, const cs_m68k_bus_report *report);
/* The normal runtime now steps with the GetResource dispatcher; this probe keeps the older fork-only
 * dispatcher, which refuses InitResources so the observer below can take that request. */
#define cs_s1_banked_init_appl_zone_step(b,g,f,r,l,guard,s,newptr,mount,move,file,init,get,fonts,sys) \
    observe_refusal(cs_s1_banked_fork_step(b,g,f,r,l,guard,s,newptr,mount,move,file),r)
#include "../../platform/pc286/disk-startup.c"
#undef cs_s1_banked_init_appl_zone_step

uint8_t cs_pc286_resource_map[2048];
static uint8_t map_staging[sizeof cs_pc286_resource_map];
/* Status, logical EOF resolved by reference, map length and reference. */
volatile uint32_t cs_pc286_resource_summary[4];

static cs_m68k_result observe_refusal(cs_m68k_result result, const cs_m68k_bus_report *report)
{
    if (result != CS_M68K_POLICY || report->cpu.service_called ||
        report->cpu.service.status != CS_TRAP_UNSUPPORTED_FORMAT ||
        report->cpu.service.decoded.word != 0xa995u || !report->cpu.service.decoded.toolbox)
        return result;

    cs_startup_resource_map info;
    cs_mfsv_result status = CS_MFSV_UNAVAILABLE;
    if (phase.running.online_vcb) {
        /* SysResName at $AD8 occupies 20 bytes, including its Pascal count. */
        uint8_t name[19];
        unsigned length = *bank_address(0xad8u);
        status = CS_MFSV_ARGUMENT;
        if (length && length <= sizeof name) {
            for (unsigned i = 0; i < length; ++i)
                name[i] = *bank_address(0xad9u + i);
            status = cs_startup_resource_map_open(&phase.running.volume, &phase.running.workspace,
                name, length, cs_pc286_resource_map, sizeof cs_pc286_resource_map,
                map_staging, sizeof map_staging, &info, &resource_fork);
        }
    }
    uint32_t eof = 0;
    if (status == CS_MFSV_OK && cs_startup_fork_eof(&resource_fork, resource_fork.reference, &eof))
        status = CS_MFSV_ARGUMENT;
    cs_pc286_resource_summary[0] = (uint32_t)status;
    if (status == CS_MFSV_OK) {
        cs_pc286_resource_summary[1] = eof;
        cs_pc286_resource_summary[2] = info.map_length;
    }
    cs_pc286_resource_summary[3] = resource_fork.reference;
    /* Even a complete map read stops here. Guest resource state is untouched. */
    fail(status == CS_MFSV_OK ? 0xb8 : 0xb9);
    return result;
}
