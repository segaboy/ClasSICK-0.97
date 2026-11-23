/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#include "../../core/storage/mac-boot-image.h"
#include "../../platform/pc286/boothush-floppy-read.h"
#include "../../platform/pc286/mac128k-transfer.h"
#include "../../personality/system1/startup-globals.h"

enum { LOAD_REFUSED = 1, SETUP_FAILED, STEP_REFUSED, OUTSIDE, BOUNDARY_POPPED, BUDGET, BOUNDARY };
/* These five words contain only loader status, aggregate steps and logical PCs.
 * Opcode, report operands and private guest backing are never export ranges. */
volatile uint32_t cs_handoff_summary[5];
/* Independent byte outside the original report. Only an actual unsupported
 * instruction sets one of these broad diagnostic categories. */
volatile uint8_t cs_handoff_refusal_group;
enum { ARITHMETIC_LOGIC=1, DATA_TRANSFER, BIT_OR_SHIFT, CONTROL_OR_STATE, OTHER,
       WORD_MULTIPLY, WORD_DIVIDE, EXTENDED_OR_DECIMAL, COMPARE_MEMORY, IMMEDIATE_ALU, QUICK_ALU };

static uint8_t refusal_group(uint16_t word)
{
    unsigned line=word>>12;
    if(line==0){
        if((word&0xffbfu)==0x003cu || (word&0xffbfu)==0x023cu ||
                (word&0xffbfu)==0x0a3cu)return CONTROL_OR_STATE;
        if((word&0xf138u)==0x0108u)return DATA_TRANSFER; /* peripheral move */
        return (word&0x0100u) || (word>>8)==8u ? BIT_OR_SHIFT : IMMEDIATE_ALU;
    }
    if(line==1 || line==2 || line==3 || (word&0xf100u)==0x7000u)
        return DATA_TRANSFER;
    if(line==4){
        if((word&0xff00u)==0x4e00u || (word&0xf1c0u)==0x4180u ||
                (word&0xffc0u)==0x40c0u || (word&0xffc0u)==0x44c0u ||
                (word&0xffc0u)==0x46c0u)return CONTROL_OR_STATE;
        if((word&0xf1c0u)==0x41c0u || (word&0xffc0u)==0x4840u ||
                ((word&0xfb80u)==0x4880u && (word&0x38u)>=0x10u))return DATA_TRANSFER;
        return OTHER;
    }
    if(line==6 || (line==5 && (word&0x00c0u)==0x00c0u))return CONTROL_OR_STATE;
    if(line==5)return QUICK_ALU;
    if(line==14)return BIT_OR_SHIFT;
    if((word&0xf1f8u)==0xc140u || (word&0xf1f8u)==0xc148u ||
            (word&0xf1f8u)==0xc188u)return DATA_TRANSFER; /* register exchange */
    if((word&0xf0c0u)==0xc0c0u)return WORD_MULTIPLY;
    if((word&0xf0c0u)==0x80c0u)return WORD_DIVIDE;
    if((word&0x00c0u)!=0x00c0u && (word&0xf138u)==0xb108u)return COMPARE_MEMORY;
    if(((word&0x00c0u)!=0x00c0u && ((word&0xf130u)==0x9100u || (word&0xf130u)==0xd100u)) ||
            (word&0xf1f0u)==0x8100u || (word&0xf1f0u)==0xc100u)return EXTENDED_OR_DECIMAL;
    if(line==8 || line==9 || line==11 || line==12 || line==13)
        return ARITHMETIC_LOGIC;
    return OTHER;
}
static cs_mac_boot_image image;
static cs_mac_boot_workspace workspace;
static cs_pc286_floppy provider;
static cs_block_device device;
static cs_pc286_m68k_memory memory;
static cs_m68k_transfer_backend backend;
static cs_trap_frame frame;
static cs_m68k_bus_report detail;
static uint8_t low_globals[0x728];

static void post(uint8_t value);
#pragma aux post = "out 80h,al" parm [al] modify exact [];

static int allow(const void *context, const cs_m68k_guard_event *event)
{
    (void)context; (void)event;
    return 1;
}

static int write_span(uint32_t base, const uint8_t *source, unsigned bytes)
{
    while (bytes) {
        unsigned count = bytes < 64 ? bytes : 64;
        if (cs_pc286_guest_write_bytes(&memory.guest, memory.generation, base, count, source) != CS_PG_OK)
            return 0;
        source += count;
        base += count;
        bytes -= count;
    }
    return 1;
}

static int setup(void)
{
    static const cs_pg_region region = {0, 0x20000UL, 7, 0, 4};
    uint32_t slot;
    cs_pg_bank banks[4];
    unsigned i, j;
    for (i = 0; i < 4; ++i) {
        uint16_t segment = (uint16_t)(0x3000u + i * 0x800u);
        volatile uint8_t __far *bank = (volatile uint8_t __far *)((uint32_t)segment << 16);
        banks[i].id = (uint16_t)(i + 1);
        banks[i].segment = segment;
        banks[i].offset = 0;
        banks[i].bytes = 0x8000;
        for (j = 0; j < 0x8000u; ++j)
            bank[j] = 0;
    }
    if (cs_pc286_guest_bind(&memory.guest, &region, 1, banks, 4, 0x30000UL,
            0x20000UL, &memory.generation) != CS_PG_OK ||
        cs_pc286_mac128k_transfer_backend(&backend, &memory) != CS_PG_OK ||
        !cs_mac128k_seed_startup_globals(low_globals, sizeof low_globals) ||
        !write_span(0x100, low_globals, sizeof low_globals) ||
        !write_span(0x8000, image.blocks, sizeof image.blocks))
        return 0;
    frame.pc = 0x8002;
    frame.a[0] = 0x8000;
    frame.a[7] = 0x77fc;
    frame.sr = 0x2700;
    if (cs_pc286_guest_write(&memory.guest, memory.generation, 0x7ffe, 2, 0x60fe) != CS_PG_OK ||
        cs_pc286_guest_write(&memory.guest, memory.generation, frame.a[7], 4, 0x7ffe) != CS_PG_OK ||
        cs_pc286_guest_read(&memory.guest, memory.generation, frame.a[7], 4, CS_PG_READ, &slot) != CS_PG_OK)
        return 0;
    for (i = 0; i < 8; ++i)
        if (frame.d[i] || (i > 0 && i < 7 && frame.a[i]))
            return 0;
    return slot == 0x7ffe && frame.pc == 0x8002 && frame.sr == 0x2700 &&
        frame.a[0] == 0x8000 && frame.a[7] == 0x77fc;
}

static unsigned execute(void)
{
    static const cs_m68k_stack_limits stack = {0x7000, 0x800};
    static const cs_m68k_guard guard = {allow, NULL, 0};
    unsigned steps;
    if (!setup())
        return SETUP_FAILED;
    cs_handoff_summary[2] = frame.pc;
    for (steps = 0; steps < 256; ++steps) {
        cs_m68k_result r = cs_m68k_bus_step_transfer(&backend, &frame, &detail, &stack, &guard);
        if (r != CS_M68K_OK) {
            cs_handoff_summary[4] = (uint32_t)r;
            if(r==CS_M68K_OPCODE)cs_handoff_refusal_group=refusal_group(detail.cpu.word);
            return STEP_REFUSED;
        }
        cs_handoff_summary[1] = steps + 1u;
        cs_handoff_summary[2] = frame.pc;
        if (steps == 0)
            cs_handoff_summary[3] = frame.pc;
        if (frame.pc == 0x7ffe)
            return frame.a[7] == 0x7800 ? BOUNDARY_POPPED : BOUNDARY;
        if (frame.pc < 0x8000 || frame.pc >= 0x8400)
            return OUTSIDE;
    }
    return BUDGET;
}

void start(void)
{
    unsigned result = LOAD_REFUSED;
    if (cs_pc286_floppy_bind(&provider, 0, 800, &device) &&
        cs_mac_boot_image_load(&device, &workspace, &image) == CS_MAC_BOOT_OK)
        result = execute();
    cs_handoff_summary[0] = result;
    post(0xbd);
    for (;;) { }
}
