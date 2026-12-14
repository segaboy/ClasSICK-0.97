/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. Original synthetic conformance fixtures. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../personality/system1/banked-services.h"
/* SPEC-0163 A04F (the scope boundary), SPEC-0162 InitApplZone ($A02C) and SPEC-0161 NewHandle ($A122) through the
 * 286 banked dispatcher: only the A04F profile admits A04F, only it and the InitApplZone profile admit A02C, RAM
 * patches take priority, and every refusal must change nothing. */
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
static struct {unsigned calls;uint32_t result,a7,pc;uint16_t word;cs_m68k_result outcome;uint8_t *ram;} seen;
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
/* The stand-in for the native callback follows the contract the 286 callback implements: `result` is the
 * address just past the call's own scratch return slot, the stack is left exactly as found, and the next
 * instruction is the one after the trap word. */
static cs_m68k_result native(const cs_trap_frame *before,cs_trap_frame *next,cs_m68k_bus_report *report,
    uint32_t result,const cs_m68k_guard *g)
{
    (void)g;++seen.calls;seen.result=result;seen.a7=before->a[7];seen.pc=before->pc;seen.word=report->cpu.word;
    if(seen.outcome!=CS_M68K_OK)return seen.outcome;
    next->pc=before->pc+2u;
    return CS_M68K_OK;
}
static cs_m68k_result other(const cs_trap_frame *b,cs_trap_frame *n,cs_m68k_bus_report *r,uint32_t s,const cs_m68k_guard *g)
{(void)b;(void)n;(void)r;(void)s;(void)g;return CS_M68K_POLICY;}
static void init(fixture *f,unsigned word)
{
    memset(f,0,sizeof *f);memset(f->ram,0x69,sizeof f->ram);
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
    f->gateway.entries[0x4f]=CS_S1_STARTUP_RDRVR_INSTALL_TOKEN;
    for(unsigned i=0;i<8u;++i){f->frame.d[i]=0x12340000u+i;f->frame.a[i]=0x87650000u+i;}
    f->frame.pc=BASE;f->frame.a[7]=ARG;f->frame.sr=0x271f;
    f->limits.base=BASE+0x200;f->limits.size=0x200;
    f->guard.check=guard;f->guard.context=&f->policy;f->guard.context_bytes=sizeof f->policy;
    put16(at(f,BASE),word);put16(at(f,BASE+2),0x4e71);
    put32(at(f,ARG),0x5a5a1234u);
}
/* The A04F profile (the only one with all three words) receives the callback in the NewPtr position. */
static cs_m68k_result step(fixture *f)
{
    return cs_s1_banked_rdrvr_install_step(&f->backend,&f->gateway,&f->frame,&f->report,&f->limits,&f->guard,
        &f->patch,native,other,other,other,other,other,other,other);
}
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
    REQUIRE(CS_S1_STARTUP_RDRVR_INSTALL_TOKEN==UINT32_C(0x400038));
    REQUIRE(CS_S1_STARTUP_INIT_APPL_ZONE_TOKEN==UINT32_C(0x400036));
    REQUIRE(CS_S1_STARTUP_NEW_HANDLE_TOKEN==UINT32_C(0x400034));
}
static void native_calls(void)
{
    fixture f;
    /* A04F: the callback sees the trap word and the six scratch bytes below the caller's stack top. */
    init(&f,0xa04f);
    REQUIRE(step(&f)==CS_M68K_OK);
    REQUIRE(seen.calls==1 && seen.word==0xa04f && seen.result==ARG-6u && seen.a7==ARG && seen.pc==BASE);
    REQUIRE(f.frame.pc==BASE+2u && f.frame.a[7]==ARG && get32(at(&f,ARG))==0x5a5a1234u);
    REQUIRE(f.report.cpu.service_called==1 && f.report.cpu.service.target==CS_S1_STARTUP_RDRVR_INSTALL_TOKEN);
    other_registers_kept(&f);REQUIRE(f.patch.depth==0);
    /* InitApplZone is still served in this superset profile. */
    init(&f,0xa02c);
    REQUIRE(step(&f)==CS_M68K_OK);
    REQUIRE(seen.calls==1 && seen.word==0xa02c && seen.result==ARG-6u && seen.a7==ARG && seen.pc==BASE);
    REQUIRE(f.frame.pc==BASE+2u && f.frame.a[7]==ARG && get32(at(&f,ARG))==0x5a5a1234u);
    REQUIRE(f.report.cpu.service_called==1 && f.report.cpu.service.target==CS_S1_STARTUP_INIT_APPL_ZONE_TOKEN);
    other_registers_kept(&f);REQUIRE(f.patch.depth==0);
    /* All four NewHandle words reach the same callback in this profile. */
    static const unsigned handle_words[]={0xa122,0xa322,0xa522,0xa722};
    for(unsigned i=0;i<4u;++i){
        init(&f,handle_words[i]);
        REQUIRE(step(&f)==CS_M68K_OK && seen.calls==1 && seen.word==handle_words[i] && f.frame.pc==BASE+2u);
        REQUIRE(f.report.cpu.service.target==CS_S1_STARTUP_NEW_HANDLE_TOKEN);other_registers_kept(&f);
    }
    /* A word whose slot holds the other service's token is not served natively. */
    saved s;
    init(&f,0xa02c);f.gateway.entries[0x2c]=CS_S1_STARTUP_NEW_HANDLE_TOKEN;snapshot(&f,&s);
    REQUIRE(step(&f)!=CS_M68K_OK && seen.calls==0);unchanged(&f,&s);
    init(&f,0xa122);f.gateway.entries[0x22]=CS_S1_STARTUP_INIT_APPL_ZONE_TOKEN;snapshot(&f,&s);
    REQUIRE(step(&f)!=CS_M68K_OK && seen.calls==0);unchanged(&f,&s);
    init(&f,0xa04f);f.gateway.entries[0x4f]=CS_S1_STARTUP_INIT_APPL_ZONE_TOKEN;snapshot(&f,&s);
    REQUIRE(step(&f)!=CS_M68K_OK && seen.calls==0);unchanged(&f,&s);
    init(&f,0xa02c);f.gateway.entries[0x2c]=CS_S1_STARTUP_RDRVR_INSTALL_TOKEN;snapshot(&f,&s);
    REQUIRE(step(&f)!=CS_M68K_OK && seen.calls==0);unchanged(&f,&s);
}
static void patched_call(void)
{
    /* A RAM routine on slot 0x2c owns the call; with no arguments to pop, its RTS returns directly. */
    static const uint8_t returns[]={0x4e,0x75};
    fixture f;
    init(&f,0xa04f);memcpy(at(&f,BASE+0x100),returns,sizeof returns);f.gateway.entries[0x4f]=BASE+0x100;
    REQUIRE(step(&f)==CS_M68K_OK && f.patch.depth==1 && f.frame.pc==BASE+0x100u && f.frame.a[7]==ARG-4u);
    REQUIRE(get32(at(&f,ARG-4))==BASE+2u && seen.calls==0 && f.report.cpu.service.target==BASE+0x100u);
    REQUIRE(step(&f)==CS_M68K_OK);
    REQUIRE(f.patch.depth==0 && f.frame.pc==BASE+2u && f.frame.a[7]==ARG && get32(at(&f,ARG))==0x5a5a1234u);
    REQUIRE(seen.calls==0);other_registers_kept_sr(&f,0x2714);
    /* A patch on InitApplZone's slot does not take over A04F, nor the reverse. */
    init(&f,0xa04f);f.gateway.entries[0x2c]=BASE+0x100;
    REQUIRE(step(&f)==CS_M68K_OK && seen.calls==1 && f.patch.depth==0);
    init(&f,0xa02c);f.gateway.entries[0x4f]=BASE+0x100;
    REQUIRE(step(&f)==CS_M68K_OK && seen.calls==1 && f.patch.depth==0);
}
static void refusals(void)
{
    fixture f;saved s;
    /* The InitApplZone profile (the one below this) refuses A04F exactly as before, and so does every other. */
    init(&f,0xa04f);snapshot(&f,&s);
    REQUIRE(cs_s1_banked_init_appl_zone_step(&f.backend,&f.gateway,&f.frame,&f.report,&f.limits,&f.guard,&f.patch,
        native,other,other,other,other,other,other,other)==CS_M68K_POLICY);
    REQUIRE(seen.calls==0 && !f.report.cpu.service_called);unchanged(&f,&s);
    init(&f,0xa04f);snapshot(&f,&s);
    REQUIRE(cs_s1_banked_new_handle_step(&f.backend,&f.gateway,&f.frame,&f.report,&f.limits,&f.guard,&f.patch,
        native,other,other,other,other,other,other,other)==CS_M68K_POLICY);
    REQUIRE(seen.calls==0 && !f.report.cpu.service_called);unchanged(&f,&s);
    init(&f,0xa04f);snapshot(&f,&s);
    REQUIRE(cs_s1_banked_sys_error_step(&f.backend,&f.gateway,&f.frame,&f.report,&f.limits,&f.guard,&f.patch,
        native,other,other,other,other,other,other,other)==CS_M68K_POLICY);
    REQUIRE(seen.calls==0 && !f.report.cpu.service_called);unchanged(&f,&s);
    /* Every other profile refuses InitApplZone exactly as before, and the NewHandle-only profile refuses it too. */
    init(&f,0xa02c);snapshot(&f,&s);
    REQUIRE(cs_s1_banked_new_handle_step(&f.backend,&f.gateway,&f.frame,&f.report,&f.limits,&f.guard,&f.patch,
        native,other,other,other,other,other,other,other)==CS_M68K_POLICY);
    REQUIRE(seen.calls==0 && !f.report.cpu.service_called);unchanged(&f,&s);
    init(&f,0xa02c);snapshot(&f,&s);
    REQUIRE(cs_s1_banked_sys_error_step(&f.backend,&f.gateway,&f.frame,&f.report,&f.limits,&f.guard,&f.patch,
        native,other,other,other,other,other,other,other)==CS_M68K_POLICY);
    REQUIRE(seen.calls==0 && !f.report.cpu.service_called);unchanged(&f,&s);
    init(&f,0xa02c);snapshot(&f,&s);
    REQUIRE(cs_s1_banked_get_resource_step(&f.backend,&f.gateway,&f.frame,&f.report,&f.limits,&f.guard,&f.patch,
        native,other,other,other,other,other)==CS_M68K_POLICY);
    REQUIRE(seen.calls==0 && !f.report.cpu.service_called);unchanged(&f,&s);
    /* The profiles without handles refuse NewHandle too. */
    init(&f,0xa122);snapshot(&f,&s);
    REQUIRE(cs_s1_banked_sys_error_step(&f.backend,&f.gateway,&f.frame,&f.report,&f.limits,&f.guard,&f.patch,
        native,other,other,other,other,other,other,other)==CS_M68K_POLICY);
    REQUIRE(seen.calls==0);unchanged(&f,&s);
    /* The NewHandle profile still serves its own word. */
    init(&f,0xa122);
    REQUIRE(cs_s1_banked_new_handle_step(&f.backend,&f.gateway,&f.frame,&f.report,&f.limits,&f.guard,&f.patch,
        native,other,other,other,other,other,other,other)==CS_M68K_OK && seen.calls==1);
    /* The InitApplZone profile still serves its own word. */
    init(&f,0xa02c);
    REQUIRE(cs_s1_banked_init_appl_zone_step(&f.backend,&f.gateway,&f.frame,&f.report,&f.limits,&f.guard,&f.patch,
        native,other,other,other,other,other,other,other)==CS_M68K_OK && seen.calls==1);
    /* Directory entries that are neither the token nor a RAM routine. */
    static const uint32_t targets[]={0x400100,0x400000,BASE+0x201,CS_S1_STARTUP_RDRVR_INSTALL_TOKEN+2u,0x2000};
    for(unsigned i=0;i<sizeof targets/sizeof targets[0];++i){
        init(&f,0xa04f);f.gateway.entries[0x4f]=targets[i];snapshot(&f,&s);
        REQUIRE(step(&f)!=CS_M68K_OK);REQUIRE(seen.calls==0);unchanged(&f,&s);
    }
    /* A callback refusal publishes nothing, and so do the guard and memory refusals. */
    for(unsigned outcome=0;outcome<3u;++outcome){
        init(&f,0xa04f);seen.outcome=outcome==0?CS_M68K_SERVICE:outcome==1?CS_M68K_POLICY:CS_M68K_ADDRESS;snapshot(&f,&s);
        REQUIRE(step(&f)==seen.outcome && seen.calls==1);unchanged(&f,&s);
    }
    for(unsigned deny=1;deny<=3u;++deny){
        init(&f,0xa04f);f.policy.deny=deny;snapshot(&f,&s);
        REQUIRE(step(&f)==CS_M68K_POLICY && seen.calls==0);unchanged(&f,&s);
    }
    init(&f,0xa04f);f.memory.invalid=1;snapshot(&f,&s);
    REQUIRE(step(&f)==CS_M68K_ADDRESS && seen.calls==0);unchanged(&f,&s);
    init(&f,0xa04f);f.frame.a[7]=ARG+1u;snapshot(&f,&s);
    REQUIRE(step(&f)!=CS_M68K_OK && seen.calls==0);unchanged(&f,&s);
    /* Too little stack below the caller for the six scratch bytes. */
    init(&f,0xa04f);f.frame.a[7]=0x403u;snapshot(&f,&s);
    REQUIRE(step(&f)!=CS_M68K_OK && seen.calls==0);unchanged(&f,&s);
    REQUIRE(cs_s1_banked_rdrvr_install_step(&f.backend,&f.gateway,&f.frame,&f.report,&f.limits,&f.guard,0,
        native,other,other,other,other,other,other,other)==CS_M68K_ARGUMENT);
    REQUIRE(cs_s1_banked_rdrvr_install_step(&f.backend,&f.gateway,&f.frame,&f.report,&f.limits,&f.guard,&f.patch,
        0,other,other,other,other,other,other,other)==CS_M68K_ARGUMENT);
    REQUIRE(cs_s1_banked_rdrvr_install_step(&f.backend,&f.gateway,&f.frame,&f.report,&f.limits,&f.guard,&f.patch,
        native,other,other,other,other,other,other,0)==CS_M68K_ARGUMENT);
}
int main(void)
{
    constants();native_calls();patched_call();refusals();
    printf("%u banked A04F checks passed\n",checks);return 0;
}
