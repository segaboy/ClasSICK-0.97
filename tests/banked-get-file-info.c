/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. Original synthetic conformance fixtures. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../personality/system1/banked-services.h"
/* SPEC-0167 GetFileInfo ($A00C, by name) through the 286 banked dispatcher: only the GetFileInfo profile admits the
 * word, it reaches the file callback (not the allocation callback) through trap slot 0x0c, RAM patches take priority,
 * every earlier service keeps reaching its own callback under the profile, and every refusal must change nothing. */
static unsigned checks;
#define REQUIRE(x) do {++checks;if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);exit(1);}} while(0)
enum {BASE=0x1000,RAM=0x400,TOKEN_BYTES=4,STACK_TOP=0x1400,ARG=0x13f0};
typedef struct {uint8_t *ram;unsigned invalid;} context;
typedef struct {unsigned deny;} policy;
typedef struct {
    context memory;policy policy;cs_m68k_transfer_backend backend;cs_trap_gateway gateway;
    cs_trap_frame frame;cs_m68k_bus_report report;cs_m68k_stack_limits limits;cs_m68k_guard guard;
    cs_s1_patch_state patch;uint8_t ram[RAM];
} fixture;
static struct {unsigned calls,which;uint32_t result,a7,pc;uint16_t word;cs_m68k_result outcome;uint8_t *ram;} seen;
static int in_ram(uint32_t at,unsigned bytes)
{return bytes && at>=BASE && bytes<=RAM && at-BASE<=RAM-bytes;}
static cs_guest_result validate(const void *p){return ((const context *)p)->invalid?CS_GUEST_MAP:CS_GUEST_OK;}
static cs_guest_result span(const void *p,uint32_t at,uint32_t bytes,uint32_t access)
{
    (void)access;
    if(validate(p)!=CS_GUEST_OK)return CS_GUEST_MAP;
    if(in_ram(at,bytes))return CS_GUEST_OK;
    return CS_GUEST_ADDRESS;
}
static cs_guest_result read_value(const void *p,uint32_t at,unsigned width,uint32_t access,uint32_t *out)
{
    const context *c=p;cs_guest_result r=span(p,at,width,access);uint32_t value=0;
    if(r!=CS_GUEST_OK)return r;
    if(width!=1u && (at&1u)!=0)return CS_GUEST_ADDRESS;
    for(unsigned i=0;i<width;++i)
        value=(value<<8)|c->ram[at-BASE+i];
    *out=value;return CS_GUEST_OK;
}
static cs_guest_result write_bytes(const void *p,uint32_t at,unsigned count,const uint8_t *bytes)
{
    const context *c=p;cs_guest_result r=span(p,at,count,2);
    if(r!=CS_GUEST_OK)return r;
    for(unsigned i=0;i<count;++i)c->ram[at-BASE+i]=bytes[i];
    return CS_GUEST_OK;
}
static cs_guest_result write_value(const void *p,uint32_t at,unsigned width,uint32_t value)
{
    uint8_t bytes[4];for(unsigned i=0;i<width;++i)bytes[i]=(uint8_t)(value>>((width-1u-i)*8u));
    return write_bytes(p,at,width,bytes);
}
static int guard(const void *p,const cs_m68k_guard_event *e)
{
    const policy *q=p;
    if(q->deny==1u && e->kind==CS_M68K_GUARD_OPCODE)return 0;
    if(q->deny==2u && e->kind==CS_M68K_GUARD_INSTRUCTION)return 0;
    if(q->deny==3u && e->kind==CS_M68K_GUARD_WRITE)return 0;
    if(q->deny==4u && e->kind==CS_M68K_GUARD_COMMIT)return 0;
    return 1;
}
static void put16(uint8_t *at,unsigned v){at[0]=(uint8_t)(v>>8);at[1]=(uint8_t)v;}
static void put32(uint8_t *at,uint32_t v){for(unsigned i=0;i<4u;++i)at[i]=(uint8_t)(v>>((3u-i)*8u));}
static uint32_t get32(const uint8_t *at){return (uint32_t)at[0]<<24|(uint32_t)at[1]<<16|(uint32_t)at[2]<<8|at[3];}
static uint8_t *at(fixture *f,uint32_t address){return f->ram+(address-BASE);}
/* The stand-ins for the native callbacks follow the contract the 286 callbacks implement: `result` is the
 * address just past the call's own scratch return slot, the stack is left exactly as found, and the next
 * instruction is the one after the trap word. Each records which callback position was reached. */
static cs_m68k_result native_as(unsigned which,const cs_trap_frame *before,cs_trap_frame *next,cs_m68k_bus_report *report,
    uint32_t result)
{
    ++seen.calls;seen.which=which;seen.result=result;seen.a7=before->a[7];seen.pc=before->pc;seen.word=report->cpu.word;
    if(seen.outcome!=CS_M68K_OK)return seen.outcome;
    next->pc=before->pc+2u;
    return CS_M68K_OK;
}
#define STAND(name,index) static cs_m68k_result name(const cs_trap_frame *b,cs_trap_frame *n,cs_m68k_bus_report *r, \
    uint32_t s,const cs_m68k_guard *g){(void)g;return native_as(index,b,n,r,s);}
STAND(cb_newptr,0u) STAND(cb_mount,1u) STAND(cb_move,2u) STAND(cb_file,3u)
STAND(cb_init_resources,4u) STAND(cb_get_resource,5u) STAND(cb_init_fonts,6u) STAND(cb_sys_error,7u)
static void init(fixture *f,unsigned word)
{
    memset(f,0,sizeof *f);memset(f->ram,0x69,sizeof f->ram);seen.which=99;
    f->memory.ram=f->ram;seen.ram=f->ram;seen.calls=0;seen.word=0;seen.outcome=CS_M68K_OK;
    f->backend.scalar.context=&f->memory;f->backend.scalar.context_bytes=sizeof f->memory;
    f->backend.scalar.validate=validate;f->backend.scalar.span=span;f->backend.scalar.read=read_value;
    f->backend.scalar.write=write_value;f->backend.write_bytes=write_bytes;
    cs_trap_config config={0x400000,BASE,BASE+0x200,0x400000,0x400002,0x400020};
    REQUIRE(cs_trap_init(&f->gateway,&config)==CS_TRAP_OK);
    for(unsigned i=0;i<CS_TRAP_ENTRIES;++i)f->gateway.entries[i]=0x400100u+i*2u;
    f->gateway.entries[CS_TRAP_GET]=config.get_token;f->gateway.entries[CS_TRAP_SET]=config.set_token;
    f->gateway.entries[0x1e]=CS_S1_STARTUP_NEW_PTR_TOKEN;
    f->gateway.entries[0x22]=CS_S1_STARTUP_NEW_HANDLE_TOKEN;
    f->gateway.entries[0x2c]=CS_S1_STARTUP_INIT_APPL_ZONE_TOKEN;
    f->gateway.entries[0x4c]=CS_S1_STARTUP_COMPACT_MEM_TOKEN;
    f->gateway.entries[0x0c]=CS_S1_STARTUP_GET_FILE_INFO_TOKEN;
    for(unsigned i=0;i<8u;++i){f->frame.d[i]=0x12340000u+i;f->frame.a[i]=0x87650000u+i;}
    f->frame.pc=BASE;f->frame.a[7]=ARG;f->frame.sr=0x271f;
    f->limits.base=BASE+0x200;f->limits.size=0x200;
    f->guard.check=guard;f->guard.context=&f->policy;f->guard.context_bytes=sizeof f->policy;
    put16(at(f,BASE),word);put16(at(f,BASE+2),0x4e71);
    put32(at(f,ARG),0x5a5a1234u);
}
/* The GetFileInfo profile (the only one with the word) receives the callback in the file position. */
typedef cs_m68k_result (*profile_fn)(const cs_m68k_transfer_backend *,cs_trap_gateway *,cs_trap_frame *,
    cs_m68k_bus_report *,const cs_m68k_stack_limits *,const cs_m68k_guard *,cs_s1_patch_state *,
    cs_s1_startup_service_fn,cs_s1_startup_service_fn,cs_s1_startup_service_fn,cs_s1_startup_service_fn,
    cs_s1_startup_service_fn,cs_s1_startup_service_fn,cs_s1_startup_service_fn,cs_s1_startup_service_fn);
static cs_m68k_result step_with(fixture *f,profile_fn profile)
{
    return profile(&f->backend,&f->gateway,&f->frame,&f->report,&f->limits,&f->guard,&f->patch,
        cb_newptr,cb_mount,cb_move,cb_file,cb_init_resources,cb_get_resource,cb_init_fonts,cb_sys_error);
}
static cs_m68k_result step(fixture *f){return step_with(f,cs_s1_banked_get_file_info_step);}
typedef struct {cs_trap_frame frame;cs_trap_gateway gateway;cs_s1_patch_state patch;uint8_t ram[RAM];} saved;
static void snapshot(const fixture *f,saved *s)
{s->frame=f->frame;s->gateway=f->gateway;s->patch=f->patch;memcpy(s->ram,f->ram,RAM);}
static void unchanged(const fixture *f,const saved *s)
{
    REQUIRE(!memcmp(&s->frame,&f->frame,sizeof s->frame));REQUIRE(!memcmp(&s->gateway,&f->gateway,sizeof s->gateway));
    REQUIRE(!memcmp(&s->patch,&f->patch,sizeof s->patch));REQUIRE(!memcmp(s->ram,f->ram,RAM));
}
static void other_registers_kept_sr(const fixture *f,uint16_t sr)
{
    for(unsigned i=0;i<7u;++i)REQUIRE(f->frame.a[i]==0x87650000u+i);
    for(unsigned i=0;i<8u;++i)REQUIRE(f->frame.d[i]==0x12340000u+i);
    REQUIRE(f->frame.sr==sr);
}
/* The stand-in callback leaves SR as found; a patch's return publishes the flags of a word test of D0 (zero: Z). */
static void other_registers_kept(const fixture *f){other_registers_kept_sr(f,0x271f);}
static void constants(void)
{
    REQUIRE(CS_S1_STARTUP_GET_FILE_INFO_TOKEN==UINT32_C(0x400044));
    /* The token has no thunk bytes: it is distinct from every other published token. */
    static const uint32_t others[]={CS_S1_STARTUP_NEW_PTR_TOKEN,CS_S1_STARTUP_MOUNT_VOL_TOKEN,CS_S1_STARTUP_BLOCK_MOVE_TOKEN,
        CS_S1_STARTUP_OPEN_TOKEN,CS_S1_STARTUP_OPEN_RF_TOKEN,CS_S1_STARTUP_GET_EOF_TOKEN,CS_S1_STARTUP_CLOSE_TOKEN,
        CS_S1_INIT_RESOURCES_TOKEN,CS_S1_SET_APPL_BASE_TOKEN,CS_S1_GET_RESOURCE_TOKEN,CS_S1_INIT_FONTS_TOKEN,
        CS_S1_SYS_ERROR_TOKEN,CS_S1_STARTUP_NEW_HANDLE_TOKEN,CS_S1_STARTUP_INIT_APPL_ZONE_TOKEN,
        CS_S1_STARTUP_RDRVR_INSTALL_TOKEN,CS_S1_RELEASE_RESOURCE_TOKEN,CS_S1_DETACH_RESOURCE_TOKEN,
        CS_S1_STARTUP_COMPACT_MEM_TOKEN};
    for(unsigned i=0;i<sizeof others/sizeof others[0];++i)REQUIRE(CS_S1_STARTUP_GET_FILE_INFO_TOKEN!=others[i]);
    REQUIRE(CS_S1_STARTUP_GET_FILE_INFO_TOKEN>=CS_S1_STARTUP_COMPACT_MEM_TOKEN+2u);
}
static void native_calls(void)
{
    fixture f;saved s;
    /* The word reaches the file callback, through slot 0x0c and its token, with the six scratch bytes below the
     * caller's stack top and nothing else touched. */
    init(&f,0xa00c);
    REQUIRE(step(&f)==CS_M68K_OK);
    REQUIRE(seen.calls==1 && seen.which==3u && seen.word==0xa00c && seen.result==ARG-6u && seen.a7==ARG && seen.pc==BASE);
    REQUIRE(f.frame.pc==BASE+2u && f.frame.a[7]==ARG && get32(at(&f,ARG))==0x5a5a1234u);
    REQUIRE(f.report.cpu.service_called==1 && f.report.cpu.service.target==CS_S1_STARTUP_GET_FILE_INFO_TOKEN);
    other_registers_kept(&f);REQUIRE(f.patch.depth==0);
    /* The other trap-word flavours of the same slot, and the neighbouring slots, are not GetFileInfo. */
    static const unsigned others[]={0xa20c,0xa40c,0xa60c,0xa80c,0xac0c,0xa10c,0xa00d,0xa00b,0xa40d,0xa00e,0xa80d};
    for(unsigned i=0;i<sizeof others/sizeof others[0];++i){
        init(&f,others[i]);snapshot(&f,&s);
        REQUIRE(step(&f)!=CS_M68K_OK && seen.calls==0);unchanged(&f,&s);
    }
    /* A word whose slot holds another service's token is not served natively, and the GetFileInfo token in another
     * word's slot does not serve that word. */
    init(&f,0xa00c);f.gateway.entries[0x0c]=CS_S1_STARTUP_OPEN_TOKEN;snapshot(&f,&s);
    REQUIRE(step(&f)!=CS_M68K_OK && seen.calls==0);unchanged(&f,&s);
    init(&f,0xa00c);f.gateway.entries[0x0c]=CS_S1_STARTUP_COMPACT_MEM_TOKEN;snapshot(&f,&s);
    REQUIRE(step(&f)!=CS_M68K_OK && seen.calls==0);unchanged(&f,&s);
    init(&f,0xa000);f.gateway.entries[0x00]=CS_S1_STARTUP_GET_FILE_INFO_TOKEN;snapshot(&f,&s);
    REQUIRE(step(&f)!=CS_M68K_OK && seen.calls==0);unchanged(&f,&s);
    init(&f,0xa04c);f.gateway.entries[0x4c]=CS_S1_STARTUP_GET_FILE_INFO_TOKEN;snapshot(&f,&s);
    REQUIRE(step(&f)!=CS_M68K_OK && seen.calls==0);unchanged(&f,&s);
}
static void earlier_words_still_served(void)
{
    /* The profile is a superset: every earlier service reaches its own callback position. */
    fixture f;
    static const struct {unsigned word,slot;uint32_t token;unsigned which;} services[]={
        {0xa11e,0x1e,CS_S1_STARTUP_NEW_PTR_TOKEN,0},{0xa31e,0x1e,CS_S1_STARTUP_NEW_PTR_TOKEN,0},
        {0xa51e,0x1e,CS_S1_STARTUP_NEW_PTR_TOKEN,0},{0xa71e,0x1e,CS_S1_STARTUP_NEW_PTR_TOKEN,0},
        {0xa122,0x22,CS_S1_STARTUP_NEW_HANDLE_TOKEN,0},{0xa322,0x22,CS_S1_STARTUP_NEW_HANDLE_TOKEN,0},
        {0xa522,0x22,CS_S1_STARTUP_NEW_HANDLE_TOKEN,0},{0xa722,0x22,CS_S1_STARTUP_NEW_HANDLE_TOKEN,0},
        {0xa02c,0x2c,CS_S1_STARTUP_INIT_APPL_ZONE_TOKEN,0},{0xa04f,0x4f,CS_S1_STARTUP_RDRVR_INSTALL_TOKEN,0},
        {0xa04c,0x4c,CS_S1_STARTUP_COMPACT_MEM_TOKEN,0},{0xa44c,0x4c,CS_S1_STARTUP_COMPACT_MEM_TOKEN,0},
        {0xa00f,0x0f,CS_S1_STARTUP_MOUNT_VOL_TOKEN,1},{0xa02e,0x2e,CS_S1_STARTUP_BLOCK_MOVE_TOKEN,2},
        {0xa000,0x00,CS_S1_STARTUP_OPEN_TOKEN,3},{0xa00a,0x0a,CS_S1_STARTUP_OPEN_RF_TOKEN,3},
        {0xa011,0x11,CS_S1_STARTUP_GET_EOF_TOKEN,3},{0xa001,0x01,CS_S1_STARTUP_CLOSE_TOKEN,3}};
    for(unsigned i=0;i<sizeof services/sizeof services[0];++i){
        init(&f,services[i].word);f.gateway.entries[services[i].slot]=services[i].token;
        REQUIRE(step(&f)==CS_M68K_OK && seen.calls==1 && seen.word==services[i].word && seen.which==services[i].which);
        REQUIRE(f.frame.pc==BASE+2u);other_registers_kept(&f);
    }
}
static void patched_call(void)
{
    /* A RAM routine on slot 0x0c owns the word; with no arguments to pop, its RTS returns directly. */
    static const uint8_t returns[]={0x4e,0x75};
    fixture f;
    init(&f,0xa00c);memcpy(at(&f,BASE+0x100),returns,sizeof returns);f.gateway.entries[0x0c]=BASE+0x100;
    REQUIRE(step(&f)==CS_M68K_OK && f.patch.depth==1 && f.frame.pc==BASE+0x100u && f.frame.a[7]==ARG-4u);
    REQUIRE(get32(at(&f,ARG-4))==BASE+2u && seen.calls==0 && f.report.cpu.service.target==BASE+0x100u);
    REQUIRE(step(&f)==CS_M68K_OK);
    REQUIRE(f.patch.depth==0 && f.frame.pc==BASE+2u && f.frame.a[7]==ARG && get32(at(&f,ARG))==0x5a5a1234u);
    REQUIRE(seen.calls==0);other_registers_kept_sr(&f,0x2714);
    /* A patch on another service's slot does not take over GetFileInfo. */
    init(&f,0xa00c);f.gateway.entries[0x00]=BASE+0x100;f.gateway.entries[0x0a]=BASE+0x100;f.gateway.entries[0x4c]=BASE+0x100;
    REQUIRE(step(&f)==CS_M68K_OK && seen.calls==1 && seen.which==3u && f.patch.depth==0);
    /* And a patch on slot 0x0c leaves Open alone. */
    init(&f,0xa000);f.gateway.entries[0x00]=CS_S1_STARTUP_OPEN_TOKEN;f.gateway.entries[0x0c]=BASE+0x100;
    REQUIRE(step(&f)==CS_M68K_OK && seen.calls==1 && seen.which==3u && f.patch.depth==0);
}
static void refusals(void)
{
    fixture f;saved s;
    /* Every earlier profile refuses the word exactly as before, with nothing called. */
    static const profile_fn earlier[]={cs_s1_banked_new_handle_step,cs_s1_banked_init_appl_zone_step,
        cs_s1_banked_rdrvr_install_step,cs_s1_banked_release_resource_step,cs_s1_banked_detach_resource_step,
        cs_s1_banked_compact_mem_step};
    for(unsigned p=0;p<sizeof earlier/sizeof earlier[0];++p){
        init(&f,0xa00c);snapshot(&f,&s);
        REQUIRE(step_with(&f,earlier[p])==CS_M68K_POLICY);
        REQUIRE(seen.calls==0 && !f.report.cpu.service_called);unchanged(&f,&s);
    }
    /* Directory entries that are neither the token nor a RAM routine. */
    static const uint32_t targets[]={0x400100,0x400000,BASE+0x201,CS_S1_STARTUP_GET_FILE_INFO_TOKEN+2u,
        CS_S1_STARTUP_GET_FILE_INFO_TOKEN-2u,0x2000};
    for(unsigned t=0;t<sizeof targets/sizeof targets[0];++t){
        init(&f,0xa00c);f.gateway.entries[0x0c]=targets[t];snapshot(&f,&s);
        REQUIRE(step(&f)!=CS_M68K_OK);REQUIRE(seen.calls==0);unchanged(&f,&s);
    }
    /* A callback refusal publishes nothing, and so do the guard and memory refusals. */
    for(unsigned outcome=0;outcome<3u;++outcome){
        init(&f,0xa00c);seen.outcome=outcome==0?CS_M68K_SERVICE:outcome==1?CS_M68K_POLICY:CS_M68K_ADDRESS;snapshot(&f,&s);
        REQUIRE(step(&f)==seen.outcome && seen.calls==1);unchanged(&f,&s);
    }
    for(unsigned deny=1;deny<=3u;++deny){
        init(&f,0xa00c);f.policy.deny=deny;snapshot(&f,&s);
        REQUIRE(step(&f)==CS_M68K_POLICY && seen.calls==0);unchanged(&f,&s);
    }
    init(&f,0xa00c);f.memory.invalid=1;snapshot(&f,&s);
    REQUIRE(step(&f)==CS_M68K_ADDRESS && seen.calls==0);unchanged(&f,&s);
    init(&f,0xa00c);f.frame.a[7]=ARG+1u;snapshot(&f,&s);
    REQUIRE(step(&f)!=CS_M68K_OK && seen.calls==0);unchanged(&f,&s);
    /* Too little stack below the caller for the six scratch bytes. */
    init(&f,0xa00c);f.frame.a[7]=0x403u;snapshot(&f,&s);
    REQUIRE(step(&f)!=CS_M68K_OK && seen.calls==0);unchanged(&f,&s);
    /* Missing state or any missing callback is an argument error. */
    REQUIRE(cs_s1_banked_get_file_info_step(&f.backend,&f.gateway,&f.frame,&f.report,&f.limits,&f.guard,0,
        cb_newptr,cb_mount,cb_move,cb_file,cb_init_resources,cb_get_resource,cb_init_fonts,cb_sys_error)==CS_M68K_ARGUMENT);
    REQUIRE(cs_s1_banked_get_file_info_step(&f.backend,&f.gateway,&f.frame,&f.report,&f.limits,&f.guard,&f.patch,
        cb_newptr,cb_mount,cb_move,0,cb_init_resources,cb_get_resource,cb_init_fonts,cb_sys_error)==CS_M68K_ARGUMENT);
    REQUIRE(cs_s1_banked_get_file_info_step(&f.backend,&f.gateway,&f.frame,&f.report,&f.limits,&f.guard,&f.patch,
        cb_newptr,cb_mount,cb_move,cb_file,cb_init_resources,cb_get_resource,cb_init_fonts,0)==CS_M68K_ARGUMENT);
}
int main(void)
{
    constants();native_calls();earlier_words_still_served();patched_call();refusals();
    printf("%u banked GetFileInfo checks passed\n",checks);return 0;
}
