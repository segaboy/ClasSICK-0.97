/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. Original synthetic fixtures. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../personality/system1/startup-get-resource.h"

/* The core never touches the medium directly: this test supplies the fork reader
 * the volume layer normally provides and checks lookup, caching and every refusal. */
static unsigned checks;
#define REQUIRE(x) do {++checks;if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);exit(1);}} while(0)

enum {DATA_AT=0x100,PAYLOAD=700,MAP_BYTES=82,IMAGE_MAX=4096};
static uint8_t image[IMAGE_MAX],base_image[IMAGE_MAX];
static uint32_t image_bytes,reads,fail_call;
static uint32_t last_offset;

cs_mfsv_result cs_mfsv_fork_read(const cs_mfsv_volume *volume,cs_mfsv_workspace *scratch,const cs_mfs_entry *entry,
    cs_mfsv_fork fork,uint32_t offset,size_t count,uint8_t *output,size_t output_capacity,uint8_t *staging,
    size_t staging_capacity)
{
    (void)volume;(void)scratch;(void)staging;(void)staging_capacity;
    ++reads;last_offset=offset;
    if(fail_call && reads==fail_call)return CS_MFSV_IO;
    if(fork!=CS_MFSV_RESOURCE || count>output_capacity || offset>entry->resource_logical ||
       count>entry->resource_logical-offset)return CS_MFSV_RANGE;
    memcpy(output,image+offset,count);
    return CS_MFSV_OK;
}

static void put16(uint8_t *p,unsigned v){p[0]=(uint8_t)(v>>8);p[1]=(uint8_t)v;}
static void put32(uint8_t *p,uint32_t v){for(unsigned i=0;i<4u;++i)p[i]=(uint8_t)(v>>((3u-i)*8u));}
static uint8_t pattern(unsigned i){return (uint8_t)(i*7u+3u);}
static void record(uint8_t *r,int id,unsigned attributes,unsigned offset)
{
    put16(r,(unsigned)id&0xffffu);put16(r+2,0xffffu);r[4]=(uint8_t)attributes;
    r[5]=(uint8_t)(offset>>16);r[6]=(uint8_t)(offset>>8);r[7]=(uint8_t)offset;put32(r+8,0);
}
/* OWN1: id -7 (700 bytes, sysHeap) and id -8 (empty). OWN2: id 128 (three bytes). */
static void build(void)
{
    uint32_t data_bytes=PAYLOAD+4u+4u+4u+3u,map_at=DATA_AT+data_bytes;
    uint8_t *m;
    memset(image,0,sizeof image);
    put32(image,DATA_AT);put32(image+4,map_at);put32(image+8,data_bytes);put32(image+12,MAP_BYTES);
    put32(image+DATA_AT,PAYLOAD);
    for(unsigned i=0;i<PAYLOAD;++i)image[DATA_AT+4u+i]=pattern(i);
    put32(image+DATA_AT+PAYLOAD+4u,0);
    put32(image+DATA_AT+PAYLOAD+8u,3);image[DATA_AT+PAYLOAD+12u]=0xa1;image[DATA_AT+PAYLOAD+13u]=0xb2;image[DATA_AT+PAYLOAD+14u]=0xc3;
    m=image+map_at;memcpy(m,image,16);
    put16(m+24,28);put16(m+26,MAP_BYTES);
    put16(m+28,1);                                   /* two types */
    memcpy(m+30,"OWN1",4);put16(m+34,1);put16(m+36,18);
    memcpy(m+38,"OWN2",4);put16(m+42,0);put16(m+44,42);
    record(m+28+18,-7,0x40,0);record(m+28+30,-8,0,PAYLOAD+4u);record(m+28+42,128,0,PAYLOAD+8u);
    image_bytes=map_at+MAP_BYTES;
    memcpy(base_image,image,sizeof image);
}
static uint32_t map_at(void){return DATA_AT+PAYLOAD+4u+4u+4u+3u;}

typedef struct {
    cs_startup_get_work work;cs_mfsv_volume volume;cs_mfsv_workspace scratch;cs_startup_fork_slot fork;
    uint8_t map[2048],staging[2048];
} fixture;
static void setup(fixture *f)
{
    memset(f,0,sizeof *f);cs_startup_get_reset(&f->work);
    f->fork.reference=3;f->fork.entry.resource_logical=image_bytes;
    reads=0;fail_call=0;
}
static cs_get_outcome locate(fixture *f,uint32_t type,int id,cs_get_plan *plan)
{
    return cs_startup_get_locate(&f->work,&f->volume,&f->scratch,&f->fork,f->map,sizeof f->map,f->staging,
        sizeof f->staging,type,(int16_t)id,plan);
}
#define OWN1 0x4f574e31u
#define OWN2 0x4f574e32u
static uint8_t seen[PAYLOAD+8];static unsigned deliveries,largest;
static void sink(uint32_t base,uint32_t offset,const uint8_t *bytes,unsigned count)
{
    REQUIRE(base==0x1234u);++deliveries;if(count>largest)largest=count;
    memcpy(seen+offset,bytes,count);
}
/* ReleaseResource's visitor: records the offsets it sees; stops when asked to. */
static uint32_t *walk_log;static unsigned walk_count,walk_stop_at;
static int find_visit(void *context,uint32_t record)
{
    (void)context;
    if(walk_log && walk_count<8u)walk_log[walk_count]=record;
    return walk_count++==walk_stop_at;
}
static void mutate_and_expect_stop_named(void (*edit)(void),const char *name)
{
    fixture f;cs_get_plan plan;
    memcpy(image,base_image,sizeof image);edit();setup(&f);
    if(locate(&f,OWN1,-7,&plan)!=CS_GET_STOP)fprintf(stderr,"mutation not refused: %s\n",name);
    REQUIRE(locate(&f,OWN1,-7,&plan)==CS_GET_STOP);
    memcpy(image,base_image,sizeof image);
}
#define mutate_and_expect_stop(edit) mutate_and_expect_stop_named(edit,#edit)
static void bad_names(void){put16(image+map_at()+26,MAP_BYTES+1);}
static void bad_types(void){put16(image+map_at()+24,26);}
static void bad_types_after_names(void){put16(image+map_at()+24,80);}
static void bad_type_count(void){put16(image+map_at()+28,200);}
static void bad_ref_start(void){put16(image+map_at()+36,200);}
static void bad_ref_entries(void){put16(image+map_at()+34,40);}
static void unsupported_preload(void){image[map_at()+28+18+4]=0x44;}
static void unsupported_indirect(void){image[map_at()+28+18+4]=0x80;}
static void data_offset_past_region(void){image[map_at()+28+18+5]=1;}
static void prefix_overruns_region(void){put32(image+DATA_AT,PAYLOAD+12u);}
static void prefix_huge(void){put32(image+DATA_AT,0xffffff00u);}
static void map_too_short(void){put32(image+12,29);}
static void map_before_header(void){put32(image+4,8);}
static void map_past_fork(void){put32(image+4,image_bytes);}
static void data_past_fork(void){put32(image+8,0x10000u);}
static void data_overlaps_map(void){put32(image,DATA_AT+PAYLOAD);}

int main(void)
{
    fixture f;cs_get_plan plan;uint32_t first_reads;
    build();
    /* A present resource: plan fields, byte-exact stream, one verify and one copy pass. */
    setup(&f);
    REQUIRE(locate(&f,OWN1,-7,&plan)==CS_GET_FOUND);
    REQUIRE(plan.length==PAYLOAD && plan.id==0xfff9u && plan.attributes==0x40u && plan.offset==DATA_AT+4u);
    REQUIRE(plan.record==28u+18u && f.work.map_length==MAP_BYTES && f.work.ready==1u);
    first_reads=reads;REQUIRE(first_reads==3u && last_offset==DATA_AT); /* header, map and length prefix */
    REQUIRE(cs_startup_get_stream(&f.work,&plan,0,0)==1);
    deliveries=0;largest=0;memset(seen,0xee,sizeof seen);
    REQUIRE(cs_startup_get_stream(&f.work,&plan,sink,0x1234u)==1);
    REQUIRE(deliveries==(PAYLOAD+CS_STARTUP_GET_CHUNK-1u)/CS_STARTUP_GET_CHUNK && largest==CS_STARTUP_GET_CHUNK);
    for(unsigned i=0;i<PAYLOAD;++i)REQUIRE(seen[i]==pattern(i));
    REQUIRE(seen[PAYLOAD]==0xee);
    /* The raw map is cached: a repeat lookup and the other records read only their prefixes. */
    reads=0;
    REQUIRE(locate(&f,OWN1,-8,&plan)==CS_GET_FOUND && plan.length==0 && plan.attributes==0 && reads==1u);
    deliveries=0;REQUIRE(cs_startup_get_stream(&f.work,&plan,sink,0x1234u)==1 && deliveries==0);
    REQUIRE(locate(&f,OWN2,128,&plan)==CS_GET_FOUND && plan.length==3u && plan.record==28u+42u);
    deliveries=0;largest=0;REQUIRE(cs_startup_get_stream(&f.work,&plan,sink,0x1234u)==1 && largest==3u);
    REQUIRE(seen[0]==0xa1 && seen[1]==0xb2 && seen[2]==0xc3);
    /* Absent type, absent ID and a type with ID in another type are ordinary NIL results. */
    reads=0;
    REQUIRE(locate(&f,0x4f574e39u,-7,&plan)==CS_GET_ABSENT && reads==0u);
    REQUIRE(locate(&f,OWN1,128,&plan)==CS_GET_ABSENT && locate(&f,OWN2,-7,&plan)==CS_GET_ABSENT && reads==0u);
    /* A map with no types. */
    memcpy(image,base_image,sizeof image);put16(image+map_at()+28,0xffffu);setup(&f);
    REQUIRE(locate(&f,OWN1,-7,&plan)==CS_GET_ABSENT);
    memcpy(image,base_image,sizeof image);
    /* A refusal never writes the plan. */
    memset(&plan,0x5a,sizeof plan);setup(&f);
    REQUIRE(locate(&f,OWN2,-7,&plan)==CS_GET_ABSENT);
    for(unsigned i=0;i<sizeof plan;++i)REQUIRE(((uint8_t *)&plan)[i]==0x5a);
    /* Damaged forks stop. Each case starts from the same good image. */
    mutate_and_expect_stop(bad_names);mutate_and_expect_stop(bad_types);mutate_and_expect_stop(bad_types_after_names);
    mutate_and_expect_stop(bad_type_count);mutate_and_expect_stop(bad_ref_start);mutate_and_expect_stop(bad_ref_entries);
    mutate_and_expect_stop(unsupported_preload);mutate_and_expect_stop(unsupported_indirect);
    mutate_and_expect_stop(data_offset_past_region);mutate_and_expect_stop(prefix_overruns_region);
    mutate_and_expect_stop(prefix_huge);mutate_and_expect_stop(map_too_short);mutate_and_expect_stop(map_before_header);
    mutate_and_expect_stop(map_past_fork);mutate_and_expect_stop(data_past_fork);mutate_and_expect_stop(data_overlaps_map);
    /* A fork shorter than its header, and a map larger than the caller's buffer. */
    setup(&f);f.fork.entry.resource_logical=15;REQUIRE(locate(&f,OWN1,-7,&plan)==CS_GET_STOP);
    setup(&f);REQUIRE(cs_startup_get_locate(&f.work,&f.volume,&f.scratch,&f.fork,f.map,MAP_BYTES-1u,f.staging,
        sizeof f.staging,OWN1,-7,&plan)==CS_GET_STOP);
    /* Read failures: header, map, prefix; then a stream failure on each of its chunks. */
    for(unsigned call=1;call<=3u;++call){setup(&f);fail_call=call;REQUIRE(locate(&f,OWN1,-7,&plan)==CS_GET_STOP);}
    for(unsigned call=1;call<=3u;++call){
        setup(&f);REQUIRE(locate(&f,OWN1,-7,&plan)==CS_GET_FOUND);
        reads=0;fail_call=call;REQUIRE(cs_startup_get_stream(&f.work,&plan,0,0)==0);
    }
    /* A failed first load leaves the state unready, so the next call retries cleanly. */
    setup(&f);fail_call=2;REQUIRE(locate(&f,OWN1,-7,&plan)==CS_GET_STOP && f.work.ready==0u);
    fail_call=0;REQUIRE(locate(&f,OWN1,-7,&plan)==CS_GET_FOUND && f.work.ready==1u);
    /* Another fork or another buffer than the cached one is refused. */
    setup(&f);REQUIRE(locate(&f,OWN1,-7,&plan)==CS_GET_FOUND);
    f.fork.reference=4;REQUIRE(locate(&f,OWN1,-7,&plan)==CS_GET_STOP);
    f.fork.reference=3;REQUIRE(locate(&f,OWN1,-7,&plan)==CS_GET_FOUND);
    {uint8_t other[2048];
     REQUIRE(cs_startup_get_locate(&f.work,&f.volume,&f.scratch,&f.fork,other,sizeof other,f.staging,sizeof f.staging,
        OWN1,-7,&plan)==CS_GET_STOP);}
    /* Argument refusals, and a free slot. */
    setup(&f);f.fork.reference=0;REQUIRE(locate(&f,OWN1,-7,&plan)==CS_GET_STOP);
    setup(&f);REQUIRE(cs_startup_get_locate(0,&f.volume,&f.scratch,&f.fork,f.map,sizeof f.map,f.staging,sizeof f.staging,
        OWN1,-7,&plan)==CS_GET_STOP);
    REQUIRE(cs_startup_get_locate(&f.work,&f.volume,&f.scratch,&f.fork,f.map,sizeof f.map,f.staging,sizeof f.staging,
        OWN1,-7,0)==CS_GET_STOP);
    REQUIRE(cs_startup_get_stream(0,&plan,0,0)==0);
    {cs_startup_get_work idle;cs_startup_get_reset(&idle);REQUIRE(cs_startup_get_stream(&idle,&plan,0,0)==0);}
    /* Sizing helpers: the extent is even and at least master pointer plus two bytes. */
    REQUIRE(cs_startup_get_extent(0)==6u && cs_startup_get_extent(1)==6u && cs_startup_get_extent(3)==8u);
    REQUIRE(cs_startup_get_extent(700)==704u);
    REQUIRE(cs_startup_get_zone(0x40,0x10000u)==CS_STARTUP_SYS_ZONE && cs_startup_get_zone(0,0x10000u)==0x10000u);
    /* ReleaseResource's walk (SPEC-0164): every reference record in file order, then a stop, then the refusals. */
    {
        uint32_t visited[8];unsigned seen_count=0;
        setup(&f);REQUIRE(cs_startup_get_find_record(&f.work,find_visit,&seen_count)==CS_GET_STOP);   /* nothing cached yet */
        REQUIRE(locate(&f,OWN1,-7,&plan)==CS_GET_FOUND);
        walk_log=visited;walk_count=0;walk_stop_at=99u;
        REQUIRE(cs_startup_get_find_record(&f.work,find_visit,0)==CS_GET_ABSENT && walk_count==3u);
        REQUIRE(visited[0]==28u+18u && visited[1]==28u+30u && visited[2]==28u+42u);
        walk_count=0;walk_stop_at=1u;                          /* the second visit stops the walk */
        REQUIRE(cs_startup_get_find_record(&f.work,find_visit,0)==CS_GET_FOUND && walk_count==2u);
        walk_count=0;walk_stop_at=0u;
        REQUIRE(cs_startup_get_find_record(&f.work,find_visit,0)==CS_GET_FOUND && walk_count==1u);
        REQUIRE(cs_startup_get_find_record(0,find_visit,0)==CS_GET_STOP && cs_startup_get_find_record(&f.work,0,0)==CS_GET_STOP);
        {cs_startup_get_work idle;cs_startup_get_reset(&idle);walk_count=0;
         REQUIRE(cs_startup_get_find_record(&idle,find_visit,0)==CS_GET_STOP && walk_count==0u);}
        /* Damaged cached lists are refused without a visit; each cached copy is damaged after a good load. */
        {
            uint8_t good[sizeof f.map];memcpy(good,f.map,sizeof good);     /* the cache is f.map itself */
            for(unsigned damage=0;damage<4u;++damage){
                walk_count=0;walk_stop_at=99u;
                if(damage==0)put16(f.map+24,26);                /* type list before its own count */
                if(damage==1)put16(f.map+28,200);               /* more types than the list holds */
                if(damage==2)put16(f.map+36,200);               /* reference list past the lists */
                if(damage==3)put16(f.map+34,40);                /* more references than fit */
                REQUIRE(cs_startup_get_find_record(&f.work,find_visit,0)==CS_GET_STOP);
                REQUIRE(damage>=2u || walk_count==0u);
                memcpy(f.map,good,sizeof good);
            }
            REQUIRE(cs_startup_get_find_record(&f.work,find_visit,0)==CS_GET_ABSENT);
        }
    }
    /* A handle block must be even, four bytes, and wholly inside allocated heap. */
    {
        cs_startup_heap heap;memset(&heap,0,sizeof heap);
        heap.system_next=CS_STARTUP_SYS_ZONE+0x100u;heap.application_next=CS_STARTUP_APP_ZONE+0x100u;
        REQUIRE(cs_startup_get_handle_inside(&heap,CS_STARTUP_SYS_ZONE+CS_MM_CELL_BYTES));
        REQUIRE(cs_startup_get_handle_inside(&heap,heap.system_next-4u) && !cs_startup_get_handle_inside(&heap,heap.system_next-2u));
        REQUIRE(!cs_startup_get_handle_inside(&heap,heap.system_next) && !cs_startup_get_handle_inside(&heap,CS_STARTUP_SYS_ZONE));
        REQUIRE(!cs_startup_get_handle_inside(&heap,CS_STARTUP_SYS_ZONE+CS_MM_CELL_BYTES+1u));
        REQUIRE(cs_startup_get_handle_inside(&heap,CS_STARTUP_APP_ZONE+CS_MM_CELL_BYTES));
        REQUIRE(cs_startup_get_handle_inside(&heap,heap.application_next-4u) && !cs_startup_get_handle_inside(&heap,heap.application_next));
        REQUIRE(!cs_startup_get_handle_inside(&heap,0) && !cs_startup_get_handle_inside(&heap,0x00010001u));
        REQUIRE(!cs_startup_get_handle_inside(0,CS_STARTUP_SYS_ZONE+CS_MM_CELL_BYTES));
    }
    printf("%u startup GetResource core checks passed\n",checks);
    return 0;
}
