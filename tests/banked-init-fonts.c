/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. Original synthetic conformance fixtures. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../personality/system1/banked-services.h"
#include "../personality/system1/startup-init-fonts.h"
/* SPEC-0158 InitFonts ($A8FE) through the 286 banked dispatcher: trap-word and token calls, RAM patches on a
 * procedure with no argument and no result, and every refusal that must change nothing. */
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
static const uint8_t entry[TOKEN_BYTES]={0xa8,0xfe,0x4e,0x75};
static struct {unsigned calls;uint32_t result,a7,pc;cs_m68k_result outcome;uint8_t *ram;} seen;
static int in_token(uint32_t at,unsigned bytes)
{return at>=CS_S1_INIT_FONTS_TOKEN && bytes<=TOKEN_BYTES && at-CS_S1_INIT_FONTS_TOKEN<=TOKEN_BYTES-bytes;}
static int in_ram(uint32_t at,unsigned bytes)
{return bytes && at>=BASE && bytes<=RAM && at-BASE<=RAM-bytes;}
static cs_guest_result validate(const void *p){return ((const context *)p)->invalid?CS_GUEST_MAP:CS_GUEST_OK;}
static cs_guest_result span(const void *p,uint32_t at,uint32_t bytes,uint32_t access)
{
    if(validate(p)!=CS_GUEST_OK)return CS_GUEST_MAP;
    if(in_ram(at,bytes))return CS_GUEST_OK;
    if(in_token(at,bytes))return (access&2u)?CS_GUEST_PERMISSION:CS_GUEST_OK;
    return CS_GUEST_ADDRESS;
}
static cs_guest_result read_value(const void *p,uint32_t at,unsigned width,uint32_t access,uint32_t *out)
{
    const context *c=p;cs_guest_result r=span(p,at,width,access);uint32_t value=0;
    if(r!=CS_GUEST_OK)return r;
    if(width!=1u && (at&1u)!=0)return CS_GUEST_ADDRESS;
    for(unsigned i=0;i<width;++i)
        value=(value<<8)|(in_token(at,width)?entry[at-CS_S1_INIT_FONTS_TOKEN+i]:c->ram[at-BASE+i]);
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
 * address just past the call's own return PC, the stack is left exactly as found, and the next instruction
 * is the one after the trap word (for a token call, the entry's RTS). */
static cs_m68k_result native(const cs_trap_frame *before,cs_trap_frame *next,cs_m68k_bus_report *report,
    uint32_t result,const cs_m68k_guard *g)
{
    (void)report;(void)g;++seen.calls;seen.result=result;seen.a7=before->a[7];seen.pc=before->pc;
    if(seen.outcome!=CS_M68K_OK)return seen.outcome;
    next->pc=before->pc+2u;
    return CS_M68K_OK;
}
static cs_m68k_result other(const cs_trap_frame *b,cs_trap_frame *n,cs_m68k_bus_report *r,uint32_t s,const cs_m68k_guard *g)
{(void)b;(void)n;(void)r;(void)s;(void)g;return CS_M68K_POLICY;}
static void init(fixture *f)
{
    memset(f,0,sizeof *f);memset(f->ram,0x69,sizeof f->ram);
    f->memory.ram=f->ram;seen.ram=f->ram;memset(&seen.calls,0,sizeof seen.calls);seen.outcome=CS_M68K_OK;seen.calls=0;
    f->backend.scalar.context=&f->memory;f->backend.scalar.context_bytes=sizeof f->memory;
    f->backend.scalar.validate=validate;f->backend.scalar.span=span;f->backend.scalar.read=read_value;
    f->backend.scalar.write=write_value;f->backend.write_bytes=write_bytes;
    cs_trap_config config={0x400000,BASE,BASE+0x200,0x400000,0x400002,0x400020};
    REQUIRE(cs_trap_init(&f->gateway,&config)==CS_TRAP_OK);
    for(unsigned i=0;i<CS_TRAP_ENTRIES;++i)f->gateway.entries[i]=0x400100u+i*2u;
    f->gateway.entries[CS_TRAP_GET]=config.get_token;f->gateway.entries[CS_TRAP_SET]=config.set_token;
    f->gateway.entries[0x0fe]=CS_S1_INIT_FONTS_TOKEN;
    for(unsigned i=0;i<8u;++i){f->frame.d[i]=0x12340000u+i;f->frame.a[i]=0x87650000u+i;}
    f->frame.pc=BASE;f->frame.a[7]=ARG;f->frame.sr=0x271f;
    f->limits.base=BASE+0x200;f->limits.size=0x200;
    f->guard.check=guard;f->guard.context=&f->policy;f->guard.context_bytes=sizeof f->policy;
    put16(at(f,BASE),0xa8fe);put16(at(f,BASE+2),0x4e71);
    /* Trap-word frame: the caller's own data sits at the stack top, with nothing pushed for the call. */
    put32(at(f,ARG),0x5a5a1234u);
}
static cs_m68k_result step(fixture *f)
{
    return cs_s1_banked_init_fonts_step(&f->backend,&f->gateway,&f->frame,&f->report,&f->limits,&f->guard,
        &f->patch,other,other,other,other,other,other,native);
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
static void other_registers_kept(const fixture *f){other_registers_kept_sr(f,0x271f);}
static void font_id(void)
{
    /* ID = (font ID * 128) + size. The system font is family 0 at 12 points, so its resource is 'FONT' 12. */
    REQUIRE(CS_STARTUP_FONT_TYPE==0x464f4e54u && CS_STARTUP_SYSTEM_FONT_ID==12);
    REQUIRE(CS_STARTUP_FONT_RESOURCE_ID(0,0)==0 && CS_STARTUP_FONT_RESOURCE_ID(0,12)==12);
    REQUIRE(CS_STARTUP_FONT_RESOURCE_ID(1,12)==140 && CS_STARTUP_FONT_RESOURCE_ID(3,9)==393);
    REQUIRE(CS_STARTUP_FONT_RESOURCE_ID(255,127)==32767 && CS_STARTUP_FONT_RESOURCE_ID(128,0)==16384);
    REQUIRE(CS_STARTUP_INIT_FONTS_FRAME_BYTES==4u);
}
static void trap_word_call(void)
{
    fixture f;init(&f);
    REQUIRE(step(&f)==CS_M68K_OK);
    REQUIRE(seen.calls==1 && seen.result==ARG && seen.a7==ARG && seen.pc==BASE);
    REQUIRE(f.frame.pc==BASE+2u && f.frame.a[7]==ARG && get32(at(&f,ARG))==0x5a5a1234u);
    REQUIRE(f.report.cpu.service_called==1 && f.report.cpu.service.target==CS_S1_INIT_FONTS_TOKEN);
    other_registers_kept(&f);REQUIRE(f.patch.depth==0);
}
static void token_call(void)
{
    fixture f;init(&f);
    /* A saved-entry call: the return PC, then the entry A8FE followed by RTS. */
    put32(at(&f,ARG),BASE+2u);put32(at(&f,ARG+4),0x5a5a1234u);
    f.frame.pc=CS_S1_INIT_FONTS_TOKEN;
    REQUIRE(step(&f)==CS_M68K_OK);
    REQUIRE(seen.calls==1 && seen.result==ARG+4u && seen.a7==ARG && f.frame.pc==CS_S1_INIT_FONTS_TOKEN+2u);
    REQUIRE(f.frame.a[7]==ARG && get32(at(&f,ARG))==BASE+2u);
    REQUIRE(step(&f)==CS_M68K_OK);
    REQUIRE(seen.calls==1 && f.frame.pc==BASE+2u && f.frame.a[7]==ARG+4u && get32(at(&f,ARG+4))==0x5a5a1234u);
    other_registers_kept(&f);
}
static void patch_code(fixture *f,const uint8_t *code,unsigned bytes)
{memcpy(at(f,BASE+0x100),code,bytes);f->gateway.entries[0x0fe]=BASE+0x100;}
static cs_m68k_result run_patch(fixture *f,unsigned limit,unsigned *steps)
{
    cs_m68k_result r=CS_M68K_OK;*steps=0;
    while(*steps<limit){r=step(f);++*steps;if(r!=CS_M68K_OK || (f->patch.depth==0 && f->frame.pc==BASE+2u))break;}
    return r;
}
static void patched_call(void)
{
    /* A RAM routine on slot 0x0fe owns the call; with no arguments to pop, its RTS returns directly. */
    static const uint8_t returns[]={0x4e,0x75};
    fixture f;unsigned steps;init(&f);patch_code(&f,returns,sizeof returns);
    REQUIRE(step(&f)==CS_M68K_OK && f.patch.depth==1 && f.frame.pc==BASE+0x100u && f.frame.a[7]==ARG-4u);
    REQUIRE(get32(at(&f,ARG-4))==BASE+2u && seen.calls==0 && f.report.cpu.service.target==BASE+0x100u);
    REQUIRE(run_patch(&f,8,&steps)==CS_M68K_OK && steps==1u);
    REQUIRE(f.patch.depth==0 && f.frame.pc==BASE+2u && f.frame.a[7]==ARG && get32(at(&f,ARG))==0x5a5a1234u);
    REQUIRE(seen.calls==0);other_registers_kept(&f);
    /* The saved native entry stays callable from the patch: JSR to the token, then RTS back to the caller. */
    static const uint8_t chains[]={0x4e,0xb9,0x00,0x40,0x00,0x2e,0x4e,0x75};
    init(&f);patch_code(&f,chains,sizeof chains);
    REQUIRE(step(&f)==CS_M68K_OK && f.patch.depth==1 && seen.calls==0);
    REQUIRE(step(&f)==CS_M68K_OK && f.frame.pc==CS_S1_INIT_FONTS_TOKEN && f.frame.a[7]==ARG-8u);
    REQUIRE(get32(at(&f,ARG-8))==BASE+0x106u);
    REQUIRE(step(&f)==CS_M68K_OK && seen.calls==1 && seen.result==ARG-4u && seen.pc==CS_S1_INIT_FONTS_TOKEN);
    REQUIRE(f.frame.pc==CS_S1_INIT_FONTS_TOKEN+2u && f.frame.a[7]==ARG-8u && f.patch.depth==1);
    REQUIRE(step(&f)==CS_M68K_OK && f.frame.pc==BASE+0x106u && f.frame.a[7]==ARG-4u);
    REQUIRE(step(&f)==CS_M68K_OK && f.patch.depth==0 && f.frame.pc==BASE+2u && f.frame.a[7]==ARG);
    REQUIRE(get32(at(&f,ARG))==0x5a5a1234u);other_registers_kept(&f);
}
static void patched_refusals(void)
{
    fixture f;saved s;
    /* A routine with no arguments cannot pop its own return address: the window above the patch's return slot
     * ends there, so ADDQ.L #4,SP is refused and nothing changes. */
    static const uint8_t lost[]={0x58,0x8f,0x4e,0x75};
    init(&f);patch_code(&f,lost,sizeof lost);
    REQUIRE(step(&f)==CS_M68K_OK);snapshot(&f,&s);
    REQUIRE(step(&f)!=CS_M68K_OK);unchanged(&f,&s);REQUIRE(f.patch.depth==1);
    /* Pushing data and returning with it still on the stack is not a return: RTS pops the data instead. */
    static const uint8_t extra[]={0x2f,0x3c,0x00,0x00,0x00,0x01,0x4e,0x75};
    init(&f);patch_code(&f,extra,sizeof extra);
    REQUIRE(step(&f)==CS_M68K_OK && step(&f)==CS_M68K_OK);snapshot(&f,&s);
    REQUIRE(step(&f)!=CS_M68K_OK);unchanged(&f,&s);REQUIRE(f.patch.depth==1 && f.frame.pc!=BASE+2u);
}
static void refusals(void)
{
    fixture f;saved s;
    /* The GetResource profile has no InitFonts callback and refuses the word exactly as before. */
    init(&f);snapshot(&f,&s);
    REQUIRE(cs_s1_banked_get_resource_step(&f.backend,&f.gateway,&f.frame,&f.report,&f.limits,&f.guard,&f.patch,
        other,other,other,other,other,other)==CS_M68K_POLICY);
    REQUIRE(seen.calls==0 && !f.report.cpu.service_called);unchanged(&f,&s);
    init(&f);snapshot(&f,&s);
    REQUIRE(cs_s1_banked_resource_step(&f.backend,&f.gateway,&f.frame,&f.report,&f.limits,&f.guard,&f.patch,
        other,other,other,other,other)==CS_M68K_POLICY);
    REQUIRE(seen.calls==0 && !f.report.cpu.service_called);unchanged(&f,&s);
    /* Directory entries that are neither the token nor a RAM routine. */
    static const uint32_t targets[]={0x400100,0x400000,BASE+0x201,CS_S1_INIT_FONTS_TOKEN+2u,0x2000};
    for(unsigned i=0;i<sizeof targets/sizeof targets[0];++i){
        init(&f);f.gateway.entries[0x0fe]=targets[i];snapshot(&f,&s);
        REQUIRE(step(&f)!=CS_M68K_OK);REQUIRE(seen.calls==0);unchanged(&f,&s);
    }
    /* Only a saved-entry call has a return PC on the stack, and its four bytes must fit the admitted window. */
    init(&f);f.frame.pc=CS_S1_INIT_FONTS_TOKEN;f.frame.a[7]=STACK_TOP-2u;snapshot(&f,&s);
    REQUIRE(step(&f)==CS_M68K_ADDRESS && seen.calls==0);unchanged(&f,&s);
    init(&f);f.frame.a[7]=STACK_TOP;snapshot(&f,&s);
    REQUIRE(step(&f)==CS_M68K_OK && seen.calls==1 && f.frame.a[7]==STACK_TOP);
    /* A callback refusal publishes nothing, and so do the guard and memory refusals. */
    for(unsigned outcome=0;outcome<3u;++outcome){
        init(&f);seen.outcome=outcome==0?CS_M68K_SERVICE:outcome==1?CS_M68K_POLICY:CS_M68K_ADDRESS;snapshot(&f,&s);
        REQUIRE(step(&f)==seen.outcome && seen.calls==1);unchanged(&f,&s);
    }
    for(unsigned deny=1;deny<=2u;++deny){
        init(&f);f.policy.deny=deny;snapshot(&f,&s);
        REQUIRE(step(&f)==CS_M68K_POLICY && seen.calls==0);unchanged(&f,&s);
    }
    init(&f);f.memory.invalid=1;snapshot(&f,&s);
    REQUIRE(step(&f)==CS_M68K_ADDRESS && seen.calls==0);unchanged(&f,&s);
    init(&f);f.frame.a[7]=ARG+1u;snapshot(&f,&s);
    REQUIRE(step(&f)!=CS_M68K_OK && seen.calls==0);unchanged(&f,&s);
    REQUIRE(cs_s1_banked_init_fonts_step(&f.backend,&f.gateway,&f.frame,&f.report,&f.limits,&f.guard,0,
        other,other,other,other,other,other,native)==CS_M68K_ARGUMENT);
    REQUIRE(cs_s1_banked_init_fonts_step(&f.backend,&f.gateway,&f.frame,&f.report,&f.limits,&f.guard,&f.patch,
        other,other,other,other,other,other,0)==CS_M68K_ARGUMENT);
    REQUIRE(cs_s1_banked_init_fonts_step(&f.backend,&f.gateway,&f.frame,&f.report,&f.limits,&f.guard,&f.patch,
        other,other,other,other,other,0,native)==CS_M68K_ARGUMENT);
}
int main(void)
{
    font_id();trap_word_call();token_call();patched_call();patched_refusals();refusals();
    printf("%u banked InitFonts checks passed\n",checks);return 0;
}
