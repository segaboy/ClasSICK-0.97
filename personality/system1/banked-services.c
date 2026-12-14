/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#include "banked-services.h"

typedef struct {uintptr_t at;size_t bytes;} native_span;
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
#define CS_BANK_SERVICE_ALIGNMENT(type) _Alignof(type)
#else
#define CS_BANK_SERVICE_TYPE(type) \
    typedef struct {unsigned char prefix;type value;} cs_bank_service_align_##type; \
    typedef char cs_bank_service_check_##type[(offsetof(cs_bank_service_align_##type,value)!=0 && \
        (offsetof(cs_bank_service_align_##type,value)&(offsetof(cs_bank_service_align_##type,value)-1u))==0)?1:-1]
CS_BANK_SERVICE_TYPE(cs_m68k_transfer_backend);
CS_BANK_SERVICE_TYPE(cs_trap_gateway);
CS_BANK_SERVICE_TYPE(cs_trap_frame);
CS_BANK_SERVICE_TYPE(cs_m68k_bus_report);
CS_BANK_SERVICE_TYPE(cs_m68k_stack_limits);
CS_BANK_SERVICE_TYPE(cs_m68k_guard);
CS_BANK_SERVICE_TYPE(cs_s1_patch_state);
#define CS_BANK_SERVICE_ALIGNMENT(type) offsetof(cs_bank_service_align_##type,value)
#endif
static int span(native_span *out,const void *object,size_t bytes)
{
    uintptr_t at=(uintptr_t)object;
    if(object==0 || bytes==0 || bytes>UINTPTR_MAX-at)return 0;
    out->at=at;out->bytes=bytes;return 1;
}
static int envelope(const cs_m68k_transfer_backend *b,const cs_trap_gateway *gateway,
    const cs_trap_frame *frame,const cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,const cs_s1_patch_state *patch)
{
    native_span objects[9];size_t count=7;
    if(!span(&objects[0],b,sizeof *b) || !span(&objects[1],gateway,sizeof *gateway) ||
        !span(&objects[2],frame,sizeof *frame) || !span(&objects[3],report,sizeof *report) ||
        !span(&objects[4],limits,sizeof *limits) || !span(&objects[5],guard,sizeof *guard))return 0;
    if(((uintptr_t)b&(CS_BANK_SERVICE_ALIGNMENT(cs_m68k_transfer_backend)-1u))!=0 ||
        ((uintptr_t)gateway&(CS_BANK_SERVICE_ALIGNMENT(cs_trap_gateway)-1u))!=0 ||
        ((uintptr_t)frame&(CS_BANK_SERVICE_ALIGNMENT(cs_trap_frame)-1u))!=0 ||
        ((uintptr_t)report&(CS_BANK_SERVICE_ALIGNMENT(cs_m68k_bus_report)-1u))!=0 ||
        ((uintptr_t)limits&(CS_BANK_SERVICE_ALIGNMENT(cs_m68k_stack_limits)-1u))!=0 ||
        ((uintptr_t)guard&(CS_BANK_SERVICE_ALIGNMENT(cs_m68k_guard)-1u))!=0)return 0;
    if(b->scalar.validate==0 || b->scalar.span==0 || b->scalar.read==0 || b->scalar.write==0 ||
        b->write_bytes==0 || !span(&objects[6],b->scalar.context,b->scalar.context_bytes) ||
        guard->check==0 || ((guard->context==0)!=(guard->context_bytes==0)))return 0;
    if(guard->context!=0 && !span(&objects[count++],guard->context,guard->context_bytes))return 0;
    if(patch!=0 && (((uintptr_t)patch&(CS_BANK_SERVICE_ALIGNMENT(cs_s1_patch_state)-1u))!=0 ||
        !span(&objects[count++],patch,sizeof *patch)))return 0;
    for(size_t i=0;i<count;++i)for(size_t j=0;j<i;++j)
        if(objects[i].at<objects[j].at+objects[j].bytes && objects[j].at<objects[i].at+objects[i].bytes)return 0;
    return 1;
}
static void copy_frame(cs_trap_frame *to,const cs_trap_frame *from)
{
    uint8_t *d=(uint8_t *)to;const uint8_t *s=(const uint8_t *)from;
    for(size_t i=0;i<sizeof *to;++i)d[i]=s[i];
}
static void begin(cs_m68k_bus_report *r,const cs_trap_frame *f)
{
    uint8_t *bytes=(uint8_t *)r;
    for(size_t i=0;i<sizeof *r;++i)bytes[i]=0;
    r->cpu.status=CS_M68K_OK;r->cpu.pc=f->pc;r->cpu.service.status=CS_TRAP_OK;
    r->cpu.service.pc=f->pc;r->memory=CS_GUEST_OK;
}
static cs_m68k_result done(cs_m68k_bus_report *r,cs_m68k_result code)
{r->cpu.status=code;return code;}
static int permit(const cs_m68k_guard *guard,cs_m68k_guard_kind kind,
    const cs_trap_frame *before,const cs_trap_frame *proposed,uint16_t word,
    uint32_t address,uint32_t bytes,uint32_t access)
{
    cs_m68k_guard_event event;
    event.kind=kind;event.address=address;event.bytes=bytes;event.access=access;
    event.word=word;event.before=before;event.proposed=proposed;
    return guard->check(guard->context,&event)!=0;
}
static cs_m68k_result patch_read(const cs_m68k_bus_backend *b,cs_m68k_bus_report *report,
    const cs_m68k_guard *guard,const cs_trap_frame *frame,const cs_trap_frame *proposed,
    cs_m68k_guard_kind kind,uint32_t address,unsigned bytes,unsigned access,uint32_t *value)
{
    report->address=address;report->bytes=bytes;report->access=access;
    if(!permit(guard,kind,frame,proposed,report->cpu.word,address,bytes,access))
        return done(report,CS_M68K_POLICY);
    report->memory=b->read(b->context,address,bytes,access,value);
    return report->memory==CS_GUEST_OK?CS_M68K_OK:done(report,CS_M68K_ADDRESS);
}
static cs_m68k_result enter_patch(const cs_m68k_transfer_backend *backend,const cs_m68k_guard *guard,
    cs_trap_frame *frame,cs_trap_frame *proposed,cs_m68k_bus_report *report,
    uint32_t base,cs_s1_patch_state *state,uint32_t target)
{
    uint32_t next=frame->pc+2,unused,slot;
    if(state->depth==CS_S1_PATCH_DEPTH)return done(report,CS_M68K_POLICY);
    if(frame->a[7]-base<6u || frame->a[7]<0x404u)return done(report,CS_M68K_ADDRESS);
    slot=frame->a[7]-4;
    if((slot<=target && target<slot+4) || (slot<=next && next<slot+4))
        return done(report,CS_M68K_POLICY);
    cs_m68k_result status=patch_read(&backend->scalar,report,guard,frame,proposed,
        CS_M68K_GUARD_TARGET,target,2,CS_GUEST_READ|CS_GUEST_EXECUTE,&unused);
    if(status!=CS_M68K_OK)return status;
    report->address=slot;report->bytes=4;report->access=CS_GUEST_WRITE;
    if(!permit(guard,CS_M68K_GUARD_WRITE,frame,proposed,report->cpu.word,slot,4,CS_GUEST_WRITE))
        return done(report,CS_M68K_POLICY);
    report->memory=backend->scalar.span(backend->scalar.context,slot,4,CS_GUEST_WRITE);
    if(report->memory!=CS_GUEST_OK)return done(report,CS_M68K_ADDRESS);
    proposed->pc=target;proposed->a[7]=slot;
    if(!permit(guard,CS_M68K_GUARD_COMMIT,frame,proposed,report->cpu.word,target,0,0))
        return done(report,CS_M68K_POLICY);
    uint8_t bytes[4];
    for(unsigned i=0;i<4u;++i)bytes[i]=(uint8_t)(next>>((3u-i)*8u));
    report->memory=backend->write_bytes(backend->scalar.context,slot,4,bytes);
    if(report->memory!=CS_GUEST_OK)return done(report,CS_M68K_ADDRESS);
    cs_s1_patch_call *call=&state->calls[state->depth++];
    call->slot=slot;call->continuation=next;call->word=report->cpu.word;
    call->a0=frame->a[0];call->a1=frame->a[1];call->d1=frame->d[1];call->d2=frame->d[2];
    report->branch_taken=1;report->subroutine=1;
    copy_frame(frame,proposed);
    return done(report,CS_M68K_OK);
}
static cs_m68k_result leave_patch(const cs_m68k_bus_backend *b,const cs_m68k_guard *guard,
    cs_trap_frame *frame,cs_trap_frame *proposed,cs_m68k_bus_report *report,cs_s1_patch_state *state)
{
    const cs_s1_patch_call *call=&state->calls[state->depth-1u];
    uint32_t next,unused;
    cs_m68k_result status=patch_read(b,report,guard,frame,proposed,CS_M68K_GUARD_READ,
        frame->a[7],4,CS_GUEST_READ,&next);
    if(status!=CS_M68K_OK)return status;
    if(next!=call->continuation)return done(report,CS_M68K_POLICY);
    status=patch_read(b,report,guard,frame,proposed,CS_M68K_GUARD_TARGET,next,2,
        CS_GUEST_READ|CS_GUEST_EXECUTE,&unused);
    if(status!=CS_M68K_OK)return status;
    proposed->pc=next;proposed->a[7]+=4;
    if(!(call->word&0x0800u)){
        proposed->d[1]=call->d1;proposed->d[2]=call->d2;proposed->a[1]=call->a1;
        if(!(call->word&0x0100u))proposed->a[0]=call->a0;
        uint16_t low=(uint16_t)frame->d[0];
        proposed->sr=(uint16_t)((frame->sr&0xfff0u)|(low==0?4u:((low&0x8000u)?8u:0u)));
    }
    if(!permit(guard,CS_M68K_GUARD_COMMIT,frame,proposed,report->cpu.word,next,0,0))
        return done(report,CS_M68K_POLICY);
    --state->depth;
    copy_frame(frame,proposed);
    return done(report,CS_M68K_OK);
}

/* These level transitions are native 286 code. The ROM-shaped tokens execute
 * only as explicit saved-handler calls; they carry no historical ROM data. */
uint16_t cs_s1_banked_hide_level(uint16_t level)
{
    if(level<0x8000u)return 0xffffu;
    return level==0x8000u?level:(uint16_t)(level-1u);
}
uint16_t cs_s1_banked_show_level(uint16_t level)
{
    return level<0x8000u?0:(uint16_t)(level+1u);
}

static int cursor_word(uint16_t word)
{
    return word==0xa852u || word==0xa853u;
}

static int cursor_stack_alias(uint32_t at,unsigned bytes)
{
    /* All admitted product stack slots lie in the repeated low RAM block. */
    uint32_t physical=at&0x1ffffUL;
    return physical<CS_S1_CURSOR_STATE+2 && CS_S1_CURSOR_STATE<physical+bytes;
}

static cs_m68k_result cursor_step(const cs_m68k_transfer_backend *backend,
    const cs_trap_gateway *gateway,const cs_m68k_guard *guard,cs_trap_frame *frame,
    cs_trap_frame *proposed,cs_m68k_bus_report *report,uint32_t stack_base,cs_s1_patch_state *patch)
{
    const cs_m68k_bus_backend *bus=&backend->scalar;
    uint16_t word=report->cpu.word;
    int hide=word==0xa852u;
    uint32_t wrapper=hide?CS_S1_HIDE_CURSOR_TOKEN:CS_S1_SHOW_CURSOR_TOKEN;
    uint32_t level_entry=hide?CS_S1_HIDE_LEVEL_TOKEN:CS_S1_SHOW_LEVEL_TOKEN;
    uint32_t target=level_entry;
    if(frame->a[7]<stack_base+6 || cursor_stack_alias(frame->a[7]-6,10))
        return done(report,CS_M68K_POLICY);
    for(unsigned i=0;i<patch->depth;++i)
        if(cursor_stack_alias(patch->calls[i].slot,4))return done(report,CS_M68K_POLICY);
    if(frame->pc!=level_entry){
        target=wrapper;
        if(frame->pc!=wrapper){
            report->cpu.service.status=cs_trap_get(gateway,(uint16_t)(word&0x1ffu),&target);
            if(report->cpu.service.status!=CS_TRAP_OK)return done(report,CS_M68K_SERVICE);
        }
        if(target==wrapper){
            uint32_t hook=hide?0x800u:0x804u;
            cs_m68k_result result=patch_read(bus,report,guard,frame,proposed,
                CS_M68K_GUARD_READ,hook,4,CS_GUEST_READ,&target);
            if(result!=CS_M68K_OK)return result;
        }
    }
    report->cpu.service.target=target;
    if(target!=level_entry){
        int cursor_entry=target==CS_S1_HIDE_CURSOR_TOKEN || target==CS_S1_SHOW_CURSOR_TOKEN ||
            target==CS_S1_HIDE_LEVEL_TOKEN || target==CS_S1_SHOW_LEVEL_TOKEN;
        if((target&1u) || (!cursor_entry &&
            (target<gateway->config.ram_begin || target>=gateway->config.ram_end)))
            return done(report,CS_M68K_POLICY);
        if(frame->pc==wrapper){
            /* A saved directory handler tail-calls the low-memory hook.
             * Its caller's subroutine return address stays on top. */
            uint32_t unused;
            cs_m68k_result checked=patch_read(bus,report,guard,frame,proposed,
                CS_M68K_GUARD_TARGET,target,2,CS_GUEST_READ|CS_GUEST_EXECUTE,&unused);
            if(checked!=CS_M68K_OK)return checked;
            proposed->pc=target;
            if(!permit(guard,CS_M68K_GUARD_COMMIT,frame,proposed,word,target,0,0))
                return done(report,CS_M68K_POLICY);
            report->branch_taken=1;
            copy_frame(frame,proposed);
            return done(report,CS_M68K_OK);
        }
        return enter_patch(backend,guard,frame,proposed,report,stack_base,patch,target);
    }
    uint32_t level;
    cs_m68k_result result=patch_read(bus,report,guard,frame,proposed,CS_M68K_GUARD_READ,
        CS_S1_CURSOR_STATE,2,CS_GUEST_READ,&level);
    if(result!=CS_M68K_OK)return result;
    report->address=CS_S1_CURSOR_STATE;report->bytes=2;report->access=CS_GUEST_WRITE;
    if(!permit(guard,CS_M68K_GUARD_WRITE,frame,proposed,word,CS_S1_CURSOR_STATE,2,CS_GUEST_WRITE))
        return done(report,CS_M68K_POLICY);
    proposed->pc=frame->pc+2;
    if(!permit(guard,CS_M68K_GUARD_COMMIT,frame,proposed,word,proposed->pc,0,0))
        return done(report,CS_M68K_POLICY);
    uint16_t updated=hide?cs_s1_banked_hide_level((uint16_t)level):cs_s1_banked_show_level((uint16_t)level);
    report->memory=bus->write(bus->context,CS_S1_CURSOR_STATE,2,updated);
    if(report->memory!=CS_GUEST_OK)return done(report,CS_M68K_ADDRESS);
    report->cpu.service_called=1;
    copy_frame(frame,proposed);
    return done(report,CS_M68K_OK);
}

static uint32_t patch_args(uint16_t word){return word==0xa9a0u?6u:(word==0xa9a3u||word==0xa992u)?4u:0u;}
static int handle_word(uint16_t word,int handles){return (handles>=4 && word==0xa9a3u) || (handles>=5 && word==0xa992u);}
static cs_m68k_result banked_step(const cs_m68k_transfer_backend *backend,
    const cs_trap_gateway *gateway,cs_trap_gateway *publish_gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *patch,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount,
    cs_s1_startup_service_fn move,cs_s1_startup_service_fn open_file,int forks,cs_s1_startup_service_fn init_resources,cs_s1_startup_service_fn get_resource,
    cs_s1_startup_service_fn init_fonts,cs_s1_startup_service_fn sys_error,int handles)
{
    if(!envelope(backend,gateway,frame,report,limits,guard,patch))return CS_M68K_ARGUMENT;
    if(patch!=0 && patch->depth>CS_S1_PATCH_DEPTH)return CS_M68K_ARGUMENT;
    const cs_m68k_bus_backend *b=&backend->scalar;
    begin(report,frame);report->memory=b->validate(b->context);
    if(report->memory!=CS_GUEST_OK)return done(report,CS_M68K_ADDRESS);
    if(limits->size==0 || ((limits->base|limits->size)&1u)!=0 ||
        limits->base>=0x1000000UL || limits->size>0x1000000UL-limits->base ||
        (frame->a[7]&1u)!=0 || frame->a[7]<limits->base || frame->a[7]>limits->base+limits->size){
        report->memory=CS_GUEST_ADDRESS;return done(report,CS_M68K_ADDRESS);
    }
    report->memory=b->span(b->context,limits->base,limits->size,CS_GUEST_READ|CS_GUEST_WRITE);
    if(report->memory!=CS_GUEST_OK)return done(report,CS_M68K_ADDRESS);
    if((frame->pc&1u)!=0 || frame->pc>0xfffffcUL)return done(report,CS_M68K_ADDRESS);
    if((frame->sr&0xa700u)!=0x2700u)return done(report,CS_M68K_MODE);
    report->address=frame->pc;report->bytes=2;report->access=CS_GUEST_READ|CS_GUEST_EXECUTE;
    if(!permit(guard,CS_M68K_GUARD_OPCODE,frame,frame,0,frame->pc,2,5))return done(report,CS_M68K_POLICY);
    uint32_t fetched;
    report->memory=b->read(b->context,frame->pc,2,5,&fetched);
    if(report->memory!=CS_GUEST_OK)return done(report,CS_M68K_ADDRESS);
    uint16_t word=(uint16_t)fetched;report->cpu.word=word;
    cs_m68k_stack_limits active;
    int returning=0;
    if(patch!=0 && patch->depth!=0){
        const cs_s1_patch_call *call=&patch->calls[patch->depth-1u];
        const uint32_t args=patch_args(call->word);
        if((call->slot&1u) || call->slot<=limits->base || limits->size<4 ||
            call->slot-limits->base>limits->size-4 || (call->continuation&1u) ||
            call->continuation>0xfffffeUL || ((call->word&0xfe00u)!=0xa000u &&
                !(newptr && ((call->word&0xf9ffu)==0xa11eu || (handles && (call->word&0xf9ffu)==0xa122u))) &&
                !(newptr && handles>=6 && call->word==0xa44cu) &&
                !(move && cursor_word(call->word)) && !(init_resources && call->word==0xa995u) &&
                !(get_resource && (call->word==0xa9a0u || handle_word(call->word,handles))) &&
                !(init_fonts && call->word==0xa8feu) &&
                !(sys_error && call->word==0xa9c9u)) ||
            frame->a[7]>call->slot+args)return done(report,CS_M68K_POLICY);
        active.base=limits->base;active.size=call->slot+args-limits->base;
        limits=&active;
        returning=word==0x4e75u && (frame->a[7]==call->slot || (args && frame->a[7]==call->slot+args));
    }
    if((word&0xf000u)!=0xa000u && !returning)
        return cs_m68k_bus_step_transfer(backend,frame,report,limits,guard);
    cs_trap_frame proposed;copy_frame(&proposed,frame);
    if(!permit(guard,CS_M68K_GUARD_INSTRUCTION,frame,&proposed,word,frame->pc,2,5))
        return done(report,CS_M68K_POLICY);
    if(returning)return leave_patch(b,guard,frame,&proposed,report,patch);
    (void)cs_trap_decode(word,&report->cpu.service.decoded);
    if(move && cursor_word(word))
        return cursor_step(backend,gateway,guard,frame,&proposed,report,limits->base,patch);
    if(init_resources && word==0xa995u){
        const int direct=frame->pc==CS_S1_INIT_RESOURCES_TOKEN;
        uint32_t target=CS_S1_INIT_RESOURCES_TOKEN;
        if(!direct){
            report->cpu.service.status=cs_trap_get(gateway,0x195u,&target);
            if(report->cpu.service.status!=CS_TRAP_OK)return done(report,CS_M68K_SERVICE);
        }
        report->cpu.service.target=target;
        uint32_t top=limits->base+limits->size;
        unsigned needed=direct?6u:2u;
        if(needed>top-frame->a[7])return done(report,CS_M68K_ADDRESS);
        if(target>=gateway->config.ram_begin && target<gateway->config.ram_end)
            return enter_patch(backend,guard,frame,&proposed,report,limits->base,patch,target);
        if(target!=CS_S1_INIT_RESOURCES_TOKEN)return done(report,CS_M68K_POLICY);
        /* A saved native thunk has a JSR return address before the result.
         * In either case, the caller owns the result word and pops it. */
        report->cpu.service_called=1;
        cs_m68k_result result=init_resources(frame,&proposed,report,frame->a[7]+needed-2u,guard);
        if(result==CS_M68K_OK)copy_frame(frame,&proposed);
        return done(report,result);
    }
    if(get_resource && word==0xa9a0u){
        const int direct=frame->pc==CS_S1_GET_RESOURCE_TOKEN;
        uint32_t target=CS_S1_GET_RESOURCE_TOKEN;
        if(!direct){
            report->cpu.service.status=cs_trap_get(gateway,0x1a0u,&target);
            if(report->cpu.service.status!=CS_TRAP_OK)return done(report,CS_M68K_SERVICE);
        }
        report->cpu.service.target=target;
        uint32_t top=limits->base+limits->size;
        unsigned needed=direct?14u:10u;
        if(needed>top-frame->a[7])return done(report,CS_M68K_ADDRESS);
        if(target>=gateway->config.ram_begin && target<gateway->config.ram_end)
            return enter_patch(backend,guard,frame,&proposed,report,limits->base,patch,target);
        if(target!=CS_S1_GET_RESOURCE_TOKEN)return done(report,CS_M68K_POLICY);
        report->cpu.service_called=1;
        cs_m68k_result result=get_resource(frame,&proposed,report,frame->a[7]+needed-4u,guard);
        if(result==CS_M68K_OK)copy_frame(frame,&proposed);
        return done(report,result);
    }
    if(get_resource && handle_word(word,handles)){
        /* ReleaseResource and DetachResource: PROCEDURE f(theResource: Handle). A trap-word call has the handle at the
         * stack top; a saved-entry call has its return PC there and the handle just above it. */
        const int detach=word==0xa992u;
        const uint32_t token=detach?CS_S1_DETACH_RESOURCE_TOKEN:CS_S1_RELEASE_RESOURCE_TOKEN;
        const int direct=frame->pc==token;
        uint32_t target=token;
        if(!direct){
            report->cpu.service.status=cs_trap_get(gateway,detach?0x192u:0x1a3u,&target);
            if(report->cpu.service.status!=CS_TRAP_OK)return done(report,CS_M68K_SERVICE);
        }
        report->cpu.service.target=target;
        uint32_t top=limits->base+limits->size;
        unsigned needed=direct?8u:4u;
        if(needed>top-frame->a[7])return done(report,CS_M68K_ADDRESS);
        if(target>=gateway->config.ram_begin && target<gateway->config.ram_end)
            return enter_patch(backend,guard,frame,&proposed,report,limits->base,patch,target);
        if(target!=token)return done(report,CS_M68K_POLICY);
        report->cpu.service_called=1;
        cs_m68k_result result=get_resource(frame,&proposed,report,frame->a[7]+needed-4u,guard);
        if(result==CS_M68K_OK)copy_frame(frame,&proposed);
        return done(report,result);
    }
    if(init_fonts && word==0xa8feu){
        const int direct=frame->pc==CS_S1_INIT_FONTS_TOKEN;
        uint32_t target=CS_S1_INIT_FONTS_TOKEN;
        if(!direct){
            report->cpu.service.status=cs_trap_get(gateway,0x0feu,&target);
            if(report->cpu.service.status!=CS_TRAP_OK)return done(report,CS_M68K_SERVICE);
        }
        report->cpu.service.target=target;
        uint32_t top=limits->base+limits->size;
        /* No argument and no result: a saved-entry call has only its return PC on the stack. */
        unsigned needed=direct?4u:0u;
        if(needed>top-frame->a[7])return done(report,CS_M68K_ADDRESS);
        if(target>=gateway->config.ram_begin && target<gateway->config.ram_end)
            return enter_patch(backend,guard,frame,&proposed,report,limits->base,patch,target);
        if(target!=CS_S1_INIT_FONTS_TOKEN)return done(report,CS_M68K_POLICY);
        report->cpu.service_called=1;
        cs_m68k_result result=init_fonts(frame,&proposed,report,frame->a[7]+needed,guard);
        if(result==CS_M68K_OK)copy_frame(frame,&proposed);
        return done(report,result);
    }
    if(sys_error && word==0xa9c9u){
        const int direct=frame->pc==CS_S1_SYS_ERROR_TOKEN;
        uint32_t target=CS_S1_SYS_ERROR_TOKEN;
        if(!direct){
            report->cpu.service.status=cs_trap_get(gateway,0x1c9u,&target);
            if(report->cpu.service.status!=CS_TRAP_OK)return done(report,CS_M68K_SERVICE);
        }
        report->cpu.service.target=target;
        uint32_t top=limits->base+limits->size;
        /* The code travels in D0, so the stack holds only a saved-entry call's return PC. */
        unsigned needed=direct?4u:0u;
        if(needed>top-frame->a[7])return done(report,CS_M68K_ADDRESS);
        if(target>=gateway->config.ram_begin && target<gateway->config.ram_end)
            return enter_patch(backend,guard,frame,&proposed,report,limits->base,patch,target);
        if(target!=CS_S1_SYS_ERROR_TOKEN)return done(report,CS_M68K_POLICY);
        report->cpu.service_called=1;
        cs_m68k_result result=sys_error(frame,&proposed,report,frame->a[7]+needed,guard);
        if(result==CS_M68K_OK)copy_frame(frame,&proposed);
        return done(report,result);
    }
    int allocating=newptr!=0 && ((word&0xf9ffu)==0xa11eu || (handles && (word&0xf9ffu)==0xa122u));
    int compacting=newptr!=0 && handles>=6 && (word==0xa04cu || word==0xa44cu);
    int set_base=init_resources!=0 && word==0xa057u;
    if(set_base && frame->pc==CS_S1_SET_APPL_BASE_TOKEN)
        report->cpu.service.target=CS_S1_SET_APPL_BASE_TOKEN;
    else if(patch!=0 && ((word&0xfe00u)==0xa000u || allocating || compacting)){
        uint32_t installed;
        cs_trap_result lookup=cs_trap_get(gateway,(uint16_t)(word&0xffu),&installed);
        if(lookup!=CS_TRAP_OK){report->cpu.service.status=lookup;return done(report,CS_M68K_SERVICE);}
        report->cpu.service.target=installed;
        if(installed>=gateway->config.ram_begin && installed<gateway->config.ram_end)
            return enter_patch(backend,guard,frame,&proposed,report,limits->base,patch,installed);
    }
    int setting=word==0xa047u && publish_gateway!=0;
    cs_s1_startup_service_fn native=0;
    if(set_base && report->cpu.service.target==CS_S1_SET_APPL_BASE_TOKEN)
        native=newptr;
    if(allocating && (report->cpu.service.target==CS_S1_STARTUP_NEW_PTR_TOKEN ||
                      (handles && (word&0xf9ffu)==0xa122u &&
                       report->cpu.service.target==CS_S1_STARTUP_NEW_HANDLE_TOKEN)))
        native=newptr;
    if(word==0xa00fu && report->cpu.service.target==CS_S1_STARTUP_MOUNT_VOL_TOKEN)
        native=mount;
    if(word==0xa02eu && report->cpu.service.target==CS_S1_STARTUP_BLOCK_MOVE_TOKEN)
        native=move;
    if(word==0xa000u && report->cpu.service.target==CS_S1_STARTUP_OPEN_TOKEN)
        native=open_file;
    if(handles>=2 && word==0xa02cu && report->cpu.service.target==CS_S1_STARTUP_INIT_APPL_ZONE_TOKEN)
        native=newptr;
    if(handles>=3 && word==0xa04fu && report->cpu.service.target==CS_S1_STARTUP_RDRVR_INSTALL_TOKEN)
        native=newptr;
    if(compacting && report->cpu.service.target==CS_S1_STARTUP_COMPACT_MEM_TOKEN)
        native=newptr;
    if(forks && ((word==0xa00au && report->cpu.service.target==CS_S1_STARTUP_OPEN_RF_TOKEN) ||
                 (word==0xa011u && report->cpu.service.target==CS_S1_STARTUP_GET_EOF_TOKEN) ||
                 (word==0xa001u && report->cpu.service.target==CS_S1_STARTUP_CLOSE_TOKEN)))
        native=open_file;
    if(forks && handles>=7 && word==0xa00cu && report->cpu.service.target==CS_S1_STARTUP_GET_FILE_INFO_TOKEN)
        native=open_file;
    if(word!=0xa146u && word!=0xa046u && !setting && !native){
        report->cpu.service.status=CS_TRAP_UNSUPPORTED_FORMAT;return done(report,CS_M68K_POLICY);
    }
    if(frame->a[7]<6 || frame->a[7]-6<limits->base || frame->a[7]-6<0x400UL){
        report->memory=CS_GUEST_ADDRESS;return done(report,CS_M68K_ADDRESS);
    }
    uint32_t scratch=frame->a[7]-6;
    report->address=scratch;report->bytes=6;report->access=CS_GUEST_WRITE;
    if(!permit(guard,CS_M68K_GUARD_WRITE,frame,&proposed,word,scratch,6,CS_GUEST_WRITE))
        return done(report,CS_M68K_POLICY);
    report->memory=b->span(b->context,scratch,6,CS_GUEST_WRITE);
    if(report->memory!=CS_GUEST_OK)return done(report,CS_M68K_ADDRESS);
    if(native){
        report->cpu.service_called=1;
        cs_m68k_result result=native(frame,&proposed,report,scratch,guard);
        if(result==CS_M68K_OK)copy_frame(frame,&proposed);
        return done(report,result);
    }
    uint32_t target;
    cs_trap_result service=cs_trap_get(gateway,(uint16_t)(setting?CS_TRAP_SET:CS_TRAP_GET),&target);
    if(service!=CS_TRAP_OK){report->cpu.service.status=service;return done(report,CS_M68K_SERVICE);}
    report->cpu.service.target=target;
    if(setting){
        if(target!=gateway->config.set_token){
            report->cpu.service.status=CS_TRAP_UNSUPPORTED_FORMAT;return done(report,CS_M68K_POLICY);
        }
    }else{
        if(target!=gateway->config.get_token){
            report->cpu.service.status=CS_TRAP_UNSUPPORTED_FORMAT;return done(report,CS_M68K_POLICY);
        }
    }
    report->cpu.service_called=1;
    uint16_t set_index=(uint16_t)frame->d[0];uint32_t set_address=frame->a[0],value=0;
    service=setting?cs_trap_check_set(gateway,set_index,set_address):cs_trap_get(gateway,(uint16_t)frame->d[0],&value);
    report->cpu.service.status=service;
    if(service!=CS_TRAP_OK)return done(report,CS_M68K_SERVICE);
    if(!setting && (word&0x0100u)!=0)proposed.a[0]=value;
    uint16_t low=(uint16_t)frame->d[0];
    proposed.sr=(uint16_t)((frame->sr&0xfff0u)|(low==0?4u:((low&0x8000u)?8u:0u)));
    proposed.pc=frame->pc+2;
    if(proposed.pc>0xfffffeUL || (proposed.pc&1u)!=0)return done(report,CS_M68K_ADDRESS);
    if(!permit(guard,CS_M68K_GUARD_COMMIT,frame,&proposed,word,proposed.pc,0,0))
        return done(report,CS_M68K_POLICY);
    uint8_t bytes[6];bytes[0]=(uint8_t)(proposed.sr>>8);bytes[1]=(uint8_t)proposed.sr;
    for(unsigned i=0;i<4u;++i)bytes[i+2u]=(uint8_t)(proposed.pc>>((3u-i)*8u));
    report->memory=backend->write_bytes(b->context,scratch,6,bytes);
    if(report->memory!=CS_GUEST_OK)return done(report,CS_M68K_ADDRESS);
    if(setting)publish_gateway->entries[set_index]=set_address;
    copy_frame(frame,&proposed);return done(report,CS_M68K_OK);
}
cs_m68k_result cs_s1_banked_step(const cs_m68k_transfer_backend *backend,
    const cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard)
{return banked_step(backend,gateway,0,frame,report,limits,guard,0,0,0,0,0,0,0,0,0,0,0);}
cs_m68k_result cs_s1_banked_trap_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard)
{return banked_step(backend,gateway,gateway,frame,report,limits,guard,0,0,0,0,0,0,0,0,0,0,0);}
cs_m68k_result cs_s1_banked_patch_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state)
{
    if(state==0)return CS_M68K_ARGUMENT;
    return banked_step(backend,gateway,gateway,frame,report,limits,guard,state,0,0,0,0,0,0,0,0,0,0);
}
cs_m68k_result cs_s1_banked_startup_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_newptr_fn newptr)
{
    if(state==0 || newptr==0)return CS_M68K_ARGUMENT;
    return banked_step(backend,gateway,gateway,frame,report,limits,guard,state,newptr,0,0,0,0,0,0,0,0,0);
}
cs_m68k_result cs_s1_banked_volume_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount)
{
    if(state==0 || newptr==0 || mount==0)return CS_M68K_ARGUMENT;
    return banked_step(backend,gateway,gateway,frame,report,limits,guard,state,newptr,mount,0,0,0,0,0,0,0,0);
}
cs_m68k_result cs_s1_banked_disk_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount,cs_s1_startup_service_fn move)
{
    if(state==0 || newptr==0 || mount==0 || move==0)return CS_M68K_ARGUMENT;
    return banked_step(backend,gateway,gateway,frame,report,limits,guard,state,newptr,mount,move,0,0,0,0,0,0,0);
}
cs_m68k_result cs_s1_banked_file_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount,
    cs_s1_startup_service_fn move,cs_s1_startup_service_fn open_file)
{
    if(!state || !newptr || !mount || !move || !open_file)return CS_M68K_ARGUMENT;
    return banked_step(backend,gateway,gateway,frame,report,limits,guard,state,newptr,mount,move,open_file,0,0,0,0,0,0);
}
cs_m68k_result cs_s1_banked_fork_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount,
    cs_s1_startup_service_fn move,cs_s1_startup_service_fn file)
{
    if(!state || !newptr || !mount || !move || !file)return CS_M68K_ARGUMENT;
    return banked_step(backend,gateway,gateway,frame,report,limits,guard,state,newptr,mount,move,file,1,0,0,0,0,0);
}

cs_m68k_result cs_s1_banked_resource_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount,
    cs_s1_startup_service_fn move,cs_s1_startup_service_fn file,cs_s1_startup_service_fn init_resources)
{
    if(!state || !newptr || !mount || !move || !file || !init_resources)return CS_M68K_ARGUMENT;
    return banked_step(backend,gateway,gateway,frame,report,limits,guard,state,newptr,mount,move,file,1,init_resources,0,0,0,0);
}
cs_m68k_result cs_s1_banked_get_resource_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount,
    cs_s1_startup_service_fn move,cs_s1_startup_service_fn file,
    cs_s1_startup_service_fn init_resources,cs_s1_startup_service_fn get_resource)
{
    if(!state || !newptr || !mount || !move || !file || !init_resources || !get_resource)return CS_M68K_ARGUMENT;
    return banked_step(backend,gateway,gateway,frame,report,limits,guard,state,newptr,mount,move,file,1,init_resources,get_resource,0,0,0);
}
cs_m68k_result cs_s1_banked_init_fonts_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount,
    cs_s1_startup_service_fn move,cs_s1_startup_service_fn file,
    cs_s1_startup_service_fn init_resources,cs_s1_startup_service_fn get_resource,
    cs_s1_startup_service_fn init_fonts)
{
    if(!state || !newptr || !mount || !move || !file || !init_resources || !get_resource || !init_fonts)
        return CS_M68K_ARGUMENT;
    return banked_step(backend,gateway,gateway,frame,report,limits,guard,state,newptr,mount,move,file,1,
        init_resources,get_resource,init_fonts,0,0);
}
cs_m68k_result cs_s1_banked_sys_error_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount,
    cs_s1_startup_service_fn move,cs_s1_startup_service_fn file,
    cs_s1_startup_service_fn init_resources,cs_s1_startup_service_fn get_resource,
    cs_s1_startup_service_fn init_fonts,cs_s1_startup_service_fn sys_error)
{
    if(!state || !newptr || !mount || !move || !file || !init_resources || !get_resource || !init_fonts || !sys_error)
        return CS_M68K_ARGUMENT;
    return banked_step(backend,gateway,gateway,frame,report,limits,guard,state,newptr,mount,move,file,1,
        init_resources,get_resource,init_fonts,sys_error,0);
}
cs_m68k_result cs_s1_banked_new_handle_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount,
    cs_s1_startup_service_fn move,cs_s1_startup_service_fn file,
    cs_s1_startup_service_fn init_resources,cs_s1_startup_service_fn get_resource,
    cs_s1_startup_service_fn init_fonts,cs_s1_startup_service_fn sys_error)
{
    if(!state || !newptr || !mount || !move || !file || !init_resources || !get_resource || !init_fonts || !sys_error)
        return CS_M68K_ARGUMENT;
    return banked_step(backend,gateway,gateway,frame,report,limits,guard,state,newptr,mount,move,file,1,
        init_resources,get_resource,init_fonts,sys_error,1);
}
cs_m68k_result cs_s1_banked_init_appl_zone_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount,
    cs_s1_startup_service_fn move,cs_s1_startup_service_fn file,
    cs_s1_startup_service_fn init_resources,cs_s1_startup_service_fn get_resource,
    cs_s1_startup_service_fn init_fonts,cs_s1_startup_service_fn sys_error)
{
    if(!state || !newptr || !mount || !move || !file || !init_resources || !get_resource || !init_fonts || !sys_error)
        return CS_M68K_ARGUMENT;
    return banked_step(backend,gateway,gateway,frame,report,limits,guard,state,newptr,mount,move,file,1,
        init_resources,get_resource,init_fonts,sys_error,2);
}
cs_m68k_result cs_s1_banked_rdrvr_install_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount,
    cs_s1_startup_service_fn move,cs_s1_startup_service_fn file,
    cs_s1_startup_service_fn init_resources,cs_s1_startup_service_fn get_resource,
    cs_s1_startup_service_fn init_fonts,cs_s1_startup_service_fn sys_error)
{
    if(!state || !newptr || !mount || !move || !file || !init_resources || !get_resource || !init_fonts || !sys_error)
        return CS_M68K_ARGUMENT;
    return banked_step(backend,gateway,gateway,frame,report,limits,guard,state,newptr,mount,move,file,1,
        init_resources,get_resource,init_fonts,sys_error,3);
}
cs_m68k_result cs_s1_banked_release_resource_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount,
    cs_s1_startup_service_fn move,cs_s1_startup_service_fn file,
    cs_s1_startup_service_fn init_resources,cs_s1_startup_service_fn get_resource,
    cs_s1_startup_service_fn init_fonts,cs_s1_startup_service_fn sys_error)
{
    if(!state || !newptr || !mount || !move || !file || !init_resources || !get_resource || !init_fonts || !sys_error)
        return CS_M68K_ARGUMENT;
    return banked_step(backend,gateway,gateway,frame,report,limits,guard,state,newptr,mount,move,file,1,
        init_resources,get_resource,init_fonts,sys_error,4);
}
cs_m68k_result cs_s1_banked_detach_resource_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount,
    cs_s1_startup_service_fn move,cs_s1_startup_service_fn file,
    cs_s1_startup_service_fn init_resources,cs_s1_startup_service_fn get_resource,
    cs_s1_startup_service_fn init_fonts,cs_s1_startup_service_fn sys_error)
{
    if(!state || !newptr || !mount || !move || !file || !init_resources || !get_resource || !init_fonts || !sys_error)
        return CS_M68K_ARGUMENT;
    return banked_step(backend,gateway,gateway,frame,report,limits,guard,state,newptr,mount,move,file,1,
        init_resources,get_resource,init_fonts,sys_error,5);
}
cs_m68k_result cs_s1_banked_compact_mem_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount,
    cs_s1_startup_service_fn move,cs_s1_startup_service_fn file,
    cs_s1_startup_service_fn init_resources,cs_s1_startup_service_fn get_resource,
    cs_s1_startup_service_fn init_fonts,cs_s1_startup_service_fn sys_error)
{
    if(!state || !newptr || !mount || !move || !file || !init_resources || !get_resource || !init_fonts || !sys_error)
        return CS_M68K_ARGUMENT;
    return banked_step(backend,gateway,gateway,frame,report,limits,guard,state,newptr,mount,move,file,1,
        init_resources,get_resource,init_fonts,sys_error,6);
}
cs_m68k_result cs_s1_banked_get_file_info_step(const cs_m68k_transfer_backend *backend,
    cs_trap_gateway *gateway,cs_trap_frame *frame,cs_m68k_bus_report *report,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,cs_s1_patch_state *state,
    cs_s1_startup_service_fn newptr,cs_s1_startup_service_fn mount,
    cs_s1_startup_service_fn move,cs_s1_startup_service_fn file,
    cs_s1_startup_service_fn init_resources,cs_s1_startup_service_fn get_resource,
    cs_s1_startup_service_fn init_fonts,cs_s1_startup_service_fn sys_error)
{
    if(!state || !newptr || !mount || !move || !file || !init_resources || !get_resource || !init_fonts || !sys_error)
        return CS_M68K_ARGUMENT;
    return banked_step(backend,gateway,gateway,frame,report,limits,guard,state,newptr,mount,move,file,1,
        init_resources,get_resource,init_fonts,sys_error,7);
}
