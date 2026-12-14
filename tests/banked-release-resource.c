/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. Original synthetic conformance fixtures. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../personality/system1/banked-services.h"
/* SPEC-0164 ReleaseResource ($A9A3) through the 286 banked dispatcher: trap-word and token calls, RAM patches that pop
 * their own Pascal argument, the profile that admits the word, and every refusal that must change nothing. */
static unsigned checks;
#define REQUIRE(x) do {++checks;if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);exit(1);}} while(0)
enum {BASE=0x1000,RAM=0x400,TOKEN_BYTES=4,STACK_TOP=0x1400,ARG=0x13f0,HANDLE=0x1100};
typedef struct {uint8_t *ram;unsigned invalid;} context;
typedef struct {unsigned deny;} policy;
typedef struct {
    context memory;policy policy;cs_m68k_transfer_backend backend;cs_trap_gateway gateway;
    cs_trap_frame frame;cs_m68k_bus_report report;cs_m68k_stack_limits limits;cs_m68k_guard guard;
    cs_s1_patch_state patch;uint8_t ram[RAM];
} fixture;
static const uint8_t release_entry[TOKEN_BYTES]={0xa9,0xa3,0x4e,0x75},get_entry[TOKEN_BYTES]={0xa9,0xa0,0x4e,0x75};
static struct {unsigned calls;uint32_t result,a7,pc,handle;cs_m68k_result outcome;uint8_t *ram;} seen;
static int in_token(uint32_t token,uint32_t at,unsigned bytes)
{return at>=token && bytes<=TOKEN_BYTES && at-token<=TOKEN_BYTES-bytes;}
static int in_any_token(uint32_t at,unsigned bytes)
{return in_token(CS_S1_RELEASE_RESOURCE_TOKEN,at,bytes) || in_token(CS_S1_GET_RESOURCE_TOKEN,at,bytes);}
static int in_ram(uint32_t at,unsigned bytes)
{return bytes && at>=BASE && bytes<=RAM && at-BASE<=RAM-bytes;}
static cs_guest_result validate(const void *p){return ((const context *)p)->invalid?CS_GUEST_MAP:CS_GUEST_OK;}
static cs_guest_result span(const void *p,uint32_t at,uint32_t bytes,uint32_t access)
{
    if(validate(p)!=CS_GUEST_OK)return CS_GUEST_MAP;
    if(in_ram(at,bytes))return CS_GUEST_OK;
    if(in_any_token(at,bytes))return (access&2u)?CS_GUEST_PERMISSION:CS_GUEST_OK;
    return CS_GUEST_ADDRESS;
}
static cs_guest_result read_value(const void *p,uint32_t at,unsigned width,uint32_t access,uint32_t *out)
{
    const context *c=p;cs_guest_result r=span(p,at,width,access);uint32_t value=0;
    if(r!=CS_GUEST_OK)return r;
    if(width!=1u && (at&1u)!=0)return CS_GUEST_ADDRESS;
    for(unsigned i=0;i<width;++i){
        if(in_token(CS_S1_RELEASE_RESOURCE_TOKEN,at,width))value=(value<<8)|release_entry[at-CS_S1_RELEASE_RESOURCE_TOKEN+i];
        else if(in_token(CS_S1_GET_RESOURCE_TOKEN,at,width))value=(value<<8)|get_entry[at-CS_S1_GET_RESOURCE_TOKEN+i];
        else value=(value<<8)|c->ram[at-BASE+i];
    }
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
    return 1;
}
static void put16(uint8_t *at,unsigned v){at[0]=(uint8_t)(v>>8);at[1]=(uint8_t)v;}
static void put32(uint8_t *at,uint32_t v){for(unsigned i=0;i<4u;++i)at[i]=(uint8_t)(v>>((3u-i)*8u));}
static uint32_t get32(const uint8_t *at){return (uint32_t)at[0]<<24|(uint32_t)at[1]<<16|(uint32_t)at[2]<<8|at[3];}
static uint8_t *at(fixture *f,uint32_t address){return f->ram+(address-BASE);}
/* The stand-in for the native callback follows the contract the 286 callback implements: it receives the address of
 * the handle argument, pops it, and (for a saved-entry call) moves the return PC up over it. */
static cs_m68k_result native(const cs_trap_frame *before,cs_trap_frame *next,cs_m68k_bus_report *report,
    uint32_t result,const cs_m68k_guard *g)
{
    (void)report;(void)g;++seen.calls;seen.result=result;seen.a7=before->a[7];seen.pc=before->pc;
    seen.handle=get32(seen.ram+(result-BASE));
    if(seen.outcome!=CS_M68K_OK)return seen.outcome;
    next->pc=before->pc+2u;next->a[7]=before->a[7]+4u;
    if(before->pc==CS_S1_RELEASE_RESOURCE_TOKEN)put32(seen.ram+(before->a[7]+4u-BASE),get32(seen.ram+(before->a[7]-BASE)));
    return CS_M68K_OK;
}
static cs_m68k_result other(const cs_trap_frame *b,cs_trap_frame *n,cs_m68k_bus_report *r,uint32_t s,const cs_m68k_guard *g)
{(void)b;(void)n;(void)r;(void)s;(void)g;return CS_M68K_POLICY;}
static void init(fixture *f)
{
    memset(f,0,sizeof *f);memset(f->ram,0x69,sizeof f->ram);
    f->memory.ram=f->ram;seen.ram=f->ram;seen.calls=0;seen.outcome=CS_M68K_OK;
    f->backend.scalar.context=&f->memory;f->backend.scalar.context_bytes=sizeof f->memory;
    f->backend.scalar.validate=validate;f->backend.scalar.span=span;f->backend.scalar.read=read_value;
    f->backend.scalar.write=write_value;f->backend.write_bytes=write_bytes;
    cs_trap_config config={0x400000,BASE,BASE+0x200,0x400000,0x400002,0x400020};
    REQUIRE(cs_trap_init(&f->gateway,&config)==CS_TRAP_OK);
    for(unsigned i=0;i<CS_TRAP_ENTRIES;++i)f->gateway.entries[i]=0x400100u+i*2u;
    f->gateway.entries[CS_TRAP_GET]=config.get_token;f->gateway.entries[CS_TRAP_SET]=config.set_token;
    f->gateway.entries[0x1a3]=CS_S1_RELEASE_RESOURCE_TOKEN;f->gateway.entries[0x1a0]=CS_S1_GET_RESOURCE_TOKEN;
    for(unsigned i=0;i<8u;++i){f->frame.d[i]=0x12340000u+i;f->frame.a[i]=0x87650000u+i;}
    f->frame.pc=BASE;f->frame.a[7]=ARG;f->frame.sr=0x271f;
    f->limits.base=BASE+0x200;f->limits.size=0x200;
    f->guard.check=guard;f->guard.context=&f->policy;f->guard.context_bytes=sizeof f->policy;
    put16(at(f,BASE),0xa9a3);put16(at(f,BASE+2),0x4e71);
    /* Trap-word frame at ARG: the handle. */
    put32(at(f,ARG),HANDLE);
}
static cs_m68k_result step_with(fixture *f,cs_m68k_result (*profile)(const cs_m68k_transfer_backend *,cs_trap_gateway *,
    cs_trap_frame *,cs_m68k_bus_report *,const cs_m68k_stack_limits *,const cs_m68k_guard *,cs_s1_patch_state *,
    cs_s1_startup_service_fn,cs_s1_startup_service_fn,cs_s1_startup_service_fn,cs_s1_startup_service_fn,
    cs_s1_startup_service_fn,cs_s1_startup_service_fn,cs_s1_startup_service_fn,cs_s1_startup_service_fn))
{
    return profile(&f->backend,&f->gateway,&f->frame,&f->report,&f->limits,&f->guard,&f->patch,
        other,other,other,other,other,native,other,other);
}
static cs_m68k_result step(fixture *f){return step_with(f,cs_s1_banked_release_resource_step);}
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
static void other_registers_kept(const fixture *f){other_registers_kept_sr(f,0x271f);}
static void trap_word_call(void)
{
    fixture f;init(&f);
    REQUIRE(step(&f)==CS_M68K_OK);
    REQUIRE(seen.calls==1 && seen.result==ARG && seen.a7==ARG && seen.pc==BASE && seen.handle==HANDLE);
    REQUIRE(f.frame.pc==BASE+2u && f.frame.a[7]==ARG+4u);
    REQUIRE(f.report.cpu.service_called==1 && f.report.cpu.service.target==CS_S1_RELEASE_RESOURCE_TOKEN);
    other_registers_kept(&f);REQUIRE(f.patch.depth==0);
}
static void token_call(void)
{
    fixture f;init(&f);
    /* A saved-entry call: return PC, then the handle; the entry is A9A3 then RTS. */
    put32(at(&f,ARG),BASE+2u);put32(at(&f,ARG+4),HANDLE);
    f.frame.pc=CS_S1_RELEASE_RESOURCE_TOKEN;
    REQUIRE(step(&f)==CS_M68K_OK);
    REQUIRE(seen.calls==1 && seen.result==ARG+4u && seen.handle==HANDLE);
    REQUIRE(f.frame.pc==CS_S1_RELEASE_RESOURCE_TOKEN+2u && f.frame.a[7]==ARG+4u && get32(at(&f,ARG))==BASE+2u);
    REQUIRE(step(&f)==CS_M68K_OK);
    REQUIRE(seen.calls==1 && f.frame.pc==BASE+2u && f.frame.a[7]==ARG+8u);
    other_registers_kept(&f);
}
static void patch_code(fixture *f,const uint8_t *code,unsigned bytes)
{memcpy(at(f,BASE+0x100),code,bytes);f->gateway.entries[0x1a3]=BASE+0x100;}
static cs_m68k_result run_patch(fixture *f,unsigned limit,unsigned *steps)
{
    cs_m68k_result r=CS_M68K_OK;*steps=0;
    while(*steps<limit){r=step(f);++*steps;if(r!=CS_M68K_OK || (f->patch.depth==0 && f->frame.pc==BASE+2u))break;}
    return r;
}
static void patched_call(void)
{
    /* move.l (sp),4(sp); addq.l #4,sp; rts: a Pascal procedure that pops its own argument. */
    static const uint8_t pops[]={0x2f,0x57,0x00,0x04,0x58,0x8f,0x4e,0x75};
    fixture f;unsigned steps;init(&f);patch_code(&f,pops,sizeof pops);
    REQUIRE(step(&f)==CS_M68K_OK && f.patch.depth==1 && f.frame.pc==BASE+0x100u && f.frame.a[7]==ARG-4u);
    REQUIRE(get32(at(&f,ARG-4))==BASE+2u && seen.calls==0 && f.report.cpu.service.target==BASE+0x100u);
    REQUIRE(run_patch(&f,8,&steps)==CS_M68K_OK && steps==3u);
    REQUIRE(f.patch.depth==0 && f.frame.pc==BASE+2u && f.frame.a[7]==ARG+4u && get32(at(&f,ARG))==BASE+2u);
    /* The patch's own move.l is a real 68k instruction: X is kept, N/Z/V/C follow the data. */
    REQUIRE(seen.calls==0);other_registers_kept_sr(&f,0x2710);
    /* A patch that leaves its argument returns at the old depth, as every earlier profile does. */
    static const uint8_t leaves[]={0x4e,0x75};
    init(&f);patch_code(&f,leaves,sizeof leaves);
    REQUIRE(step(&f)==CS_M68K_OK && step(&f)==CS_M68K_OK);
    REQUIRE(f.patch.depth==0 && f.frame.pc==BASE+2u && f.frame.a[7]==ARG);
}
static void patched_refusals(void)
{
    fixture f;saved s;unsigned steps;
    /* The routine pops the argument but never moves its return address: RTS must not return. */
    static const uint8_t lost[]={0x58,0x8f,0x4e,0x75};
    init(&f);patch_code(&f,lost,sizeof lost);
    REQUIRE(step(&f)==CS_M68K_OK && step(&f)==CS_M68K_OK);snapshot(&f,&s);
    REQUIRE(step(&f)==CS_M68K_POLICY);unchanged(&f,&s);REQUIRE(f.patch.depth==1);
    /* Popping more than the argument leaves the admitted stack window. */
    static const uint8_t over[]={0x58,0x8f,0x58,0x8f,0x4e,0x75};
    init(&f);patch_code(&f,over,sizeof over);
    REQUIRE(run_patch(&f,8,&steps)!=CS_M68K_OK || f.patch.depth!=0);
    init(&f);patch_code(&f,over,sizeof over);
    REQUIRE(step(&f)==CS_M68K_OK && step(&f)==CS_M68K_OK);snapshot(&f,&s);
    REQUIRE(step(&f)!=CS_M68K_OK);unchanged(&f,&s);
}
static void other_words_unchanged(void)
{
    /* GetResource still reaches the same callback with its own argument address under this profile. */
    fixture f;saved s;init(&f);
    put16(at(&f,BASE),0xa9a0);put16(at(&f,ARG),0xfff9);put32(at(&f,ARG+2),0x4f574e31u);put32(at(&f,ARG+6),0x5a5a1234u);
    REQUIRE(step(&f)==CS_M68K_OK && seen.calls==1 && seen.result==ARG+6u);
    REQUIRE(f.report.cpu.service.target==CS_S1_GET_RESOURCE_TOKEN);
    /* A word nothing admits still goes to the policy, with nothing called and nothing changed. */
    init(&f);put16(at(&f,BASE),0xa9a1);f.gateway.entries[0x1a1]=0x400100u;snapshot(&f,&s);
    REQUIRE(step(&f)!=CS_M68K_OK && seen.calls==0);unchanged(&f,&s);
}
static void refusals(void)
{
    fixture f;saved s;
    /* Every earlier profile refuses the word exactly as before: only profile 4 admits ReleaseResource. */
    init(&f);snapshot(&f,&s);
    REQUIRE(step_with(&f,cs_s1_banked_rdrvr_install_step)==CS_M68K_POLICY);
    REQUIRE(seen.calls==0 && !f.report.cpu.service_called);unchanged(&f,&s);
    /* Directory entries that are neither the token nor a RAM routine. */
    static const uint32_t targets[]={0x400100,0x400000,BASE+0x201,CS_S1_RELEASE_RESOURCE_TOKEN+2u,CS_S1_GET_RESOURCE_TOKEN,0x2000};
    for(unsigned i=0;i<sizeof targets/sizeof targets[0];++i){
        init(&f);f.gateway.entries[0x1a3]=targets[i];snapshot(&f,&s);
        REQUIRE(step(&f)!=CS_M68K_OK);REQUIRE(seen.calls==0);unchanged(&f,&s);
    }
    /* Stack too small for the argument, in both calling forms. */
    init(&f);f.frame.a[7]=STACK_TOP-2u;snapshot(&f,&s);
    REQUIRE(step(&f)==CS_M68K_ADDRESS && seen.calls==0);unchanged(&f,&s);
    init(&f);f.frame.pc=CS_S1_RELEASE_RESOURCE_TOKEN;f.frame.a[7]=STACK_TOP-6u;snapshot(&f,&s);
    REQUIRE(step(&f)==CS_M68K_ADDRESS && seen.calls==0);unchanged(&f,&s);
    /* A callback refusal publishes nothing. */
    for(unsigned outcome=0;outcome<3u;++outcome){
        init(&f);seen.outcome=outcome==0?CS_M68K_SERVICE:outcome==1?CS_M68K_POLICY:CS_M68K_ADDRESS;snapshot(&f,&s);
        REQUIRE(step(&f)==seen.outcome && seen.calls==1);unchanged(&f,&s);
    }
    /* So do the opcode and instruction gates and a memory refusal; the commit gate belongs to the callback. */
    for(unsigned deny=1;deny<=2u;++deny){
        init(&f);f.policy.deny=deny;snapshot(&f,&s);
        REQUIRE(step(&f)==CS_M68K_POLICY && seen.calls==0);unchanged(&f,&s);
    }
    init(&f);f.memory.invalid=1;snapshot(&f,&s);
    REQUIRE(step(&f)==CS_M68K_ADDRESS && seen.calls==0);unchanged(&f,&s);
    init(&f);f.frame.a[7]=ARG+1u;snapshot(&f,&s);
    REQUIRE(step(&f)!=CS_M68K_OK && seen.calls==0);unchanged(&f,&s);
    REQUIRE(cs_s1_banked_release_resource_step(&f.backend,&f.gateway,&f.frame,&f.report,&f.limits,&f.guard,0,
        other,other,other,other,other,native,other,other)==CS_M68K_ARGUMENT);
    REQUIRE(cs_s1_banked_release_resource_step(&f.backend,&f.gateway,&f.frame,&f.report,&f.limits,&f.guard,&f.patch,
        other,other,other,other,other,0,other,other)==CS_M68K_ARGUMENT);
}
int main(void)
{
    trap_word_call();token_call();patched_call();patched_refusals();other_words_unchanged();refusals();
    printf("%u banked ReleaseResource checks passed\n",checks);return 0;
}
