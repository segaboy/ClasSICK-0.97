/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#include "m68k-transfer.h"
typedef struct {
    const cs_guest_map *map; cs_trap_frame frame; cs_m68k_bus_report *report;
    uint32_t cursor; uint8_t *store; uint8_t data[CS_M68K_TRANSFER_BYTES]; unsigned store_bytes;
    const cs_m68k_bus_backend *backend;
    const cs_m68k_transfer_backend *transfer;unsigned store_block;
    uint32_t store_address,store_value;
    const cs_m68k_bus_options *options;
    const cs_m68k_stack_limits *limits;
    const cs_m68k_guard *guard;
    const cs_trap_frame *before;
    uint32_t token,root_slot;
    unsigned admitted;
} transaction;
static void copy_frame(cs_trap_frame *to,const cs_trap_frame *from)
{
    for(unsigned i=0;i<8;++i) {to->d[i]=from->d[i];to->a[i]=from->a[i];}
    to->pc=from->pc;to->sr=from->sr;
}
static void begin(cs_m68k_bus_report *r,const cs_trap_frame *f)
{
    r->cpu.status=CS_M68K_OK;r->cpu.pc=f->pc;r->cpu.word=0;r->cpu.service_called=0;
    r->cpu.service.status=CS_TRAP_OK;r->cpu.service.target=0;r->cpu.service.pc=f->pc;
    r->cpu.service.decoded.word=0;r->cpu.service.decoded.number=0;
    r->cpu.service.decoded.toolbox=0;r->cpu.service.decoded.a0_result=0;
    r->cpu.service.decoded.auto_pop=0;r->cpu.service.decoded.reserved=0;
    r->cpu.service.decoded.flags=0;r->memory=CS_GUEST_OK;r->address=0;
    r->access=0;r->bytes=0;r->branch_taken=0;r->subroutine=0;
}
static cs_m68k_result done(cs_m68k_bus_report *r,cs_m68k_result status)
{ r->cpu.status=status;return status; }
static cs_m68k_result permit(transaction *t,cs_m68k_guard_kind kind,
    uint32_t at,unsigned bytes,uint32_t access)
{
    if(t->guard==0) return CS_M68K_OK;
    cs_m68k_guard_event event;
    event.kind=kind;event.address=at;event.bytes=bytes;event.access=access;
    event.word=t->report->cpu.word;event.before=t->before;event.proposed=&t->frame;
    return t->guard->check(t->guard->context,&event)!=0?CS_M68K_OK:CS_M68K_POLICY;
}
static cs_m68k_result read_value(transaction *t,uint32_t at,unsigned bytes,
    uint32_t access,uint32_t *value,cs_m68k_guard_kind kind)
{
    cs_m68k_bus_report *r=t->report;r->address=at;r->bytes=bytes;r->access=access;
    cs_m68k_result status=permit(t,kind,at,bytes,access);
    if(status!=CS_M68K_OK) return status;
    uint32_t physical_access=t->admitted?(access&~(uint32_t)CS_GUEST_EXECUTE):access;
    r->memory=t->backend!=0?t->backend->read(t->backend->context,at,bytes,physical_access,value):
        cs_guest_read(t->map,at,bytes,physical_access,value);
    return r->memory==CS_GUEST_OK?CS_M68K_OK:CS_M68K_ADDRESS;
}
static cs_m68k_result extension(transaction *t,unsigned bytes,uint32_t *value)
{
    cs_m68k_result status=read_value(t,t->cursor,bytes,CS_GUEST_READ|CS_GUEST_EXECUTE,value,
        CS_M68K_GUARD_EXTENSION);
    if(status==CS_M68K_OK) t->cursor+=bytes;
    return status;
}
static uint32_t mask(unsigned width)
{ return width==1?0xFFu:width==2?0xFFFFu:UINT32_MAX; }
static void flags(cs_trap_frame *f,uint32_t value,unsigned width)
{
    value&=mask(width);
    uint32_t sign=width==1?0x80u:width==2?0x8000u:0x80000000u;
    f->sr=(uint16_t)((f->sr&0xFFF0u)|(value==0?4u:((value&sign)?8u:0u)));
}
static uint32_t sign_extend(uint32_t value,unsigned bits)
{
    uint32_t sign=bits==8?0x80u:0x8000u;
    return (value&sign)!=0?value|(bits==8?0xFFFFFF00u:0xFFFF0000u):value;
}
static cs_m68k_result control_address(transaction *t,unsigned mode,unsigned reg,uint32_t *at);
static cs_m68k_result effective(transaction *t,unsigned mode,unsigned reg,unsigned width,uint32_t *at)
{
    uint32_t step=width==1 && reg==7?2u:width;
    if(mode>=2 && mode<=4) {
        if(mode==4) t->frame.a[reg]-=step;
        *at=t->frame.a[reg];
        if(mode==3) t->frame.a[reg]+=step;
        return CS_M68K_OK;
    }
    return control_address(t,mode,reg,at);
}
static cs_m68k_result source(transaction *t,unsigned mode,unsigned reg,unsigned width,uint32_t *value)
{
    if(mode==0) {*value=t->frame.d[reg]&mask(width);return CS_M68K_OK;}
    if(mode==1) {
        if(width==1) return CS_M68K_OPCODE;
        *value=t->frame.a[reg]&mask(width);return CS_M68K_OK;
    }
    if(mode==7 && reg==4) {
        cs_m68k_result status=extension(t,width==4?4u:2u,value);
        if(status==CS_M68K_OK) *value&=mask(width);
        return status;
    }
    uint32_t at;cs_m68k_result status=effective(t,mode,reg,width,&at);
    if(status!=CS_M68K_OK) return status;
    if(t->options!=0 && t->options->data_policy==CS_M68K_DATA24) at&=0xFFFFFFu;
    return read_value(t,at,width,CS_GUEST_READ,value,CS_M68K_GUARD_READ);
}
static cs_m68k_result preflight_store(transaction *t,uint32_t at,unsigned width,uint32_t value)
{
    cs_m68k_bus_report *r=t->report;cs_guest_view view;
    r->address=at;r->bytes=width;r->access=CS_GUEST_WRITE;
    cs_m68k_result status=permit(t,CS_M68K_GUARD_WRITE,at,width,CS_GUEST_WRITE);
    if(status!=CS_M68K_OK) return status;
    if(width!=1 && (at&1u)!=0) {r->memory=CS_GUEST_ADDRESS;return CS_M68K_ADDRESS;}
    r->memory=t->backend!=0?t->backend->span(t->backend->context,at,(uint32_t)width,CS_GUEST_WRITE):
        cs_guest_window(t->map,at,width,CS_GUEST_WRITE,&view);
    if(r->memory!=CS_GUEST_OK) return CS_M68K_ADDRESS;
    if(t->backend==0) t->store=view.writable;
    t->store_address=at;t->store_value=value;t->store_bytes=width;
    for(unsigned i=0;i<width;++i) t->data[i]=(uint8_t)(value>>((width-1u-i)*8u));
    return CS_M68K_OK;
}
static cs_m68k_result stack_span(transaction *t,uint32_t at,unsigned bytes)
{
    if(t->limits!=0 && (at<t->limits->base || bytes>t->limits->size ||
        at-t->limits->base>t->limits->size-bytes)) {
        t->report->address=at;t->report->bytes=bytes;
        t->report->memory=CS_GUEST_ADDRESS;return CS_M68K_ADDRESS;
    }
    return CS_M68K_OK;
}
static cs_m68k_result move(transaction *t,uint16_t word)
{
    unsigned kind=word>>12,width=kind==1?1u:kind==2?4u:2u;
    unsigned sm=(word>>3)&7u,sr=word&7u,dm=(word>>6)&7u,dr=(word>>9)&7u;
    if(width==1 && (sm==1 || dm==1)) return CS_M68K_OPCODE;
    uint32_t value;cs_m68k_result status=source(t,sm,sr,width,&value);
    if(status!=CS_M68K_OK) return status;
    if(dm==1) {
        if(width==2 && (value&0x8000u)!=0) value|=0xFFFF0000u;
        t->frame.a[dr]=value;return CS_M68K_OK;
    }
    if(dm==0) t->frame.d[dr]=(t->frame.d[dr]&~mask(width))|value;
    else {
        if(dm==7 && dr>1) return CS_M68K_OPCODE;
        uint32_t at;status=effective(t,dm,dr,width,&at);
        if(status!=CS_M68K_OK) return status;
        if(t->options!=0 && t->options->data_policy==CS_M68K_DATA24) at&=0xFFFFFFu;
        status=preflight_store(t,at,width,value);
        if(status!=CS_M68K_OK) return status;
    }
    flags(&t->frame,value,width);return CS_M68K_OK;
}
enum { IMM_OR=0, IMM_AND=2, IMM_SUB=4, IMM_ADD=6, IMM_EOR=10, IMM_CMP=12 };
static uint32_t logical_immediate(unsigned op,uint32_t left,uint32_t right)
{
    if(op==IMM_OR)return left|right;
    if(op==IMM_AND)return left&right;
    return left^right;
}
static cs_m68k_result read_alu_operand(transaction *t,unsigned mode,unsigned reg,unsigned width,
    uint32_t *at,uint32_t *value)
{
    if(mode==0){*value=t->frame.d[reg]&mask(width);return CS_M68K_OK;}
    /* A read/modify/write instruction evaluates its EA exactly once. */
    cs_m68k_result status=effective(t,mode,reg,width,at);
    if(status!=CS_M68K_OK)return status;
    if(t->options!=0 && t->options->data_policy==CS_M68K_DATA24)*at&=0xffffffu;
    return read_value(t,*at,width,CS_GUEST_READ,value,CS_M68K_GUARD_READ);
}
static cs_m68k_result store_alu_operand(transaction *t,unsigned mode,unsigned reg,unsigned width,
    uint32_t at,uint32_t value)
{
    if(mode!=0)return preflight_store(t,at,width,value);
    t->frame.d[reg]=(t->frame.d[reg]&~mask(width))|value;
    return CS_M68K_OK;
}
static uint32_t arithmetic_result(transaction *t,unsigned op,unsigned width,uint32_t left,uint32_t right)
{
    uint32_t operand_mask=mask(width),sign=(operand_mask>>1)+1u;
    int add=op==IMM_ADD;
    uint32_t value=(add?left+right:left-right)&operand_mask;
    int carry=add?value<left:left<right;
    uint32_t overflow=(add?~(left^right):(left^right))&(left^value)&sign;
    flags(&t->frame,value,width);
    if(carry)t->frame.sr|=1u;
    if(overflow)t->frame.sr|=2u;
    if(op!=IMM_CMP)t->frame.sr=(uint16_t)((t->frame.sr&0xffefu)|(carry?16u:0u));
    return value;
}
static cs_m68k_result set_status(transaction *t,uint32_t value)
{
    if((value&0xa000u)!=0x2000u)return CS_M68K_MODE;
    t->frame.sr=(uint16_t)(value&0xa71fu);
    return CS_M68K_OK;
}
static cs_m68k_result immediate(transaction *t,uint16_t word)
{
    unsigned op=word>>8,size=(word>>6)&3u,mode=(word>>3)&7u,reg=word&7u;
    int logical=op==IMM_OR || op==IMM_AND || op==IMM_EOR;
    if(!logical && op!=IMM_ADD && op!=IMM_SUB && op!=IMM_CMP)return CS_M68K_OPCODE;
    int ccr=logical && (word&0xffu)==0x3cu;
    int sr=logical && (word&0xffu)==0x7cu;
    if(!ccr && !sr && (size==3 || mode==1 || (mode==7 && reg>1)))return CS_M68K_OPCODE;
    unsigned width=1u<<size;
    uint32_t operand_mask=mask(width),right,left,at=0,value;
    cs_m68k_result status=extension(t,width==4?4u:2u,&right);
    if(status!=CS_M68K_OK)return status;
    if(sr)return set_status(t,logical_immediate(op,t->frame.sr,right));
    if(ccr){
        value=logical_immediate(op,t->frame.sr,right);
        t->frame.sr=(uint16_t)((t->frame.sr&0xffe0u)|(value&0x1fu));
        return CS_M68K_OK;
    }
    right&=operand_mask;
    status=read_alu_operand(t,mode,reg,width,&at,&left);
    if(status!=CS_M68K_OK)return status;
    if(logical){
        value=logical_immediate(op,left,right);
        flags(&t->frame,value,width);
    } else {
        value=arithmetic_result(t,op,width,left,right);
        if(op==IMM_CMP)return CS_M68K_OK;
    }
    return store_alu_operand(t,mode,reg,width,at,value);
}
static cs_m68k_result quick_or_unary(transaction *t,uint16_t word)
{
    unsigned size=(word>>6)&3u,mode=(word>>3)&7u,reg=word&7u,width=1u<<size;
    int quick=(word>>12)==5u;
    if(size==3 || (mode==7 && reg>1) || (mode==1 && (!quick || width==1)))
        return CS_M68K_OPCODE;
    uint32_t amount=(word>>9)&7u;
    if(amount==0)amount=8u;
    if(mode==1){
        if(word&0x0100u)t->frame.a[reg]-=amount;
        else t->frame.a[reg]+=amount;
        return CS_M68K_OK;
    }
    uint32_t at=0,value;
    cs_m68k_result status=read_alu_operand(t,mode,reg,width,&at,&value);
    if(status!=CS_M68K_OK)return status;
    if(quick)value=arithmetic_result(t,(word&0x0100u)?IMM_SUB:IMM_ADD,width,value,amount);
    else {
        switch(word>>8){
            case 0x44: value=arithmetic_result(t,IMM_SUB,width,0,value);break;
            case 0x46: value=(~value)&mask(width);flags(&t->frame,value,width);break;
            case 0x4a: flags(&t->frame,value,width);return CS_M68K_OK;
            default: value=0;flags(&t->frame,value,width);break;
        }
    }
    return store_alu_operand(t,mode,reg,width,at,value);
}
/* Watcom emits a freestanding 32-bit library call for the widening C
 * expression. Both native 286 instructions already return all 32 bits. */
#if defined(__WATCOMC__) && defined(__I86__)
static uint32_t unsigned_word_product(uint16_t lhs,uint16_t rhs);
#pragma aux unsigned_word_product = "mul bx" parm [ax] [bx] value [dx ax] modify exact [ax dx];
static uint32_t signed_word_product(uint16_t lhs,uint16_t rhs);
#pragma aux signed_word_product = "imul bx" parm [ax] [bx] value [dx ax] modify exact [ax dx];
#elif defined(__m68k__) && defined(__GNUC__)
/* The freestanding 68000 probe also links at -O0, where the compiler lowers
 * a 32-bit C product to libgcc. The base CPU has these exact word products. */
static uint32_t unsigned_word_product(uint16_t lhs,uint16_t rhs)
{
    uint32_t result=lhs;
    __asm__("mulu.w %1,%0" : "+d"(result) : "d"(rhs) : "cc");
    return result;
}
static uint32_t signed_word_product(uint16_t lhs,uint16_t rhs)
{
    uint32_t result=lhs;
    __asm__("muls.w %1,%0" : "+d"(result) : "d"(rhs) : "cc");
    return result;
}
#else
static uint32_t unsigned_word_product(uint16_t lhs,uint16_t rhs)
{return (uint32_t)lhs*rhs;}
static uint32_t signed_word_product(uint16_t lhs,uint16_t rhs)
{return (uint32_t)((int32_t)(int16_t)lhs*(int16_t)rhs);}
#endif
static cs_m68k_result register_alu(transaction *t,uint16_t word)
{
    unsigned family=word>>12,dn=(word>>9)&7u,opmode=(word>>6)&7u;
    unsigned mode=(word>>3)&7u,reg=word&7u,size=opmode&3u;
    unsigned op;
    switch(family){
        case 8: op=IMM_OR;break;
        case 9: op=IMM_SUB;break;
        case 11:op=opmode>=4 && size!=3?IMM_EOR:IMM_CMP;break;
        case 12:op=IMM_AND;break;
        default:op=IMM_ADD;break;
    }
    uint32_t left,right,at=0,value;
    cs_m68k_result status;
    if(size==3){
        if(op==IMM_AND){
            /* Original MULU.W and MULS.W use only the low input words. */
            if(mode==1)return CS_M68K_OPCODE;
            status=source(t,mode,reg,2,&right);
            if(status!=CS_M68K_OK)return status;
            uint16_t lhs=(uint16_t)t->frame.d[dn],rhs=(uint16_t)right;
            value=opmode==7?signed_word_product(lhs,rhs):unsigned_word_product(lhs,rhs);
            t->frame.d[dn]=value;
            flags(&t->frame,value,4);
            return CS_M68K_OK;
        }
        if(op==IMM_OR)return CS_M68K_OPCODE;
        unsigned width=opmode==3?2u:4u;
        status=source(t,mode,reg,width,&right);
        if(status!=CS_M68K_OK)return status;
        if(width==2)right=sign_extend(right,16);
        left=t->frame.a[dn];
        if(op==IMM_CMP)(void)arithmetic_result(t,op,4,left,right);
        else t->frame.a[dn]=op==IMM_ADD?left+right:left-right;
        return CS_M68K_OK;
    }
    unsigned width=1u<<size;
    if(opmode<4){
        if(mode==1 && (op==IMM_AND || op==IMM_OR))return CS_M68K_OPCODE;
        status=source(t,mode,reg,width,&right);
        mode=0;
        reg=dn;
        left=t->frame.d[dn]&mask(width);
    } else {
        /* Dn-to-Dn has a destination encoding only for EOR. The other
         * register slots encode ADDX, SUBX, ABCD, SBCD, EXG or CMPM. */
        if(mode==1 || (mode==0 && op!=IMM_EOR) || (mode==7 && reg>1))return CS_M68K_OPCODE;
        right=t->frame.d[dn]&mask(width);
        status=read_alu_operand(t,mode,reg,width,&at,&left);
    }
    if(status!=CS_M68K_OK)return status;
    if(op==IMM_ADD || op==IMM_SUB || op==IMM_CMP){
        value=arithmetic_result(t,op,width,left,right);
        if(op==IMM_CMP)return CS_M68K_OK;
    } else {
        value=logical_immediate(op,left,right);
        flags(&t->frame,value,width);
    }
    return store_alu_operand(t,mode,reg,width,at,value);
}
static cs_m68k_result bit_operation(transaction *t,uint16_t word)
{
    unsigned action=(word>>6)&3u,mode=(word>>3)&7u,reg=word&7u;
    int dynamic=(word&0x0100u)!=0;
    if(mode==1 || (mode==7 && reg>(action?1u:dynamic?4u:3u)))return CS_M68K_OPCODE;
    uint32_t number=t->frame.d[(word>>9)&7u];
    cs_m68k_result status;
    if(!dynamic){
        status=extension(t,2,&number);
        if(status!=CS_M68K_OK)return status;
        if(number>0xffu)return CS_M68K_OPCODE;
    }
    unsigned width=mode==0?4u:1u;
    uint32_t at=0,value,bit=(uint32_t)1u<<(number&(width*8u-1u));
    if(action==0)status=source(t,mode,reg,width,&value);
    else status=read_alu_operand(t,mode,reg,width,&at,&value);
    if(status!=CS_M68K_OK)return status;
    t->frame.sr=(uint16_t)((t->frame.sr&~4u)|((value&bit)?0u:4u));
    if(action==0)return CS_M68K_OK;
    if(action==1)value^=bit;
    else if(action==2)value&=~bit;
    else value|=bit;
    return store_alu_operand(t,mode,reg,width,at,value);
}
static cs_m68k_result status_move(transaction *t,uint16_t word)
{
    unsigned mode=(word>>3)&7u,reg=word&7u;
    uint32_t at=0,value;
    if(mode==1)return CS_M68K_OPCODE;
    if((word>>8)==0x40u){
        if(mode==7 && reg>1)return CS_M68K_OPCODE;
        cs_m68k_result status=read_alu_operand(t,mode,reg,2,&at,&value);
        if(status!=CS_M68K_OK)return status;
        return store_alu_operand(t,mode,reg,2,at,t->frame.sr&0xa71fu);
    }
    cs_m68k_result status=source(t,mode,reg,2,&value);
    if(status!=CS_M68K_OK)return status;
    if((word>>8)==0x44u)t->frame.sr=(uint16_t)((t->frame.sr&0xffe0u)|(value&0x1fu));
    else return set_status(t,value);
    return CS_M68K_OK;
}
static void swap_or_extend(transaction *t,uint16_t word)
{
    unsigned reg=word&7u;
    uint32_t value=t->frame.d[reg];
    if((word&0xfff8u)==0x4840u){
        value=(value<<16)|(value>>16);
    } else if((word&0x40u)==0){
        value=(value&0xffff0000u)|(sign_extend(value&0xffu,8)&0xffffu);
        t->frame.d[reg]=value;
        flags(&t->frame,value,2);
        return;
    } else value=sign_extend(value&0xffffu,16);
    t->frame.d[reg]=value;
    flags(&t->frame,value,4);
}
static int condition(unsigned c,uint16_t sr)
{
    int n=(sr&8u)!=0,z=(sr&4u)!=0,v=(sr&2u)!=0,carry=(sr&1u)!=0;
    switch(c) {
        case 0:case 1:return 1;
        case 2:return !carry && !z;case 3:return carry || z;
        case 4:return !carry;case 5:return carry;case 6:return !z;case 7:return z;
        case 8:return !v;case 9:return v;case 10:return !n;case 11:return n;
        case 12:return n==v;case 13:return n!=v;
        case 14:return !z && n==v;default:return z || n!=v;
    }
}
static cs_m68k_result set_condition(transaction *t,uint16_t word)
{
    unsigned code=(word>>8)&15u,mode=(word>>3)&7u,reg=word&7u;
    if(mode==1 || (mode==7 && reg>1))return CS_M68K_OPCODE;
    uint32_t at=0,unused;
    cs_m68k_result status=read_alu_operand(t,mode,reg,1,&at,&unused);
    if(status!=CS_M68K_OK)return status;
    return store_alu_operand(t,mode,reg,1,at,code!=1 && condition(code,t->frame.sr)?0xffu:0);
}
static cs_m68k_result shift_rotate(transaction *t,uint16_t word)
{
    unsigned size=(word>>6)&3u,reg=word&7u,field=(word>>9)&7u;
    unsigned width,mode,operation,count;
    uint32_t at=0,value;
    if(size==3){
        mode=(word>>3)&7u;
        if(field>3 || mode<2 || (mode==7 && reg>1))return CS_M68K_OPCODE;
        width=2;operation=field;count=1;
    } else {
        mode=0;width=1u<<size;operation=(word>>3)&3u;
        count=(word&0x20u)?(unsigned)(t->frame.d[field]&63u):(field?field:8u);
    }
    cs_m68k_result status=read_alu_operand(t,mode,reg,width,&at,&value);
    if(status!=CS_M68K_OK)return status;
    uint32_t bits=mask(width),sign=(bits>>1)+1u;
    int left=(word&0x100u)!=0,extend=(t->frame.sr&16u)!=0;
    int carry=operation==2 && extend,overflow=0;
    for(unsigned i=0;i<count;++i){
        int negative=(value&sign)!=0;
        carry=left?negative:(value&1u)!=0;
        int incoming=operation==3?carry:operation==2?extend:operation==0 && !left && negative;
        if(left)value=((value<<1)&bits)|(uint32_t)incoming;
        else value=(value>>1)|(incoming?sign:0);
        if(left && operation==0 && negative!=((value&sign)!=0))overflow=1;
        if(operation!=3)extend=carry;
    }
    flags(&t->frame,value,width);
    t->frame.sr=(uint16_t)((t->frame.sr&~16u)|(extend?16u:0u)|(overflow?2u:0u)|(carry?1u:0u));
    return store_alu_operand(t,mode,reg,width,at,value);
}
static cs_m68k_result target(transaction *t,uint32_t at)
{
    if(t->admitted && t->report->cpu.word==0x4E75u && at==t->token &&
        t->frame.a[7]==t->root_slot) {
        t->report->address=at;t->report->bytes=2;t->report->access=CS_GUEST_READ|CS_GUEST_EXECUTE;
        return permit(t,CS_M68K_GUARD_TARGET,at,2,CS_GUEST_READ|CS_GUEST_EXECUTE);
    }
    uint32_t unused;
    return read_value(t,at,2,CS_GUEST_READ|CS_GUEST_EXECUTE,&unused,CS_M68K_GUARD_TARGET);
}
static cs_m68k_result branch(transaction *t,uint16_t word)
{
    unsigned c=(word>>8)&15u;uint32_t displacement=word&0xFFu,sign=0x80u,range=0x100u;
    if(displacement==0) {
        cs_m68k_result status=extension(t,2,&displacement);
        if(status!=CS_M68K_OK) return status;
        sign=0x8000u;range=0x10000u;
    }
    if(!condition(c,t->frame.sr)) {t->frame.pc=t->cursor;return CS_M68K_OK;}
    uint32_t at=t->frame.pc+2;
    if((displacement&sign)!=0) {
        uint32_t magnitude=range-displacement;
        if(at<magnitude) {t->report->memory=CS_GUEST_ADDRESS;return CS_M68K_ADDRESS;}
        at-=magnitude;
    } else {
        if(displacement>0xFFFFFFu-at) {t->report->memory=CS_GUEST_ADDRESS;return CS_M68K_ADDRESS;}
        at+=displacement;
    }
    cs_m68k_result status=target(t,at);
    if(status!=CS_M68K_OK) return status;
    if(c==1) {
        if(t->frame.a[7]<4) {t->report->memory=CS_GUEST_ADDRESS;return CS_M68K_ADDRESS;}
        status=stack_span(t,t->frame.a[7]-4,4);
        if(status!=CS_M68K_OK) return status;
        status=preflight_store(t,t->frame.a[7]-4,4,t->cursor);
        if(status!=CS_M68K_OK) return status;
        t->frame.a[7]-=4;t->report->subroutine=1;
    }
    t->frame.pc=at;t->report->branch_taken=1;return CS_M68K_OK;
}
static cs_m68k_result return_instruction(transaction *t)
{
    uint32_t at;cs_m68k_result status=stack_span(t,t->frame.a[7],4);
    if(status!=CS_M68K_OK) return status;
    status=read_value(t,t->frame.a[7],4,CS_GUEST_READ,&at,CS_M68K_GUARD_READ);
    if(status!=CS_M68K_OK) return status;
    status=target(t,at);
    if(status!=CS_M68K_OK) return status;
    t->frame.pc=at;t->frame.a[7]+=4;return CS_M68K_OK;
}
static cs_m68k_result add_offset(transaction *t,uint32_t base,uint32_t offset,uint32_t *out)
{
    if((offset&0x80000000u)!=0) {
        uint32_t magnitude=0u-offset;
        if(base<magnitude) {t->report->memory=CS_GUEST_ADDRESS;return CS_M68K_ADDRESS;}
        *out=base-magnitude;
    } else {
        if(offset>UINT32_MAX-base) {t->report->memory=CS_GUEST_ADDRESS;return CS_M68K_ADDRESS;}
        *out=base+offset;
    }
    return CS_M68K_OK;
}
static cs_m68k_result control_address(transaction *t,unsigned mode,unsigned reg,uint32_t *at)
{
    if(mode==2) {*at=t->frame.a[reg];return CS_M68K_OK;}
    if(mode==7 && reg==1) return extension(t,4,at);
    if(mode!=5 && mode!=6 && !(mode==7 && (reg==0 || reg==2 || reg==3))) return CS_M68K_OPCODE;
    uint32_t base=mode==7?t->cursor:t->frame.a[reg],ext;
    cs_m68k_result status=extension(t,2,&ext);
    if(status!=CS_M68K_OK) return status;
    if(mode==7 && reg==0) {*at=sign_extend(ext,16);return CS_M68K_OK;}
    if(mode==5 || (mode==7 && reg==2)) return add_offset(t,base,sign_extend(ext,16),at);
    if((ext&0x0700u)!=0) return CS_M68K_OPCODE;
    unsigned index=(ext>>12)&7u;
    uint32_t value=(ext&0x8000u)!=0?t->frame.a[index]:t->frame.d[index];
    if((ext&0x0800u)==0) value=sign_extend(value&0xFFFFu,16);
    status=add_offset(t,base,value,at);
    if(status!=CS_M68K_OK) return status;
    return add_offset(t,*at,sign_extend(ext&0xFFu,8),at);
}
static cs_m68k_result counted_branch(transaction *t,uint16_t word)
{
    uint32_t displacement,at;unsigned c=(word>>8)&15u,reg=word&7u;
    cs_m68k_result status=extension(t,2,&displacement);
    if(status!=CS_M68K_OK)return status;
    t->frame.pc=t->cursor;
    if(c!=1u && condition(c,t->frame.sr))return CS_M68K_OK;
    uint32_t low=(t->frame.d[reg]-1u)&0xffffu;
    t->frame.d[reg]=(t->frame.d[reg]&0xffff0000u)|low;
    if(low==0xffffu)return CS_M68K_OK;
    status=add_offset(t,t->before->pc+2u,sign_extend(displacement,16),&at);
    if(status!=CS_M68K_OK)return status;
    status=target(t,at);
    if(status!=CS_M68K_OK)return status;
    t->frame.pc=at;t->report->branch_taken=1;return CS_M68K_OK;
}
static cs_m68k_result transfer_span(transaction *t,uint32_t at,unsigned bytes,uint32_t access)
{
    cs_guest_view view;cs_m68k_bus_report *r=t->report;
    r->address=at;r->bytes=bytes;r->access=access;
    cs_m68k_result status=permit(t,access==CS_GUEST_WRITE?CS_M68K_GUARD_WRITE:CS_M68K_GUARD_READ,
        at,bytes,access);
    if(status!=CS_M68K_OK)return status;
    if((at&1u)!=0){r->memory=CS_GUEST_ADDRESS;return CS_M68K_ADDRESS;}
    r->memory=t->backend!=0?t->backend->span(t->backend->context,at,(uint32_t)bytes,access):
        cs_guest_window(t->map,at,(uint32_t)bytes,access,&view);
    if(r->memory!=CS_GUEST_OK)return CS_M68K_ADDRESS;
    if(access==CS_GUEST_WRITE && t->backend==0)t->store=view.writable;
    return CS_M68K_OK;
}
static cs_m68k_result multiple_registers(transaction *t,uint16_t word)
{
    unsigned mode=(word>>3)&7u,reg=word&7u,power=(word&0x40u)!=0?2u:1u,width=1u<<power;
    unsigned load=(word&0x400u)!=0,pre=mode==4u,n=0,i,ordinal=0;
    uint32_t selected,at,after=0;cs_m68k_result status;
    if(mode<2u || (mode==3u && !load) || (pre && load) ||
        (mode==7u && (reg>3u || (!load && reg>1u))))return CS_M68K_OPCODE;
    status=extension(t,2,&selected);
    if(status!=CS_M68K_OK)return status;
    /* Zero-mask bus side effects are outside this bounded admitted profile. */
    if(selected==0)return CS_M68K_OPCODE;
    if(!load && t->backend!=0 && t->transfer==0)return CS_M68K_OPCODE;
    for(i=0;i<16u;++i)if((selected&((uint32_t)1u<<i))!=0)++n;
    unsigned bytes=n<<power;
    if(pre) {
        if(t->frame.a[reg]<bytes){t->report->memory=CS_GUEST_ADDRESS;return CS_M68K_ADDRESS;}
        at=t->frame.a[reg]-(uint32_t)bytes;after=at;
    } else if(mode==3u) {
        at=t->frame.a[reg];status=add_offset(t,at,(uint32_t)bytes,&after);
        if(status!=CS_M68K_OK)return status;
    } else {
        status=control_address(t,mode,reg,&at);
        if(status!=CS_M68K_OK)return status;
    }
    t->report->access=load?CS_GUEST_READ:CS_GUEST_WRITE;
    if(mode>=2u && mode<=6u && reg==7u) {
        status=stack_span(t,at,bytes);
        if(status!=CS_M68K_OK)return status;
    }
    if(t->options!=0 && t->options->data_policy==CS_M68K_DATA24)at&=0xffffffu;
    status=transfer_span(t,at,bytes,load?CS_GUEST_READ:CS_GUEST_WRITE);
    if(status!=CS_M68K_OK)return status;
    for(i=0;i<16u;++i)if((selected&((uint32_t)1u<<i))!=0) {
        unsigned index=pre?15u-i:i;
        unsigned offset=pre?bytes-((ordinal+1u)<<power):ordinal<<power;
        uint32_t value;
        if(load) {
            status=read_value(t,at+(uint32_t)offset,width,CS_GUEST_READ,&value,CS_M68K_GUARD_READ);
            if(status!=CS_M68K_OK)return status;
            if(width==2u)value=sign_extend(value,16);
            if(index<8u)t->frame.d[index]=value;else t->frame.a[index-8u]=value;
        } else {
            value=index<8u?t->before->d[index]:t->before->a[index-8u];
            for(unsigned j=0;j<width;++j)t->data[offset+j]=(uint8_t)(value>>((width-1u-j)*8u));
        }
        ++ordinal;
    }
    if(mode==3u || pre)t->frame.a[reg]=after;
    if(!load){t->store_address=at;t->store_bytes=bytes;t->store_block=1;}
    t->frame.pc=t->cursor;return CS_M68K_OK;
}
static cs_m68k_result jump(transaction *t,uint16_t word)
{
    uint32_t at;cs_m68k_result status=control_address(t,(word>>3)&7u,word&7u,&at);
    if(status!=CS_M68K_OK) return status;
    status=target(t,at);
    if(status!=CS_M68K_OK) return status;
    if((word&0x0040u)==0) {
        if(t->cursor>0xFFFFFEu || t->frame.a[7]<4) {
            t->report->memory=CS_GUEST_ADDRESS;return CS_M68K_ADDRESS;
        }
        status=stack_span(t,t->frame.a[7]-4,4);
        if(status!=CS_M68K_OK) return status;
        status=preflight_store(t,t->frame.a[7]-4,4,t->cursor);
        if(status!=CS_M68K_OK) return status;
        t->frame.a[7]-=4;t->report->subroutine=1;
    }
    t->frame.pc=at;t->report->branch_taken=1;return CS_M68K_OK;
}
static cs_m68k_result address_instruction(transaction *t,uint16_t word)
{
    uint32_t at;cs_m68k_result status=control_address(t,(word>>3)&7u,word&7u,&at);
    if(status!=CS_M68K_OK) return status;
    if((word&0xF1C0u)==0x41C0u) t->frame.a[(word>>9)&7u]=at;
    else {
        if(t->frame.a[7]<4) {t->report->memory=CS_GUEST_ADDRESS;return CS_M68K_ADDRESS;}
        uint32_t slot=t->frame.a[7]-4;
        status=stack_span(t,slot,4);
        if(status!=CS_M68K_OK) return status;
        status=preflight_store(t,slot,4,at);
        if(status!=CS_M68K_OK) return status;
        t->frame.a[7]=slot;
    }
    t->frame.pc=t->cursor;return CS_M68K_OK;
}
static cs_m68k_result frame_instruction(transaction *t,uint16_t word)
{
    unsigned reg=word&7u;
    /* A7 alias ordering is outside the admitted bounded profile. */
    if(reg==7) return CS_M68K_OPCODE;
    uint32_t slot,value;cs_m68k_result status;
    if((word&8u)==0) {
        status=extension(t,2,&value);
        if(status!=CS_M68K_OK) return status;
        if(t->frame.a[7]<4) {t->report->memory=CS_GUEST_ADDRESS;return CS_M68K_ADDRESS;}
        slot=t->frame.a[7]-4;
        status=stack_span(t,slot,4);
        if(status!=CS_M68K_OK) return status;
        status=preflight_store(t,slot,4,t->frame.a[reg]);
        if(status!=CS_M68K_OK) return status;
        status=add_offset(t,slot,sign_extend(value,16),&t->frame.a[7]);
        if(status!=CS_M68K_OK) return status;
        t->frame.a[reg]=slot;
    } else {
        slot=t->frame.a[reg];
        status=stack_span(t,slot,4);
        if(status!=CS_M68K_OK) return status;
        status=read_value(t,slot,4,CS_GUEST_READ,&value,CS_M68K_GUARD_READ);
        if(status!=CS_M68K_OK) return status;
        status=add_offset(t,slot,4,&t->frame.a[7]);
        if(status!=CS_M68K_OK) return status;
        t->frame.a[reg]=value;
    }
    t->frame.pc=t->cursor;return CS_M68K_OK;
}
static cs_m68k_result aline(transaction *t,cs_trap_gateway *g,uint16_t word)
{
    cs_m68k_bus_report *r=t->report;cs_guest_view view;
    if(t->frame.a[7]<6 || (t->frame.a[7]&1u)!=0) {
        r->memory=CS_GUEST_ADDRESS;return CS_M68K_ADDRESS;
    }
    r->address=t->frame.a[7]-6;r->bytes=6;r->access=CS_GUEST_WRITE;
    cs_m68k_result bounded=stack_span(t,r->address,6);
    if(bounded!=CS_M68K_OK) return bounded;
    r->memory=cs_guest_window(t->map,r->address,6,CS_GUEST_WRITE,&view);
    if(r->memory!=CS_GUEST_OK) return CS_M68K_ADDRESS;
    cs_m68k_result status;
    if(t->options!=0 && t->options->dispatch!=0) {
        r->cpu.service_called=1;
        cs_trap_result result=t->options->dispatch(t->options->context,word,&t->frame,&r->cpu.service);
        status=result==CS_TRAP_OK?CS_M68K_OK:CS_M68K_SERVICE;
        if(status==CS_M68K_OK) t->frame.pc+=2;
    } else status=cs_m68k_aline(g,word,&t->frame,&r->cpu);
    if(status!=CS_M68K_OK) return status;
    t->store=view.writable;t->store_bytes=6;
    t->data[0]=(uint8_t)(t->frame.sr>>8);t->data[1]=(uint8_t)t->frame.sr;
    for(unsigned i=0;i<4;++i) t->data[i+2]=(uint8_t)(t->frame.pc>>((3u-i)*8u));
    return CS_M68K_OK;
}
static cs_m68k_result step(const cs_guest_map *m,cs_trap_gateway *g,
    cs_trap_frame *f,cs_m68k_bus_report *r,const cs_m68k_bus_options *options,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard,unsigned admitted,
    uint32_t token,uint32_t root_slot,const cs_m68k_bus_backend *backend,
    const cs_m68k_transfer_backend *transfer)
{
    if((backend==0 && (m==0 || g==0)) || f==0 || r==0) return CS_M68K_ARGUMENT;
    if(options!=0 && options->data_policy!=CS_M68K_STRICT && options->data_policy!=CS_M68K_DATA24)
        return CS_M68K_ARGUMENT;
    begin(r,f);r->memory=backend!=0?backend->validate(backend->context):cs_guest_validate(m);
    if(r->memory!=CS_GUEST_OK) return done(r,CS_M68K_ADDRESS);
    if(limits!=0) {
        cs_guest_view view;
        if(limits->size==0 || ((limits->base|limits->size)&1u)!=0 ||
            limits->base>=0x1000000u || limits->size>0x1000000u-limits->base ||
            (backend!=0?backend->span(backend->context,limits->base,limits->size,CS_GUEST_READ|CS_GUEST_WRITE):
                cs_guest_window(m,limits->base,limits->size,CS_GUEST_READ|CS_GUEST_WRITE,&view))!=CS_GUEST_OK ||
            (f->a[7]&1u)!=0 || f->a[7]<limits->base || f->a[7]>limits->base+limits->size)
            {r->memory=CS_GUEST_ADDRESS;return done(r,CS_M68K_ADDRESS);}
    }
    if((f->pc&1u)!=0 || f->pc>0xFFFFFCu) return done(r,CS_M68K_ADDRESS);
    if((f->sr&0xA000u)!=0x2000u) return done(r,CS_M68K_MODE);
    if(guard!=0 && (f->sr&0xA700u)!=0x2700u) return done(r,CS_M68K_MODE);
    transaction t;t.map=m;t.report=r;t.cursor=f->pc;t.store=0;t.store_bytes=0;
    t.backend=backend;t.transfer=transfer;t.store_block=0;t.store_address=0;t.store_value=0;
    t.options=options;t.limits=limits;t.guard=guard;t.before=f;
    t.admitted=admitted;t.token=token;t.root_slot=root_slot;
    copy_frame(&t.frame,f);
    uint32_t fetched;cs_m68k_result status=read_value(&t,t.cursor,2,
        CS_GUEST_READ|CS_GUEST_EXECUTE,&fetched,CS_M68K_GUARD_OPCODE);
    if(status!=CS_M68K_OK) return done(r,status);
    t.cursor+=2;
    uint16_t word=(uint16_t)fetched;r->cpu.word=word;
    unsigned kind=word>>12;
    status=permit(&t,CS_M68K_GUARD_INSTRUCTION,f->pc,2,CS_GUEST_READ|CS_GUEST_EXECUTE);
    if(status!=CS_M68K_OK) return done(r,status);
    /* A null legacy dispatch still reaches the native gateway. Guarded stepping
     * refuses the entire A-line class before either service route is entered. */
    if((guard!=0 || backend!=0) && kind==10) return done(r,CS_M68K_POLICY);
    if(kind==0) {
        status=((word&0x0100u) || (word>>8)==8u)?bit_operation(&t,word):immediate(&t,word);
        t.frame.pc=t.cursor;
    }
    else if(kind>=1 && kind<=3) {status=move(&t,word);t.frame.pc=t.cursor;}
    else if(kind==8 || kind==9 || kind==11 || kind==12 || kind==13) {
        status=register_alu(&t,word);t.frame.pc=t.cursor;
    }
    else if(kind==6) status=branch(&t,word);
    else if((word&0xF0F8u)==0x50C8u)status=counted_branch(&t,word);
    else if(kind==5 && (word&0xc0u)==0xc0u) {status=set_condition(&t,word);t.frame.pc=t.cursor;}
    else if(kind==14) {status=shift_rotate(&t,word);t.frame.pc=t.cursor;}
    else if(kind==5 || (word>>8)==0x42u || (word>>8)==0x4au ||
            (((word>>8)==0x44u || (word>>8)==0x46u) && (word&0xc0u)!=0xc0u)) {
        status=quick_or_unary(&t,word);t.frame.pc=t.cursor;
    }
    else if((word&0xffc0u)==0x40c0u || (word&0xffc0u)==0x44c0u || (word&0xffc0u)==0x46c0u) {
        status=status_move(&t,word);t.frame.pc=t.cursor;
    }
    else if((word&0xfff8u)==0x4840u || (word&0xffb8u)==0x4880u) {
        swap_or_extend(&t,word);t.frame.pc=t.cursor;
    }
    else if((word&0xFB80u)==0x4880u)status=multiple_registers(&t,word);
    else if((word&0xF100u)==0x7000u) {
        uint32_t value=word&0xFFu;
        if(value>=128) value|=0xFFFFFF00u;
        t.frame.d[(word>>9)&7u]=value;flags(&t.frame,value,4);t.frame.pc=t.cursor;
    }
    else if(word==0x4E71u) t.frame.pc=t.cursor;
    else if(word==0x4E75u) status=return_instruction(&t);
    else if((word&0xF1C0u)==0x41C0u || (word&0xFFC0u)==0x4840u) status=address_instruction(&t,word);
    else if((word&0xFFF0u)==0x4E50u) status=frame_instruction(&t,word);
    else if((word&0xFFC0u)==0x4E80u || (word&0xFFC0u)==0x4EC0u) status=jump(&t,word);
    else if(kind==10) status=aline(&t,g,word);
    else status=CS_M68K_OPCODE;
    if(status!=CS_M68K_OK) return done(r,status);
    /* A-line's successful service is the final fallible operation. Other
     * instructions still check their computed continuation before any write. */
    if(t.frame.pc>0xFFFFFEu || (t.frame.pc&1u)!=0) return done(r,CS_M68K_ADDRESS);
    if(limits!=0 && ((t.frame.a[7]&1u)!=0 || t.frame.a[7]<limits->base ||
        t.frame.a[7]>limits->base+limits->size)) {
        r->memory=CS_GUEST_ADDRESS;return done(r,CS_M68K_ADDRESS);
    }
    if(guard!=0 && (t.frame.sr&0xA700u)!=0x2700u) return done(r,CS_M68K_MODE);
    status=permit(&t,CS_M68K_GUARD_COMMIT,t.frame.pc,0,0);
    if(status!=CS_M68K_OK) return done(r,status);
    if(t.backend!=0 && t.store_bytes!=0) {
        /* A guarded backend has no service effects. Its final whole-transfer
         * write may refuse atomically; frame publication still has not begun. */
        if(t.store_block)r->memory=t.transfer->write_bytes(t.backend->context,t.store_address,t.store_bytes,t.data);
        else {
        r->memory=t.backend->write(t.backend->context,t.store_address,t.store_bytes,t.store_value);
        }
        if(r->memory!=CS_GUEST_OK) {
            r->address=t.store_address;r->bytes=t.store_bytes;r->access=CS_GUEST_WRITE;
            return done(r,CS_M68K_ADDRESS);
        }
    } else for(unsigned i=0;i<t.store_bytes;++i) t.store[i]=t.data[i];
    copy_frame(f,&t.frame);return done(r,CS_M68K_OK);
}
cs_m68k_result cs_m68k_bus_step_options(const cs_guest_map *m,cs_trap_gateway *g,
    cs_trap_frame *f,cs_m68k_bus_report *r,const cs_m68k_bus_options *options)
{return step(m,g,f,r,options,0,0,0,0,0,0,0);}
cs_m68k_result cs_m68k_bus_step_bounded(const cs_guest_map *m,cs_trap_gateway *g,
    cs_trap_frame *f,cs_m68k_bus_report *r,const cs_m68k_bus_options *options,
    const cs_m68k_stack_limits *limits)
{if(limits==0) return CS_M68K_ARGUMENT;return step(m,g,f,r,options,limits,0,0,0,0,0,0);}
cs_m68k_result cs_m68k_bus_step(const cs_guest_map *m,cs_trap_gateway *g,
    cs_trap_frame *f,cs_m68k_bus_report *r)
{return cs_m68k_bus_step_options(m,g,f,r,0);}

typedef struct {uintptr_t at;size_t bytes;} native_span;
/* C99 native compilers use owned member-offset queries. On the admitted
 * ABIs these offsets are the corresponding type alignments. Keep the C11
 * query where available; no reserved keyword is redefined. */
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
#define CS_BUS_ALIGNMENT(type) _Alignof(type)
#else
#define CS_BUS_ALIGNMENT_TYPE(type) \
    typedef struct {unsigned char prefix;type value;} cs_bus_alignment_##type; \
    typedef char cs_bus_alignment_check_##type[ \
        (offsetof(cs_bus_alignment_##type,value)!=0 && \
        (offsetof(cs_bus_alignment_##type,value)& \
        (offsetof(cs_bus_alignment_##type,value)-1u))==0)?1:-1]
CS_BUS_ALIGNMENT_TYPE(cs_guest_map);
CS_BUS_ALIGNMENT_TYPE(cs_trap_gateway);
CS_BUS_ALIGNMENT_TYPE(cs_trap_frame);
CS_BUS_ALIGNMENT_TYPE(cs_m68k_bus_report);
CS_BUS_ALIGNMENT_TYPE(cs_m68k_stack_limits);
CS_BUS_ALIGNMENT_TYPE(cs_m68k_guard);
CS_BUS_ALIGNMENT_TYPE(cs_guest_region);
CS_BUS_ALIGNMENT_TYPE(cs_m68k_bus_backend);
CS_BUS_ALIGNMENT_TYPE(cs_m68k_transfer_backend);
#define CS_BUS_ALIGNMENT(type) offsetof(cs_bus_alignment_##type,value)
#endif
static int span(native_span *out,const void *object,size_t bytes)
{
    uintptr_t at=(uintptr_t)object;
    if(object==0 || bytes==0 || bytes>UINTPTR_MAX-at) return 0;
    out->at=at;out->bytes=bytes;return 1;
}
static int overlaps(native_span a,native_span b)
{return a.at<b.at+b.bytes && b.at<a.at+a.bytes;}
static int envelope(const cs_guest_map *m,const cs_trap_gateway *g,
    const cs_trap_frame *f,const cs_m68k_bus_report *r,
    const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard)
{
    native_span controls[8];size_t n=6;
    if(!span(&controls[0],m,sizeof *m) || !span(&controls[1],g,sizeof *g) ||
        !span(&controls[2],f,sizeof *f) || !span(&controls[3],r,sizeof *r) ||
        !span(&controls[4],limits,sizeof *limits) || !span(&controls[5],guard,sizeof *guard)) return 0;
    if(((uintptr_t)m&(CS_BUS_ALIGNMENT(cs_guest_map)-1u))!=0 ||
        ((uintptr_t)g&(CS_BUS_ALIGNMENT(cs_trap_gateway)-1u))!=0 ||
        ((uintptr_t)f&(CS_BUS_ALIGNMENT(cs_trap_frame)-1u))!=0 ||
        ((uintptr_t)r&(CS_BUS_ALIGNMENT(cs_m68k_bus_report)-1u))!=0 ||
        ((uintptr_t)limits&(CS_BUS_ALIGNMENT(cs_m68k_stack_limits)-1u))!=0 ||
        ((uintptr_t)guard&(CS_BUS_ALIGNMENT(cs_m68k_guard)-1u))!=0) return 0;
    if(m->count==0 || m->count>CS_GUEST_MAX_REGIONS ||
        ((uintptr_t)m->regions&(CS_BUS_ALIGNMENT(cs_guest_region)-1u))!=0 ||
        !span(&controls[n++],m->regions,m->count*sizeof *m->regions)) return 0;
    if(guard->check==0 || ((guard->context==0)!=(guard->context_bytes==0))) return 0;
    if(guard->context!=0 && !span(&controls[n++],guard->context,guard->context_bytes)) return 0;
    for(size_t i=0;i<n;++i) for(size_t j=0;j<i;++j)
        if(overlaps(controls[i],controls[j])) return 0;
    if(cs_guest_validate(m)!=CS_GUEST_OK) return 0;
    for(size_t i=0;i<m->count;++i) {
        native_span backing;
        /* A 32-bit guest extent must fit one native object before narrowing
         * to size_t or performing pointer arithmetic on a C16 target. */
        if((sizeof(size_t)<sizeof(uint32_t) && m->regions[i].size>(uint32_t)SIZE_MAX) ||
            (sizeof(ptrdiff_t)<=sizeof(uint32_t) && m->regions[i].size>(uint32_t)PTRDIFF_MAX) ||
            !span(&backing,m->regions[i].bytes,(size_t)m->regions[i].size)) return 0;
        for(size_t j=0;j<n;++j) if(overlaps(backing,controls[j])) return 0;
        for(size_t j=0;j<i;++j) {
            native_span previous;
            if(!span(&previous,m->regions[j].bytes,(size_t)m->regions[j].size) ||
                overlaps(backing,previous)) return 0;
        }
    }
    return 1;
}
cs_m68k_result cs_m68k_bus_step_guarded(const cs_guest_map *m,cs_trap_gateway *g,
    cs_trap_frame *f,cs_m68k_bus_report *r,const cs_m68k_stack_limits *limits,
    const cs_m68k_guard *guard)
{
    /* No output publication until all native extents and aliases are safe. */
    if(!envelope(m,g,f,r,limits,guard)) return CS_M68K_ARGUMENT;
    return step(m,g,f,r,0,limits,guard,0,0,0,0,0);
}
cs_m68k_result cs_m68k_bus_step_admitted(const cs_guest_map *m,cs_trap_gateway *g,
    cs_trap_frame *f,cs_m68k_bus_report *r,const cs_m68k_stack_limits *limits,
    const cs_m68k_guard *guard,uint32_t token,uint32_t root_slot)
{
    if(!envelope(m,g,f,r,limits,guard) || (token&1u) || token>0xFFFFF8u ||
        (root_slot&1u) || root_slot<limits->base || limits->size<4 ||
        root_slot-limits->base>limits->size-4u) return CS_M68K_ARGUMENT;
    return step(m,g,f,r,0,limits,guard,1,token,root_slot,0,0);
}
cs_m68k_result cs_m68k_bus_guard_validate(const cs_guest_map *m,cs_trap_gateway *g,
    cs_trap_frame *f,cs_m68k_bus_report *r,const cs_m68k_stack_limits *limits,
    const cs_m68k_guard *guard)
{return envelope(m,g,f,r,limits,guard)?CS_M68K_OK:CS_M68K_ARGUMENT;}

static int backend_envelope(const cs_m68k_bus_backend *b,size_t descriptor_bytes,size_t alignment,const cs_trap_frame *f,
    const cs_m68k_bus_report *r,const cs_m68k_stack_limits *limits,const cs_m68k_guard *guard)
{
    native_span controls[7];size_t count=6;
    if(!span(&controls[0],b,descriptor_bytes) || !span(&controls[1],f,sizeof *f) ||
        !span(&controls[2],r,sizeof *r) || !span(&controls[3],limits,sizeof *limits) ||
        !span(&controls[4],guard,sizeof *guard)) return 0;
    if(((uintptr_t)b&(alignment-1u))!=0 ||
        ((uintptr_t)f&(CS_BUS_ALIGNMENT(cs_trap_frame)-1u))!=0 ||
        ((uintptr_t)r&(CS_BUS_ALIGNMENT(cs_m68k_bus_report)-1u))!=0 ||
        ((uintptr_t)limits&(CS_BUS_ALIGNMENT(cs_m68k_stack_limits)-1u))!=0 ||
        ((uintptr_t)guard&(CS_BUS_ALIGNMENT(cs_m68k_guard)-1u))!=0) return 0;
    if(b->validate==0 || b->span==0 || b->read==0 || b->write==0 ||
        !span(&controls[5],b->context,b->context_bytes) || guard->check==0 ||
        ((guard->context==0)!=(guard->context_bytes==0))) return 0;
    if(guard->context!=0 && !span(&controls[count++],guard->context,guard->context_bytes)) return 0;
    for(size_t i=0;i<count;++i) for(size_t j=0;j<i;++j)
        if(overlaps(controls[i],controls[j])) return 0;
    return 1;
}
cs_m68k_result cs_m68k_bus_step_backend(const cs_m68k_bus_backend *backend,
    cs_trap_frame *frame,cs_m68k_bus_report *report,const cs_m68k_stack_limits *limits,
    const cs_m68k_guard *guard)
{
    if(!backend_envelope(backend,sizeof *backend,CS_BUS_ALIGNMENT(cs_m68k_bus_backend),
        frame,report,limits,guard)) return CS_M68K_ARGUMENT;
    return step(0,0,frame,report,0,limits,guard,0,0,0,backend,0);
}
cs_m68k_result cs_m68k_bus_step_transfer(const cs_m68k_transfer_backend *backend,
    cs_trap_frame *frame,cs_m68k_bus_report *report,const cs_m68k_stack_limits *limits,
    const cs_m68k_guard *guard)
{
    if(backend==0 || ((uintptr_t)backend&(CS_BUS_ALIGNMENT(cs_m68k_transfer_backend)-1u))!=0)
        return CS_M68K_ARGUMENT;
    if(!backend_envelope(&backend->scalar,sizeof *backend,CS_BUS_ALIGNMENT(cs_m68k_transfer_backend),
        frame,report,limits,guard) || backend->write_bytes==0)return CS_M68K_ARGUMENT;
    return step(0,0,frame,report,0,limits,guard,0,0,0,&backend->scalar,backend);
}
