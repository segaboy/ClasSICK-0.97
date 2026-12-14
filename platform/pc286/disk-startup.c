/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#include "boothush-floppy-read.h"
#include "mac128k-transfer.h"
#include "../../core/storage/mac-boot-header.h"
#include "../../personality/system1/banked-services.h"
#include "../../personality/system1/startup-globals.h"
#include "../../personality/system1/startup-heap.h"
#include "../../personality/system1/startup-mount.h"
#include "../../personality/system1/startup-open.h"
#include "../../personality/system1/startup-resource-map.h"
#include "../../personality/system1/startup-get-resource.h"
#include "../../personality/system1/startup-init-fonts.h"
#include "../../personality/system1/startup-sys-error.h"

static cs_pc286_m68k_memory memory;
static cs_m68k_transfer_backend backend;
static cs_m68k_bus_backend ram_bus;
static cs_trap_frame cpu;
static cs_pc286_floppy floppy;
static cs_block_device disk;
static cs_startup_fork_slot resource_fork;
static cs_startup_data_fork data_fork;
/* The loader zeroes BSS. Only the active union member lives past startup. */
static union {
    struct {
        cs_mac_boot_workspace workspace;
        cs_mac_boot_header header;
    } load;
    uint8_t globals[CS_MAC128K_GLOBALS_BYTES];
    struct {
        cs_trap_gateway traps;
        cs_s1_patch_state patches;
        cs_startup_heap heap;
        uint32_t online_vcb;
        cs_mfsv_workspace workspace;
        cs_mfsv_volume volume;
    } running;
} phase;

static void post(uint8_t code);
#pragma aux post = "out 80h,al" parm [al] modify exact [];
static void halt(void);
#pragma aux halt = "cli" "hlt" modify exact [];
static void fail(uint8_t code){post(code);for(;;)halt();}

static int allow(const void *context,const cs_m68k_guard_event *event)
{
    (void)context;(void)event;return 1;
}

/* Guest-readable, executable saved entry points of the installed PC runtime.
 * Each entry selects its native 286 handler and returns to a 68k caller.
 * No general ROM aperture is mapped. All writes use the ordinary RAM bus. */
static const uint8_t cursor_entries[]={
    0xa8,0x52,0x4e,0x75, 0xa8,0x53,0x4e,0x75,
    0xa8,0x52,0x4e,0x75, 0xa8,0x53,0x4e,0x75
};
static const uint8_t resource_entry[]={0xa9,0x95,0x4e,0x75};
static const uint8_t set_base_entry[]={0xa0,0x57,0x4e,0x75};
static const uint8_t get_resource_entry[]={0xa9,0xa0,0x4e,0x75};
static const uint8_t release_resource_entry[]={0xa9,0xa3,0x4e,0x75};
static const uint8_t detach_resource_entry[]={0xa9,0x92,0x4e,0x75};
static const uint8_t init_fonts_entry[]={0xa8,0xfe,0x4e,0x75};
static const uint8_t sys_error_entry[]={0xa9,0xc9,0x4e,0x75};
/* The paired build extracts this position-independent leaf from our Mac image. */
#include <startup-screen-size.h>
#define SCREEN_SIZE_ENTRY UINT32_C(0x400100)
static const uint8_t *startup_entry(uint32_t at,unsigned *remaining)
{
    uint32_t offset=at-CS_S1_HIDE_CURSOR_TOKEN;
    if(offset<sizeof cursor_entries){
        *remaining=(unsigned)(sizeof cursor_entries-offset);return cursor_entries+(unsigned)offset;
    }
    offset=at-CS_S1_INIT_RESOURCES_TOKEN;
    if(offset<sizeof resource_entry){
        *remaining=(unsigned)(sizeof resource_entry-offset);return resource_entry+(unsigned)offset;
    }
    offset=at-CS_S1_GET_RESOURCE_TOKEN;
    if(offset<sizeof get_resource_entry){
        *remaining=(unsigned)(sizeof get_resource_entry-offset);return get_resource_entry+(unsigned)offset;
    }
    offset=at-CS_S1_RELEASE_RESOURCE_TOKEN;
    if(offset<sizeof release_resource_entry){
        *remaining=(unsigned)(sizeof release_resource_entry-offset);return release_resource_entry+(unsigned)offset;
    }
    offset=at-CS_S1_DETACH_RESOURCE_TOKEN;
    if(offset<sizeof detach_resource_entry){
        *remaining=(unsigned)(sizeof detach_resource_entry-offset);return detach_resource_entry+(unsigned)offset;
    }
    offset=at-CS_S1_INIT_FONTS_TOKEN;
    if(offset<sizeof init_fonts_entry){
        *remaining=(unsigned)(sizeof init_fonts_entry-offset);return init_fonts_entry+(unsigned)offset;
    }
    offset=at-CS_S1_SYS_ERROR_TOKEN;
    if(offset<sizeof sys_error_entry){
        *remaining=(unsigned)(sizeof sys_error_entry-offset);return sys_error_entry+(unsigned)offset;
    }
    if(at>=CS_S1_SET_APPL_BASE_TOKEN && at-CS_S1_SET_APPL_BASE_TOKEN<sizeof set_base_entry){
        offset=at-CS_S1_SET_APPL_BASE_TOKEN;
        *remaining=(unsigned)(sizeof set_base_entry-offset);return set_base_entry+(unsigned)offset;
    }
    offset=at-SCREEN_SIZE_ENTRY;
    if(offset<sizeof screen_size_entry){
        *remaining=(unsigned)(sizeof screen_size_entry-offset);
        return screen_size_entry+(unsigned)offset;
    }
    return NULL;
}
static cs_guest_result startup_span(const void *context,uint32_t at,uint32_t bytes,uint32_t access)
{
    unsigned remaining;
    if(!startup_entry(at,&remaining))
        return ram_bus.span(context,at,bytes,access);
    if(!bytes || bytes>remaining)return CS_GUEST_ADDRESS;
    if(!(access&CS_GUEST_READ) || (access&~(CS_GUEST_READ|CS_GUEST_EXECUTE)))return CS_GUEST_PERMISSION;
    return ram_bus.validate(context);
}
static cs_guest_result startup_read(const void *context,uint32_t at,unsigned width,uint32_t access,uint32_t *out)
{
    unsigned remaining;
    const uint8_t *entry=startup_entry(at,&remaining);
    if(!entry)
        return ram_bus.read(context,at,width,access,out);
    if(!out)return CS_GUEST_ARGUMENT;
    if(width!=1 && width!=2 && width!=4)return CS_GUEST_WIDTH;
    if(width>1 && (at&1u))return CS_GUEST_ADDRESS;
    cs_guest_result result=startup_span(context,at,width,access);
    if(result==CS_GUEST_OK){
        uint32_t value=0;
        for(unsigned i=0;i<width;++i)value=(value<<8)|entry[i];
        *out=value;
    }
    return result;
}

static int bind_ram(void)
{
    static const cs_pg_region region={0,0x20000UL,7,0,4};
    cs_pg_bank banks[4];
    for(unsigned i=0;i<4;++i){
        banks[i].id=(uint16_t)(i+1);banks[i].segment=(uint16_t)(0x3000u+i*0x800u);
        banks[i].offset=0;banks[i].bytes=0x8000;
    }
    if(cs_pc286_guest_bind(&memory.guest,&region,1,banks,4,0x30000UL,0x20000UL,
            &memory.generation)!=CS_PG_OK || cs_pc286_mac128k_transfer_backend(&backend,&memory)!=CS_PG_OK)
        return 0;
    ram_bus=backend.scalar;
    backend.scalar.span=startup_span;
    backend.scalar.read=startup_read;
    for(unsigned i=0;i<4;++i){
        volatile uint8_t __far *bytes=(volatile uint8_t __far *)((uint32_t)banks[i].segment<<16);
        for(unsigned n=0;n<0x8000u;++n)bytes[n]=0;
    }
    return 1;
}

static int seed(uint32_t address,const uint8_t *source,unsigned bytes)
{
    while(bytes){
        unsigned chunk=bytes>64?64:bytes;
        if(cs_pc286_guest_write_bytes(&memory.guest,memory.generation,address,chunk,source)!=CS_PG_OK)
            return 0;
        address+=chunk;source+=chunk;bytes-=chunk;
    }
    return 1;
}

/* The fixed, exclusive four-bank layout in bind_ram() is valid for the
 * entire native runtime. Call only after preflighting the full guest range. */
static volatile uint8_t __far *bank_address(uint32_t at)
{
    const cs_pg_bank *bank=&memory.guest.banks[(unsigned)(at>>15)];
    return (volatile uint8_t __far *)(((uint32_t)bank->segment<<16) |
                                      (bank->offset+(at&0x7fffUL)));
}

static void clear_ram(uint32_t address,uint32_t bytes)
{
    while(bytes){
        unsigned count=(unsigned)(0x8000UL-(address&0x7fffUL));
        if(bytes<count)count=(unsigned)bytes;
        volatile uint8_t __far *p=bank_address(address);
        address+=count;bytes-=count;
        while(count--)*p++=0;
    }
}

/* Ordinary canonical RAM in the fixed map. All of these multi-byte stores
 * take place only after admission of the whole transaction. */
static void store_word(uint32_t address,uint16_t value)
{
    *bank_address(address)=(uint8_t)(value>>8);
    *bank_address(address+1)=(uint8_t)value;
}
static void store_long(uint32_t address,uint32_t value)
{
    store_word(address,(uint16_t)(value>>16));
    store_word(address+2,(uint16_t)value);
}
static void store_return(uint32_t scratch,const cs_trap_frame *next)
{
    store_word(scratch,next->sr);
    store_long(scratch+2,next->pc);
}
static void result_word(const cs_trap_frame *before,cs_trap_frame *next,uint16_t code)
{
    next->d[0]=(before->d[0]&0xffff0000UL)|code;
    next->sr=(uint16_t)((before->sr&0xfff0u)|(code==0?4u:((code&0x8000u)?8u:0u)));
    next->pc=before->pc+2;
}

/* The callback is called for a NewPtr or SetApplBase entry resolved to our token.
 * It receives a validated CPU/stack and the proposed, unpublished frame. */
cs_m68k_result cs_pc286_startup_new_ptr(const cs_trap_frame *before,
    cs_trap_frame *next,cs_m68k_bus_report *report,uint32_t scratch,const cs_m68k_guard *guard)
{
    if(report->cpu.word==0xa04fu){
        /* SPEC-0163: scope boundary. A04F is accepted with no effect: D0 is unchanged, the condition codes are
         * the word test of D0, and only the trap-return frame below the stack is written, as for every OS trap. */
        cs_m68k_guard_event event;
        event.word=report->cpu.word;event.before=before;event.proposed=next;
        result_word(before,next,(uint16_t)before->d[0]);
        event.kind=CS_M68K_GUARD_COMMIT;event.address=next->pc;event.bytes=0;event.access=0;
        if(!guard->check(guard->context,&event))return CS_M68K_POLICY;
        store_return(scratch,next);
        return CS_M68K_OK;
    }
    if(report->cpu.word==0xa057u || report->cpu.word==0xa02cu){
        /* SetApplBase: the system zone never shrinks and no guest pointer is dereferenced.
         * InitApplZone (SPEC-0162) also makes the application zone current and discards its blocks. */
        const int init_zone=report->cpu.word==0xa02cu;
        if(!init_zone && before->a[0]>=CS_STARTUP_APP_ZONE)return CS_M68K_POLICY;
        cs_m68k_guard_event event;
        event.word=report->cpu.word;event.before=before;event.proposed=next;
        event.kind=CS_M68K_GUARD_WRITE;event.address=CS_STARTUP_MEM_ERR;
        event.bytes=2;event.access=CS_GUEST_WRITE;
        if(!guard->check(guard->context,&event))return CS_M68K_POLICY;
        report->memory=backend.scalar.span(backend.scalar.context,CS_STARTUP_MEM_ERR,2,CS_GUEST_WRITE);
        if(report->memory!=CS_GUEST_OK)return CS_M68K_ADDRESS;
        if(init_zone){
            event.address=0x118;event.bytes=4;
            if(!guard->check(guard->context,&event))return CS_M68K_POLICY;
            report->memory=backend.scalar.span(backend.scalar.context,0x118,4,CS_GUEST_WRITE);
            if(report->memory!=CS_GUEST_OK)return CS_M68K_ADDRESS;
        }
        result_word(before,next,0);
        event.kind=CS_M68K_GUARD_COMMIT;event.address=next->pc;event.bytes=0;event.access=0;
        if(!guard->check(guard->context,&event))return CS_M68K_POLICY;
        if(init_zone){store_long(0x118,CS_STARTUP_APP_ZONE);cs_startup_init_appl_zone(&phase.running.heap);}
        store_word(CS_STARTUP_MEM_ERR,0);
        store_return(scratch,next);
        return CS_M68K_OK;
    }
    cs_startup_heap candidate=phase.running.heap;
    cs_mm_reply reply;
    uint32_t zone,limit;
    cs_m68k_guard_event event;
    event.kind=CS_M68K_GUARD_READ;event.address=0x118;event.bytes=4;event.access=CS_GUEST_READ;
    event.word=report->cpu.word;event.before=before;event.proposed=next;
    if(!guard->check(guard->context,&event))return CS_M68K_POLICY;
    report->memory=backend.scalar.read(backend.scalar.context,0x118,4,CS_GUEST_READ,&zone);
    if(report->memory!=CS_GUEST_OK)return CS_M68K_ADDRESS;
    event.address=0x130;
    if(!guard->check(guard->context,&event))return CS_M68K_POLICY;
    report->memory=backend.scalar.read(backend.scalar.context,0x130,4,CS_GUEST_READ,&limit);
    if(report->memory!=CS_GUEST_OK)return CS_M68K_ADDRESS;
    const int handle=(report->cpu.word&0xf9ffu)==0xa122u;
    /* CompactMem (SPEC-0166): nothing can move, so the answer is the zone's remaining capacity; D0 on entry is
     * ignored, every register but D0 is kept (A0 included), and the memory-error word becomes noErr. */
    const int compact=report->cpu.word==0xa04cu || report->cpu.word==0xa44cu;
    uint32_t largest=0;
    if(compact){
        reply.code=0;reply.value=0;
        if(!cs_startup_compact_mem(&candidate,zone,limit,report->cpu.word,&largest))return CS_M68K_POLICY;
    }else if(!(handle?cs_startup_new_handle(&candidate,zone,limit,report->cpu.word,before->d[0],&reply)
               :cs_startup_new_ptr(&candidate,zone,limit,report->cpu.word,before->d[0],&reply)))
        return CS_M68K_POLICY;

    /* A handle is its master pointer followed by the payload; CLEAR zeroes only the payload. */
    const uint32_t payload=reply.value+(handle?CS_STARTUP_HANDLE_MASTER_BYTES:0u);
    uint32_t clear=reply.code==0 && (report->cpu.word&0x0200u)?before->d[0]:0;
    if(handle && reply.code==0){
        if(reply.value<scratch+6 && scratch<reply.value+CS_STARTUP_HANDLE_MASTER_BYTES)return CS_M68K_POLICY;
        event.kind=CS_M68K_GUARD_WRITE;event.address=reply.value;event.bytes=CS_STARTUP_HANDLE_MASTER_BYTES;
        event.access=CS_GUEST_WRITE;
        if(!guard->check(guard->context,&event))return CS_M68K_POLICY;
        report->memory=backend.scalar.span(backend.scalar.context,reply.value,CS_STARTUP_HANDLE_MASTER_BYTES,
            CS_GUEST_WRITE);
        if(report->memory!=CS_GUEST_OK)return CS_M68K_ADDRESS;
    }
    if(clear){
        /* The hardware frame is live until return and cannot be zeroed. */
        if(payload<scratch+6 && scratch<payload+clear)return CS_M68K_POLICY;
        event.kind=CS_M68K_GUARD_WRITE;event.address=payload;event.bytes=clear;event.access=CS_GUEST_WRITE;
        if(!guard->check(guard->context,&event))return CS_M68K_POLICY;
        report->memory=backend.scalar.span(backend.scalar.context,payload,clear,CS_GUEST_WRITE);
        if(report->memory!=CS_GUEST_OK)return CS_M68K_ADDRESS;
    }
    event.kind=CS_M68K_GUARD_WRITE;event.address=CS_STARTUP_MEM_ERR;event.bytes=2;event.access=CS_GUEST_WRITE;
    if(!guard->check(guard->context,&event))return CS_M68K_POLICY;
    report->memory=backend.scalar.span(backend.scalar.context,CS_STARTUP_MEM_ERR,2,CS_GUEST_WRITE);
    if(report->memory!=CS_GUEST_OK)return CS_M68K_ADDRESS;
    uint16_t code=(uint16_t)reply.code;
    result_word(before,next,code);
    if(compact){
        next->d[0]=largest;
        next->sr=(uint16_t)((before->sr&0xfff0u)|((uint16_t)largest==0?4u:(((uint16_t)largest&0x8000u)?8u:0u)));
    }else next->a[0]=reply.value;
    event.kind=CS_M68K_GUARD_COMMIT;event.address=next->pc;event.bytes=0;event.access=0;
    if(!guard->check(guard->context,&event))return CS_M68K_POLICY;

    /* The outer dispatcher preflighted all six scratch bytes. Use only
     * stable ordinary RAM now; none of these stores can subsequently fail. */
    if(handle && code==0)store_long(reply.value,payload);
    clear_ram(payload,clear);
    store_word(CS_STARTUP_MEM_ERR,code);
    store_return(scratch,next);
    phase.running.heap=candidate;
    return CS_M68K_OK;
}

static int overlaps(uint32_t left,uint32_t left_bytes,uint32_t right,uint32_t right_bytes)
{
    return left<right+right_bytes && right<left+left_bytes;
}

/* All stack and patch return slots in this profile are canonical RAM. */
static int live_return(uint32_t at,uint32_t bytes,uint32_t scratch)
{
    if(overlaps(at,bytes,scratch,6))return 1;
    for(unsigned i=0;i<phase.running.patches.depth;++i)
        if(overlaps(at,bytes,phase.running.patches.calls[i].slot,4))return 1;
    return 0;
}

static cs_m68k_result service_access(cs_m68k_bus_report *report,const cs_m68k_guard *guard,
    cs_m68k_guard_event *event,cs_m68k_guard_kind kind,uint32_t address,uint32_t bytes)
{
    event->kind=kind;event->address=address;event->bytes=bytes;
    event->access=kind==CS_M68K_GUARD_READ?CS_GUEST_READ:CS_GUEST_WRITE;
    report->address=address;report->bytes=bytes;report->access=event->access;
    if(!guard->check(guard->context,event))return CS_M68K_POLICY;
    report->memory=backend.scalar.span(backend.scalar.context,address,bytes,event->access);
    return report->memory==CS_GUEST_OK?CS_M68K_OK:CS_M68K_ADDRESS;
}

static void copy_to_ram(uint32_t address,const uint8_t *source,unsigned size)
{
    while(size){
        unsigned count=(unsigned)(0x8000UL-(address&0x7fffUL));
        if(size<count)count=size;
        volatile uint8_t __far *dest=bank_address(address);
        address+=count;size-=count;
        while(count--)*dest++=*source++;
    }
}

/* Success commits the file system structures, default and queue together.
 * The only media supplying these structures is the bound Macintosh disk. */
void cs_pc286_publish_mount(uint32_t pb,uint32_t vcb,const cs_startup_heap *candidate)
{
    uint8_t record[CS_STARTUP_VCB_BYTES];
    cs_startup_mount_vcb(record,vcb,&phase.running.volume);
    copy_to_ram(vcb,record,sizeof record);
    copy_to_ram(vcb+sizeof record,phase.running.volume.map,sizeof phase.running.volume.map);
    copy_to_ram(vcb+sizeof record+sizeof phase.running.volume.map,phase.running.workspace.data,CS_BLOCK_BYTES);
    store_long(0x352,vcb);
    store_word(0x356,0);
    store_long(0x358,vcb);
    store_long(0x35c,vcb);
    store_word(pb+22,(uint16_t)CS_STARTUP_VOLUME_REF);
    store_word(pb+16,0);
    phase.running.heap=*candidate;
    phase.running.online_vcb=vcb;
}

void cs_pc286_mount_error(uint32_t pb,int16_t code)
{
    store_word(pb+16,(uint16_t)code);
}

cs_m68k_result cs_pc286_startup_mount_vol(const cs_trap_frame *before,
    cs_trap_frame *next,cs_m68k_bus_report *report,uint32_t scratch,const cs_m68k_guard *guard)
{
    const uint32_t logical=before->a[0],pb=logical&0x1ffffUL;
    uint32_t drive,vcb=0;
    cs_startup_heap candidate=phase.running.heap;
    cs_m68k_guard_event event;
    event.word=report->cpu.word;event.before=before;event.proposed=next;
    if(logical>=0x400000UL || (logical&1) || pb<0x828 || pb>0x20000UL-24 ||
            overlaps(pb,24,0xb00,0x2100) || live_return(pb,24,scratch) ||
            (phase.running.online_vcb && overlaps(pb,24,phase.running.online_vcb,CS_STARTUP_MOUNT_BYTES)))
        return CS_M68K_POLICY;
    cs_m68k_result status=service_access(report,guard,&event,CS_M68K_GUARD_READ,logical+22,2);
    if(status!=CS_M68K_OK)return status;
    report->memory=backend.scalar.read(backend.scalar.context,logical+22,2,CS_GUEST_READ,&drive);
    if(report->memory!=CS_GUEST_OK)return CS_M68K_ADDRESS;
    status=service_access(report,guard,&event,CS_M68K_GUARD_WRITE,logical+16,2);
    if(status!=CS_M68K_OK)return status;
    int16_t code=cs_startup_mount_read(&disk,&phase.running.workspace,&phase.running.volume,
                                       (int16_t)drive,phase.running.online_vcb);
    if(!code){
        cs_mm_reply allocation;
        if(!cs_startup_new_ptr(&candidate,CS_STARTUP_SYS_ZONE,CS_STARTUP_HEAP_END,
                0xa51e,CS_STARTUP_MOUNT_BYTES,&allocation))return CS_M68K_POLICY;
        code=allocation.code;vcb=allocation.value;
    }
    if(!code){
        const uint16_t existing_pointers[]={0x352,0x358,0x35c};
        for(unsigned i=0;i<3;++i){
            uint32_t existing;
            uint32_t address=existing_pointers[i];
            status=service_access(report,guard,&event,CS_M68K_GUARD_READ,address,4);
            if(status!=CS_M68K_OK)return status;
            report->memory=backend.scalar.read(backend.scalar.context,address,4,CS_GUEST_READ,&existing);
            if(report->memory!=CS_GUEST_OK)return CS_M68K_ADDRESS;
            if(existing)return CS_M68K_POLICY;
        }
        if(overlaps(vcb,CS_STARTUP_MOUNT_BYTES,pb,24) || live_return(vcb,CS_STARTUP_MOUNT_BYTES,scratch))
            return CS_M68K_POLICY;
        status=service_access(report,guard,&event,CS_M68K_GUARD_WRITE,vcb,CS_STARTUP_MOUNT_BYTES);
        if(status!=CS_M68K_OK)return status;
        status=service_access(report,guard,&event,CS_M68K_GUARD_WRITE,0x352,14);
        if(status!=CS_M68K_OK)return status;
        status=service_access(report,guard,&event,CS_M68K_GUARD_WRITE,logical+22,2);
        if(status!=CS_M68K_OK)return status;
    }
    result_word(before,next,(uint16_t)code);
    event.kind=CS_M68K_GUARD_COMMIT;event.address=next->pc;event.bytes=0;event.access=0;
    if(!guard->check(guard->context,&event))return CS_M68K_POLICY;
    if(!code)cs_pc286_publish_mount(pb,vcb,&candidate);
    else cs_pc286_mount_error(pb,code);
    store_return(scratch,next);
    return CS_M68K_OK;
}

/* PBOpen accepts ordinary guest RAM in any documented low RAM mirror.
 * Validate canonical spans before accessing banks; a directory scan must
 * not borrow a transient call frame, the mounted VCB, or runtime workspace. */
static int open_span(uint32_t logical,unsigned bytes,uint32_t scratch)
{
    uint32_t at=logical&0x1ffffUL;
    return logical<0x400000UL && at!=0 && bytes<=0x20000UL-at &&
        !overlaps(at,bytes,0xb00u,0x2100u) && !overlaps(at,bytes,scratch-46,46) &&
        !live_return(at,bytes,scratch) &&
        (!phase.running.online_vcb ||
          !overlaps(at,bytes,phase.running.online_vcb,CS_STARTUP_MOUNT_BYTES));
}

/* Distinct externally visible publication point for a completed real lookup. */
void cs_pc286_open_not_found(uint32_t pb)
{
    store_word(pb+16,(uint16_t)-43);
}

/* Read already-admitted canonical guest RAM. Re-select the bank for each
 * byte so a PB or name can straddle a native 32 KiB bank boundary. */
static uint16_t load_word(uint32_t at)
{
    return (uint16_t)(((uint16_t)*bank_address(at)<<8)|*bank_address(at+1));
}
static uint32_t load_long(uint32_t at)
{
    return ((uint32_t)load_word(at)<<16)|load_word(at+2);
}

cs_m68k_result cs_pc286_startup_open(const cs_trap_frame *before,cs_trap_frame *next,
    cs_m68k_bus_report *report,uint32_t scratch,const cs_m68k_guard *guard)
{
    uint32_t logical=before->a[0],pb=logical&0x1ffffUL,eof=0;
    uint16_t word=report->cpu.word;
    cs_startup_fork_slot candidate;
    cs_startup_data_fork data_next;
    uint8_t info[CS_STARTUP_FILE_INFO_BYTES];
    cs_m68k_guard_event event;
    int32_t code;
    event.word=word;event.before=before;event.proposed=next;
    /* GetFileInfo (SPEC-0167) needs the whole 80-byte parameter block in ordinary guest RAM. */
    if((logical&1) || pb<0x828u || !open_span(logical,word==0xa00cu?80u:32u,scratch))
        return CS_M68K_POLICY;
    cs_m68k_result status=service_access(report,guard,&event,CS_M68K_GUARD_WRITE,logical+16,2);
    if(status!=CS_M68K_OK)return status;
    if(word==0xa011u || word==0xa001u){
        status=service_access(report,guard,&event,CS_M68K_GUARD_READ,logical+24,2);
        if(status!=CS_M68K_OK)return status;
        code=word==0xa011u?cs_startup_fork_eof(&resource_fork,load_word(pb+24),&eof):
            cs_startup_close_check(&data_fork,&resource_fork,load_word(pb+24));
    }else{
        uint8_t name[255];
        int open_rf=word==0xa00au;
        status=service_access(report,guard,&event,CS_M68K_GUARD_READ,logical+18,14);
        if(status!=CS_M68K_OK)return status;
        if(open_rf && load_long(pb+28)!=0)return CS_M68K_POLICY;
        uint32_t name_at=load_long(pb+18),canonical=name_at&0x1ffffUL;
        if(!open_span(name_at,1,scratch))return CS_M68K_POLICY;
        status=service_access(report,guard,&event,CS_M68K_GUARD_READ,name_at,1);
        if(status!=CS_M68K_OK)return status;
        unsigned length=*bank_address(canonical);
        if(!open_span(name_at,length+1u,scratch))return CS_M68K_POLICY;
        if(length){
            status=service_access(report,guard,&event,CS_M68K_GUARD_READ,name_at+1,length);
            if(status!=CS_M68K_OK)return status;
            for(unsigned i=0;i<length;++i)name[i]=*bank_address(canonical+1u+i);
        }
        int16_t vref=(int16_t)load_word(pb+22);
        uint16_t mode=load_word(pb+26);
        const cs_mfsv_volume *volume=phase.running.online_vcb?&phase.running.volume:NULL;
        if(word==0xa00cu){
            code=cs_startup_get_file_info(volume,&phase.running.workspace,name,length,vref,(uint8_t)(mode>>8),
                                          (int16_t)load_word(pb+28),&resource_fork,&data_fork,&candidate.entry,info);
        }else if(open_rf){
            candidate.reference=resource_fork.reference;
            code=cs_startup_open_resource(&candidate,volume,&phase.running.workspace,name,length,vref,
                                          (uint8_t)(mode>>8),(uint8_t)mode,&candidate.entry);
        }else{
            uint32_t buffer=load_long(pb+28);
            data_next=data_fork;
            code=cs_startup_open_data(&data_next,volume,&phase.running.workspace,name,length,vref,
                                      (uint8_t)(mode>>8),(uint8_t)mode,!buffer || open_span(buffer,524,scratch),
                                      &candidate.entry);
        }
    }
    if(code==CS_STARTUP_OPEN_DEFER)return CS_M68K_POLICY;
    if(code==0 && word==0xa00cu){
        status=service_access(report,guard,&event,CS_M68K_GUARD_WRITE,logical+30,CS_STARTUP_FILE_INFO_BYTES);
        if(status!=CS_M68K_OK)return status;
    }else if(code==0 && word!=0xa001u){
        int query=word==0xa011u;
        status=service_access(report,guard,&event,CS_M68K_GUARD_WRITE,logical+(query?28:24),query?4:2);
        if(status!=CS_M68K_OK)return status;
    }
    result_word(before,next,(uint16_t)code);
    event.kind=CS_M68K_GUARD_COMMIT;event.address=next->pc;event.bytes=0;event.access=0;
    if(!guard->check(guard->context,&event))return CS_M68K_POLICY;
    if(code==0){
        if(word==0xa00cu){for(unsigned i=0;i<sizeof info;++i)*bank_address(pb+30u+i)=info[i];}
        else if(word==0xa011u)store_long(pb+28,eof);
        else if(word==0xa001u)data_fork.reference=0;
        else if(word==0xa000u){data_fork=data_next;store_word(pb+24,data_fork.reference);}
        else{resource_fork=candidate;store_word(pb+24,resource_fork.reference);}
    }
    if(code==-43)cs_pc286_open_not_found(pb);
    else store_word(pb+16,(uint16_t)code);
    store_return(scratch,next);
    return CS_M68K_OK;
}

/* The 286 map has four stable banks of ordinary RAM and no byte-addressable
 * replacement ROM. A positive transfer must fit within one physical image,
 * although either span may cross any of its three internal bank boundaries. */
static int movable_span(uint32_t logical,uint32_t bytes,uint32_t scratch)
{
    uint32_t at=logical&0x1ffffUL;
    return logical<0x400000UL && bytes<=0x20000UL-at &&
           !overlaps(at,bytes,0xb00,0x2100) &&
           !overlaps(at,bytes,scratch-46,46) && !live_return(at,bytes,scratch);
}

cs_m68k_result cs_pc286_startup_block_move(const cs_trap_frame *before,
    cs_trap_frame *next,cs_m68k_bus_report *report,uint32_t scratch,const cs_m68k_guard *guard)
{
    uint32_t count=before->d[0];
    uint32_t source=before->a[0],destination=before->a[1];
    int16_t code=0;
    cs_m68k_guard_event event;
    event.word=report->cpu.word;event.before=before;event.proposed=next;
    if(count&0x80000000UL){
        code=CS_MM_WRONG_ZONE;count=0;
    }
    if(count){
        if(!movable_span(source,count,scratch) || !movable_span(destination,count,scratch))
            return CS_M68K_POLICY;
        cs_m68k_result admitted=service_access(report,guard,&event,CS_M68K_GUARD_READ,source,count);
        if(admitted!=CS_M68K_OK)return admitted;
        admitted=service_access(report,guard,&event,CS_M68K_GUARD_WRITE,destination,count);
        if(admitted!=CS_M68K_OK)return admitted;
    }
    result_word(before,next,(uint16_t)code);
    event.kind=CS_M68K_GUARD_COMMIT;event.address=next->pc;event.bytes=0;event.access=0;
    if(!guard->check(guard->context,&event))return CS_M68K_POLICY;

    source&=0x1ffffUL;destination&=0x1ffffUL;
    if(source!=destination && count){
        /* Select direction after resolving mirrors. bank_address reselects
         * the correct 16-bit segment for every source and destination byte. */
        uint32_t step=1;
        if(destination>source && destination-source<count){
            source+=count-1;destination+=count-1;step=UINT32_MAX;
        }
        while(count--){
            *bank_address(destination)=*bank_address(source);
            source+=step;destination+=step;
        }
    }
    store_return(scratch,next);
    return CS_M68K_OK;
}

/* Native I/O workspace never aliases guest RAM. Both buffers remain private
 * until all map, stack, global and control-flow checks have succeeded. */
static uint8_t init_map[2048],init_staging[2048];
/* InitResources never runs again once it succeeds, so GetResource owns both buffers from then on:
 * init_map keeps the cached raw map and init_staging serves disk reads. */
static cs_startup_get_work get_work;
static uint8_t get_ready;

static int code_overlaps(uint32_t at,unsigned bytes,uint32_t pc)
{
    return pc<0x400000UL && overlaps(at,bytes,pc&0x1ffffUL,2);
}

/* Ordinary canonical RAM only. Preserve active patch return slots and their
 * continuations, the current instruction, and any saved direct JSR return. */
static int init_span(uint32_t at,unsigned bytes,const cs_trap_frame *frame,uint32_t result,uint32_t caller)
{
    if(at+bytes>0x20000UL || overlaps(at,bytes,0xb00u,0x2100u) ||
       overlaps(at,bytes,phase.running.online_vcb,CS_STARTUP_MOUNT_BYTES) ||
       code_overlaps(at,bytes,frame->pc) || code_overlaps(at,bytes,frame->pc+2))
        return 0;
    if(frame->a[7]!=result && (overlaps(at,bytes,frame->a[7],4) || code_overlaps(at,bytes,caller)))
        return 0;
    for(unsigned i=0;i<phase.running.patches.depth;++i){
        const cs_s1_patch_call *call=&phase.running.patches.calls[i];
        if(overlaps(at,bytes,call->slot,4) || code_overlaps(at,bytes,call->continuation))return 0;
    }
    return 1;
}

void cs_pc286_publish_resources(uint32_t handle,unsigned length,uint32_t result,
                                const cs_startup_heap *heap,const cs_startup_fork_slot *slot)
{
    store_long(handle,handle+4);
    copy_to_ram(handle+4,init_map,length);
    store_long(CS_RM_TOP_MAP,handle);
    store_long(CS_RM_SYS_HANDLE,handle);
    store_word(CS_RM_SYS_REF,slot->reference);
    store_word(CS_RM_CURRENT_REF,slot->reference);
    store_word(CS_RM_LOAD,0xffffu);
    store_word(CS_RM_ERROR,0);
    store_word(result,slot->reference);
    phase.running.heap=*heap;
    resource_fork=*slot;
}

cs_m68k_result cs_pc286_init_resources(const cs_trap_frame *before,cs_trap_frame *next,
    cs_m68k_bus_report *report,uint32_t result,const cs_m68k_guard *guard)
{
    if(!phase.running.online_vcb || resource_fork.reference || result<0x828u ||
       overlaps(before->a[7],result-before->a[7]+2,CS_RM_TOP_MAP,CS_RM_ERROR+2-CS_RM_TOP_MAP) ||
       overlaps(before->a[7],result-before->a[7]+2,0xad8,20))
        return CS_M68K_POLICY;
    cs_m68k_guard_event event;
    event.word=report->cpu.word;event.before=before;event.proposed=next;
    cs_m68k_result status=service_access(report,guard,&event,CS_M68K_GUARD_READ,CS_RM_TOP_MAP,12);
    if(status!=CS_M68K_OK)return status;
    if(load_long(CS_RM_TOP_MAP) || load_long(CS_RM_SYS_HANDLE) ||
       load_word(CS_RM_SYS_REF) || load_word(CS_RM_CURRENT_REF))return CS_M68K_POLICY;
    uint32_t caller=0;
    if(before->a[7]!=result){
        status=service_access(report,guard,&event,CS_M68K_GUARD_READ,before->a[7],4);
        if(status!=CS_M68K_OK)return status;
        caller=load_long(before->a[7]);
    }
    if(!init_span(result,2,before,result,caller) ||
       !init_span(CS_RM_TOP_MAP,12,before,result,caller) ||
       !init_span(CS_RM_LOAD,4,before,result,caller))return CS_M68K_POLICY;
    status=service_access(report,guard,&event,CS_M68K_GUARD_READ,0xad8,1);
    if(status!=CS_M68K_OK)return status;
    uint8_t name[19];
    unsigned length=*bank_address(0xad8);
    if(!length || length>sizeof name)return CS_M68K_POLICY;
    status=service_access(report,guard,&event,CS_M68K_GUARD_READ,0xad9,length);
    if(status!=CS_M68K_OK)return status;
    for(unsigned i=0;i<length;++i)name[i]=*bank_address(0xad9u+i);
    cs_startup_heap heap=phase.running.heap;
    cs_startup_fork_slot slot;
    cs_startup_resource_map info;
    uint32_t handle;
    slot.reference=0;
    if(cs_startup_resource_map_open_entry(&phase.running.volume,&phase.running.workspace,name,length,
               init_map,sizeof init_map,init_staging,sizeof init_staging,&info,&slot,&slot.entry)!=CS_MFSV_OK ||
       cs_startup_map_plan(&heap,&info,slot.reference,init_map,sizeof init_map,&handle)!=CS_MFSV_OK)
        return CS_M68K_POLICY;
    unsigned extent=4u+(unsigned)info.map_length;
    if(!init_span(handle,extent,before,result,caller) || overlaps(handle,extent,result,2))
        return CS_M68K_POLICY;
    status=service_access(report,guard,&event,CS_M68K_GUARD_WRITE,handle,extent);
    if(status!=CS_M68K_OK)return status;
    status=service_access(report,guard,&event,CS_M68K_GUARD_WRITE,CS_RM_TOP_MAP,12);
    if(status!=CS_M68K_OK)return status;
    status=service_access(report,guard,&event,CS_M68K_GUARD_WRITE,CS_RM_LOAD,4);
    if(status!=CS_M68K_OK)return status;
    status=service_access(report,guard,&event,CS_M68K_GUARD_WRITE,result,2);
    if(status!=CS_M68K_OK)return status;
    next->pc=before->pc+2;
    event.kind=CS_M68K_GUARD_COMMIT;event.address=next->pc;event.bytes=0;event.access=0;
    if(!guard->check(guard->context,&event))return CS_M68K_POLICY;
    cs_pc286_publish_resources(handle,(unsigned)info.map_length,result,&heap,&slot);
    return CS_M68K_OK;
}

/* GetResource ($A9A0): FUNCTION GetResource(theType: ResType; theID: INTEGER): Handle.
 * `result` is the address of the caller's result long. The ID word sits 6 bytes
 * below it and the type long 4 bytes below it. A saved-entry call (token) also
 * has the return PC at the old stack top. Both shapes finish with a7 six bytes
 * higher: a trap-word call popped its arguments, and a token call has its return
 * PC moved over them so the entry's RTS lands on the result.
 *
 * InitFonts ($A8FE) shares everything below with `fonts` set: it loads 'FONT' 12
 * and has no argument and no result. Its `result` is the address just past the
 * return PC, so a saved-entry call has a7 != result and a trap-word call has
 * a7 == result, exactly as for InitResources. It leaves the stack, ResErr and
 * every caller-visible register alone, and an absent font or a failed
 * allocation, which it has nowhere to report, are terminal. */
static void get_sink(uint32_t base,uint32_t offset,const uint8_t *bytes,unsigned count)
{
    copy_to_ram(base+4u+offset,bytes,count);
}

/* The only code that makes a loaded resource visible. Reached after every read
 * and every admitted write; observers can stop here to prove that ordering.
 * InitFonts passes result 0: it has no Handle to deliver and leaves ResErr alone. */
void cs_pc286_publish_get_resource(uint32_t block,uint32_t record,uint32_t result,
                                   const cs_startup_heap *candidate)
{
    store_long(block,block+4);
    store_long(record+8,block);
    phase.running.heap=*candidate;
    if(result){
        store_word(CS_RM_ERROR,0);
        store_long(result,block);
    }
}

static cs_m68k_result load_resource(const cs_trap_frame *before,cs_trap_frame *next,
    cs_m68k_bus_report *report,uint32_t result,const cs_m68k_guard *guard,int fonts)
{
    const int direct=before->pc==(fonts?CS_S1_INIT_FONTS_TOKEN:CS_S1_GET_RESOURCE_TOKEN);
    const uint32_t sp=before->a[7],frame_bytes=fonts?(direct?4UL:0UL):(direct?14UL:10UL);
    cs_m68k_guard_event event;
    cs_m68k_result status;
    cs_get_plan plan;
    cs_startup_heap candidate;
    cs_mm_reply reply;
    uint32_t type,caller=0,map,map_end,record,existing,block=0,extent=0,zone,limit,value=0;
    uint16_t code=0;
    int16_t id;
    if(!phase.running.online_vcb || !resource_fork.reference || sp<0x828UL ||
       overlaps(sp,frame_bytes,CS_RM_TOP_MAP,CS_RM_ERROR+2-CS_RM_TOP_MAP))
        return CS_M68K_POLICY;
    event.word=report->cpu.word;event.before=before;event.proposed=next;
    if(fonts){
        type=CS_STARTUP_FONT_TYPE;id=CS_STARTUP_SYSTEM_FONT_ID;
    }else{
        status=service_access(report,guard,&event,CS_M68K_GUARD_READ,result-6,6);
        if(status!=CS_M68K_OK)return status;
        id=(int16_t)load_word(result-6);type=load_long(result-4);
    }
    if(direct){
        status=service_access(report,guard,&event,CS_M68K_GUARD_READ,sp,4);
        if(status!=CS_M68K_OK)return status;
        caller=load_long(sp);
    }
    status=service_access(report,guard,&event,CS_M68K_GUARD_READ,CS_RM_TOP_MAP,12);
    if(status!=CS_M68K_OK)return status;
    status=service_access(report,guard,&event,CS_M68K_GUARD_READ,CS_RM_LOAD,4);
    if(status!=CS_M68K_OK)return status;
    map=load_long(CS_RM_SYS_HANDLE);
    if(!map || (map&1u) || map<CS_STARTUP_SYS_ZONE+CS_MM_CELL_BYTES || load_long(CS_RM_TOP_MAP)!=map ||
       load_word(CS_RM_SYS_REF)!=resource_fork.reference ||
       load_word(CS_RM_CURRENT_REF)!=resource_fork.reference || !load_word(CS_RM_LOAD))
        return CS_M68K_POLICY;
    if((!fonts && !init_span(result,4,before,result,caller)) ||
       !init_span(CS_RM_ERROR,2,before,result,caller) ||
       (direct && !fonts && !init_span(sp+6,4,before,result,caller)))
        return CS_M68K_POLICY;

    if(!get_ready){cs_startup_get_reset(&get_work);get_ready=1;}
    switch(cs_startup_get_locate(&get_work,&phase.running.volume,&phase.running.workspace,
                                 &resource_fork,init_map,sizeof init_map,init_staging,sizeof init_staging,
                                 type,id,&plan)){
    case CS_GET_FOUND:break;
    case CS_GET_ABSENT:
        if(fonts)return CS_M68K_POLICY;
        code=(uint16_t)CS_STARTUP_GET_NOT_FOUND;goto settle;
    default:return CS_M68K_POLICY;
    }
    map_end=map+CS_STARTUP_GET_MASTER_BYTES+get_work.map_length;
    if(get_work.map_length>CS_STARTUP_HEAP_END || map_end>phase.running.heap.system_next ||
       overlaps(sp,frame_bytes,map,map_end-map))
        return CS_M68K_POLICY;
    record=map+CS_STARTUP_GET_MASTER_BYTES+plan.record;
    status=service_access(report,guard,&event,CS_M68K_GUARD_READ,map,4);
    if(status!=CS_M68K_OK)return status;
    status=service_access(report,guard,&event,CS_M68K_GUARD_READ,record,12);
    if(status!=CS_M68K_OK)return status;
    if((load_long(map)&0x00ffffffUL)!=map+CS_STARTUP_GET_MASTER_BYTES ||
       load_word(record)!=plan.id || *bank_address(record+4)!=plan.attributes)
        return CS_M68K_POLICY;
    existing=load_long(record+8);
    if(existing){
        status=service_access(report,guard,&event,CS_M68K_GUARD_READ,existing,4);
        if(status!=CS_M68K_OK)return status;
        if(!cs_startup_get_resident(&phase.running.heap,existing,plan.length) ||
           (load_long(existing)&0x00ffffffUL)!=existing+CS_STARTUP_GET_MASTER_BYTES)
            return CS_M68K_POLICY;
        value=existing;goto settle;
    }
    status=service_access(report,guard,&event,CS_M68K_GUARD_READ,0x118,4);
    if(status!=CS_M68K_OK)return status;
    zone=load_long(0x118);
    status=service_access(report,guard,&event,CS_M68K_GUARD_READ,0x130,4);
    if(status!=CS_M68K_OK)return status;
    limit=load_long(0x130);
    candidate=phase.running.heap;
    if(!cs_startup_get_allocate(&candidate,cs_startup_get_zone(plan.attributes,zone),limit,plan.length,&reply))
        return CS_M68K_POLICY;
    if(reply.code){
        if(fonts)return CS_M68K_POLICY;
        code=(uint16_t)reply.code;goto settle;
    }
    block=reply.value;extent=cs_startup_get_extent(plan.length);
    if(!init_span(block,(unsigned)extent,before,result,caller) || !init_span(record+8,4,before,result,caller) ||
       (!fonts && overlaps(block,extent,result,4)))
        return CS_M68K_POLICY;
    status=service_access(report,guard,&event,CS_M68K_GUARD_WRITE,block,extent);
    if(status!=CS_M68K_OK)return status;
    status=service_access(report,guard,&event,CS_M68K_GUARD_WRITE,record+8,4);
    if(status!=CS_M68K_OK)return status;
settle:
    if(!fonts){
        status=service_access(report,guard,&event,CS_M68K_GUARD_WRITE,CS_RM_ERROR,2);
        if(status!=CS_M68K_OK)return status;
        status=service_access(report,guard,&event,CS_M68K_GUARD_WRITE,result,4);
        if(status!=CS_M68K_OK)return status;
        if(direct){
            status=service_access(report,guard,&event,CS_M68K_GUARD_WRITE,sp+6,4);
            if(status!=CS_M68K_OK)return status;
        }
    }
    next->pc=before->pc+2;next->a[7]=fonts?sp:sp+6;
    /* Verify every payload byte, then copy it into the still unreferenced block. A
     * failure here leaves at most free-heap bytes written and nothing published. */
    if(block && (!cs_startup_get_stream(&get_work,&plan,0,0) ||
                 !cs_startup_get_stream(&get_work,&plan,get_sink,block)))
        return CS_M68K_POLICY;
    event.kind=CS_M68K_GUARD_COMMIT;event.address=next->pc;event.bytes=0;event.access=0;
    if(!guard->check(guard->context,&event))return CS_M68K_POLICY;
    if(direct && !fonts)store_long(sp+6,caller);
    if(block)cs_pc286_publish_get_resource(block,record,fonts?0:result,&candidate);
    else if(!fonts){
        store_word(CS_RM_ERROR,code);
        store_long(result,value);
    }
    return CS_M68K_OK;
}

/* ReleaseResource ($A9A3, SPEC-0164) and DetachResource ($A992, SPEC-0165): PROCEDURE f(theResource: Handle);
 * `argument` is the handle's stack slot. A handle that is not one of the resident map's resource handles does
 * nothing and sets ResErr to resNotFound. Release sets a resource handle's master pointer to NIL (the bump allocator
 * never frees); Detach sets the map record's handle to NIL and keeps the master pointer. Either way ResErr becomes
 * zero. Anything damaged stops the profile with nothing published, as for GetResource. */
typedef struct {uint32_t handle,map,record;} release_search;
static int release_visit(void *context,uint32_t record)
{
    release_search *search=context;
    if(load_long(search->map+CS_STARTUP_GET_MASTER_BYTES+record+8)!=search->handle)return 0;
    search->record=record;return 1;
}

static cs_m68k_result release_resource(const cs_trap_frame *before,cs_trap_frame *next,
    cs_m68k_bus_report *report,uint32_t argument,const cs_m68k_guard *guard)
{
    const int detach=report->cpu.word==0xa992u;
    const int direct=before->pc==(detach?CS_S1_DETACH_RESOURCE_TOKEN:CS_S1_RELEASE_RESOURCE_TOKEN);
    const uint32_t sp=before->a[7],frame_bytes=direct?8UL:4UL;
    cs_m68k_guard_event event;
    cs_m68k_result status;
    release_search search;
    uint32_t handle,caller=0,map,map_end,master=0,clear=0;
    uint16_t code=0;
    int found=0;
    if(!phase.running.online_vcb || !resource_fork.reference || sp<0x828UL ||
       overlaps(sp,frame_bytes,CS_RM_TOP_MAP,CS_RM_ERROR+2-CS_RM_TOP_MAP))
        return CS_M68K_POLICY;
    event.word=report->cpu.word;event.before=before;event.proposed=next;
    status=service_access(report,guard,&event,CS_M68K_GUARD_READ,argument,4);
    if(status!=CS_M68K_OK)return status;
    handle=load_long(argument);
    if(direct){
        status=service_access(report,guard,&event,CS_M68K_GUARD_READ,sp,4);
        if(status!=CS_M68K_OK)return status;
        caller=load_long(sp);
    }
    status=service_access(report,guard,&event,CS_M68K_GUARD_READ,CS_RM_TOP_MAP,12);
    if(status!=CS_M68K_OK)return status;
    status=service_access(report,guard,&event,CS_M68K_GUARD_READ,CS_RM_LOAD,4);
    if(status!=CS_M68K_OK)return status;
    map=load_long(CS_RM_SYS_HANDLE);
    if(!map || (map&1u) || map<CS_STARTUP_SYS_ZONE+CS_MM_CELL_BYTES || load_long(CS_RM_TOP_MAP)!=map ||
       load_word(CS_RM_SYS_REF)!=resource_fork.reference ||
       load_word(CS_RM_CURRENT_REF)!=resource_fork.reference || !load_word(CS_RM_LOAD))
        return CS_M68K_POLICY;
    if(!init_span(CS_RM_ERROR,2,before,0,caller))return CS_M68K_POLICY;
    if(!get_ready || !get_work.ready){
        /* No GetResource has run, so no resource handle exists. */
        code=(uint16_t)CS_STARTUP_GET_NOT_FOUND;
    }else{
        map_end=map+CS_STARTUP_GET_MASTER_BYTES+get_work.map_length;
        if(get_work.map_length>CS_STARTUP_HEAP_END || map_end>phase.running.heap.system_next ||
           overlaps(sp,frame_bytes,map,map_end-map))
            return CS_M68K_POLICY;
        status=service_access(report,guard,&event,CS_M68K_GUARD_READ,map,map_end-map);
        if(status!=CS_M68K_OK)return status;
        if((load_long(map)&0x00ffffffUL)!=map+CS_STARTUP_GET_MASTER_BYTES)return CS_M68K_POLICY;
        search.handle=handle;search.map=map;
        if(handle){
            switch(cs_startup_get_find_record(&get_work,release_visit,&search)){
            case CS_GET_FOUND:found=1;break;
            case CS_GET_ABSENT:break;
            default:return CS_M68K_POLICY;
            }
        }
        if(!found)code=(uint16_t)CS_STARTUP_GET_NOT_FOUND;
        else{
            status=service_access(report,guard,&event,CS_M68K_GUARD_READ,handle,4);
            if(status!=CS_M68K_OK)return status;
            master=load_long(handle);
            clear=detach?map+CS_STARTUP_GET_MASTER_BYTES+search.record+8:handle;
            if(!cs_startup_get_handle_inside(&phase.running.heap,handle) ||
               (master && (master&0x00ffffffUL)!=handle+CS_STARTUP_GET_MASTER_BYTES) ||
               !init_span(clear,4,before,0,caller))
                return CS_M68K_POLICY;
            status=service_access(report,guard,&event,CS_M68K_GUARD_WRITE,clear,4);
            if(status!=CS_M68K_OK)return status;
        }
    }
    status=service_access(report,guard,&event,CS_M68K_GUARD_WRITE,CS_RM_ERROR,2);
    if(status!=CS_M68K_OK)return status;
    if(direct){
        if(!init_span(sp+4,4,before,0,caller))return CS_M68K_POLICY;
        status=service_access(report,guard,&event,CS_M68K_GUARD_WRITE,sp+4,4);
        if(status!=CS_M68K_OK)return status;
    }
    next->pc=before->pc+2;next->a[7]=sp+4;
    event.kind=CS_M68K_GUARD_COMMIT;event.address=next->pc;event.bytes=0;event.access=0;
    if(!guard->check(guard->context,&event))return CS_M68K_POLICY;
    if(direct)store_long(sp+4,caller);
    if(found)store_long(clear,0);
    store_word(CS_RM_ERROR,code);
    return CS_M68K_OK;
}

cs_m68k_result cs_pc286_get_resource(const cs_trap_frame *before,cs_trap_frame *next,
    cs_m68k_bus_report *report,uint32_t result,const cs_m68k_guard *guard)
{
    if(report->cpu.word==0xa9a3u || report->cpu.word==0xa992u)return release_resource(before,next,report,result,guard);
    return load_resource(before,next,report,result,guard,0);
}

cs_m68k_result cs_pc286_init_fonts(const cs_trap_frame *before,cs_trap_frame *next,
    cs_m68k_bus_report *report,uint32_t result,const cs_m68k_guard *guard)
{return load_resource(before,next,report,result,guard,1);}

/* SysError ($A9C9): the code is in D0.W (the upper word is ignored). The startup profile accepts only the
 * greeting and draws nothing, so the call changes no register, stack byte or guest memory; anything else is
 * terminal. A saved-entry call (token) has its return PC at the stack top, which is read only under guard. */
cs_m68k_result cs_pc286_sys_error(const cs_trap_frame *before,cs_trap_frame *next,
    cs_m68k_bus_report *report,uint32_t result,const cs_m68k_guard *guard)
{
    const int direct=before->pc==CS_S1_SYS_ERROR_TOKEN;
    const uint32_t sp=before->a[7];
    cs_m68k_guard_event event;
    cs_m68k_result status;
    (void)result;
    if(sp<0x828UL || (before->d[0]&0xffffUL)!=CS_STARTUP_SYS_ERROR_GREETING)return CS_M68K_POLICY;
    event.word=report->cpu.word;event.before=before;event.proposed=next;
    if(direct){
        status=service_access(report,guard,&event,CS_M68K_GUARD_READ,sp,4);
        if(status!=CS_M68K_OK)return status;
    }
    next->pc=before->pc+2;next->a[7]=sp;
    event.kind=CS_M68K_GUARD_COMMIT;event.address=next->pc;event.bytes=0;event.access=0;
    if(!guard->check(guard->context,&event))return CS_M68K_POLICY;
    return CS_M68K_OK;
}

void start(void)
{
    static const cs_m68k_guard guard={allow,NULL,0};
    static const cs_m68k_stack_limits stack={0x828,0x1a700UL-0x828};
    static const cs_trap_config directory={0x400000UL,0x1000,0x11000UL,0x400000UL,0x400002UL,0x400020UL};
    cs_m68k_bus_report report;
    if(!bind_ram())fail(0xd1);
    if(!cs_pc286_floppy_bind(&floppy,0,800,&disk) ||
        cs_mac_boot_header_read(&disk,&phase.load.workspace,&phase.load.header)!=CS_MAC_BOOT_OK)
        fail(0xd0);
    if(!seed(0x8000,phase.load.workspace.area,CS_MAC_BOOT_AREA_BYTES))fail(0xd1);
    /* Release the boot-header workspace. The separate real floppy remains
     * bound for subsequent File Manager calls. */
    for(unsigned i=0;i<sizeof phase.globals;++i)phase.globals[i]=0;
    if(!cs_mac128k_seed_floppy_startup_globals(phase.globals,sizeof phase.globals))fail(0xd1);
    cs_startup_heap_globals(phase.globals);
    if(!seed(CS_MAC128K_GLOBALS_BASE,phase.globals,sizeof phase.globals))fail(0xd1);
    store_long(0x800,CS_S1_HIDE_LEVEL_TOKEN);
    store_long(0x804,CS_S1_SHOW_LEVEL_TOKEN);
    /* Diagnostic startup profiles can supply their own hook before seeding. */
    if(!load_long(0x810))store_long(0x810,SCREEN_SIZE_ENTRY);
    store_word(CS_S1_CURSOR_STATE,0xffffu);
    if(cs_trap_init(&phase.running.traps,&directory)!=CS_TRAP_OK ||
        cs_trap_set(&phase.running.traps,0x195,CS_S1_INIT_RESOURCES_TOKEN)!=CS_TRAP_OK ||
        cs_trap_set(&phase.running.traps,0x1a0,CS_S1_GET_RESOURCE_TOKEN)!=CS_TRAP_OK ||
        cs_trap_set(&phase.running.traps,0x1a3,CS_S1_RELEASE_RESOURCE_TOKEN)!=CS_TRAP_OK ||
        cs_trap_set(&phase.running.traps,0x192,CS_S1_DETACH_RESOURCE_TOKEN)!=CS_TRAP_OK ||
        cs_trap_set(&phase.running.traps,0x0fe,CS_S1_INIT_FONTS_TOKEN)!=CS_TRAP_OK ||
        cs_trap_set(&phase.running.traps,0x1c9,CS_S1_SYS_ERROR_TOKEN)!=CS_TRAP_OK ||
        cs_trap_set(&phase.running.traps,0,CS_S1_STARTUP_OPEN_TOKEN)!=CS_TRAP_OK ||
        cs_trap_set(&phase.running.traps,0x0a,CS_S1_STARTUP_OPEN_RF_TOKEN)!=CS_TRAP_OK ||
        cs_trap_set(&phase.running.traps,0x11,CS_S1_STARTUP_GET_EOF_TOKEN)!=CS_TRAP_OK ||
        cs_trap_set(&phase.running.traps,0x01,CS_S1_STARTUP_CLOSE_TOKEN)!=CS_TRAP_OK ||
        cs_trap_set(&phase.running.traps,0x1e,CS_S1_STARTUP_NEW_PTR_TOKEN)!=CS_TRAP_OK ||
        cs_trap_set(&phase.running.traps,0x22,CS_S1_STARTUP_NEW_HANDLE_TOKEN)!=CS_TRAP_OK ||
        cs_trap_set(&phase.running.traps,0x2c,CS_S1_STARTUP_INIT_APPL_ZONE_TOKEN)!=CS_TRAP_OK ||
        cs_trap_set(&phase.running.traps,0x4f,CS_S1_STARTUP_RDRVR_INSTALL_TOKEN)!=CS_TRAP_OK ||
        cs_trap_set(&phase.running.traps,0x4c,CS_S1_STARTUP_COMPACT_MEM_TOKEN)!=CS_TRAP_OK ||
        cs_trap_set(&phase.running.traps,0x0c,CS_S1_STARTUP_GET_FILE_INFO_TOKEN)!=CS_TRAP_OK ||
        cs_trap_set(&phase.running.traps,0x57,CS_S1_SET_APPL_BASE_TOKEN)!=CS_TRAP_OK ||
        cs_trap_set(&phase.running.traps,15,CS_S1_STARTUP_MOUNT_VOL_TOKEN)!=CS_TRAP_OK ||
        cs_trap_set(&phase.running.traps,0x2e,CS_S1_STARTUP_BLOCK_MOVE_TOKEN)!=CS_TRAP_OK ||
        cs_trap_set(&phase.running.traps,0x52,CS_S1_HIDE_CURSOR_TOKEN)!=CS_TRAP_OK ||
        cs_trap_set(&phase.running.traps,0x53,CS_S1_SHOW_CURSOR_TOKEN)!=CS_TRAP_OK)fail(0xd1);
    cs_startup_heap_init(&phase.running.heap);
    phase.running.online_vcb=0;
    uint8_t *state=(uint8_t *)&phase.running.patches;
    for(unsigned i=0;i<sizeof phase.running.patches;++i)state[i]=0;
    cpu.pc=0x8002;cpu.a[0]=0x8000;cpu.a[7]=0x7800;cpu.sr=0x2700;
    for(;;)
        if(cs_s1_banked_get_file_info_step(&backend,&phase.running.traps,&cpu,&report,&stack,&guard,
                &phase.running.patches,cs_pc286_startup_new_ptr,cs_pc286_startup_mount_vol,
                cs_pc286_startup_block_move,cs_pc286_startup_open,cs_pc286_init_resources,
                cs_pc286_get_resource,cs_pc286_init_fonts,cs_pc286_sys_error)!=CS_M68K_OK)fail(0xd2);
}
