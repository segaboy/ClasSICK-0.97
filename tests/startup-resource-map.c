/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#include "../personality/system1/startup-resource-map.h"
#include <stdio.h>
#include <string.h>

static unsigned checks;
#define CHECK(expr) do { ++checks; if(!(expr)) { fprintf(stderr,"line %d: %s\n",__LINE__,#expr);return 1; } } while(0)
enum { MAP_AT=1460, MAP_BYTES=650, FILE_BYTES=2200 };
static const uint8_t wanted[]="System";
static const unsigned chain_lbas[]={6,9,7,10,8};
static uint8_t disk[12][512],map[1024],staging[1024];
static unsigned reads[12],fail_lba;
static cs_mfsv_volume volume;
static cs_mfsv_workspace work;
static cs_startup_resource_map descriptor;

static void word(uint8_t *p,unsigned value)
{
    p[0]=(uint8_t)(value>>8);p[1]=(uint8_t)value;
}
static void longword(uint8_t *p,uint32_t value)
{
    word(p,(unsigned)(value>>16));word(p+2,(unsigned)value);
}
static cs_block_io_result read_block(void *context,uint32_t lba,uint8_t *out)
{
    (void)context;
    if(lba>=12)return CS_BLOCK_IO_UNAVAILABLE;
    ++reads[lba];
    if(lba==fail_lba){memset(out,0xee,71);return CS_BLOCK_IO_ERROR;}
    memcpy(out,disk[lba],512);
    return CS_BLOCK_IO_OK;
}
static void file_entry(uint8_t *p,unsigned version,uint32_t id)
{
    p[0]=0x80;p[1]=(uint8_t)version;
    longword(p+18,id);word(p+32,2);longword(p+34,FILE_BYTES);longword(p+38,2560);
    p[50]=6;memcpy(p+51,"sYsTem",6);
}
static void put_fork(unsigned offset,uint8_t value)
{
    disk[chain_lbas[offset/512]][offset%512]=value;
}
static int fixture(void)
{
    const cs_block_device device={12,read_block,NULL};
    memset(disk,0,sizeof disk);
    uint8_t *mdb=disk[2];
    word(mdb,0xd2d7);word(mdb+12,2);word(mdb+14,4);word(mdb+16,1);
    word(mdb+18,6);longword(mdb+20,512);longword(mdb+24,512);
    word(mdb+28,6);longword(mdb+30,18);word(mdb+34,1);mdb[36]=1;mdb[37]='V';
    /* Allocation blocks 2 -> 5 -> 3 -> 6 -> 4 -> EOF, block 7 free. */
    const uint8_t packed[]={0x00,0x50,0x06,0x00,0x10,0x03,0x00,0x40,0x00};
    memcpy(mdb+64,packed,sizeof packed);
    file_entry(disk[4],5,11);file_entry(disk[4]+58,0,12);
    longword(disk[6],512);longword(disk[6]+4,MAP_AT);
    longword(disk[6]+8,512);longword(disk[6]+12,MAP_BYTES);
    for(unsigned i=0;i<MAP_BYTES;++i)put_fork(MAP_AT+i,(uint8_t)(i*59u+37u));
    /* Leave an empty type list and retain recognizable map-only bytes. */
    put_fork(MAP_AT+24,0);put_fork(MAP_AT+25,28);put_fork(MAP_AT+26,0);
    put_fork(MAP_AT+27,30);put_fork(MAP_AT+28,255);put_fork(MAP_AT+29,255);
    fail_lba=UINT16_MAX;
    CHECK(cs_mfsv_mount(&device,&work,&volume)==CS_MFSV_OK);
    memset(reads,0,sizeof reads);
    memset(map,0xa5,sizeof map);memset(staging,0xbc,sizeof staging);
    memset(&descriptor,0xc9,sizeof descriptor);
    return 0;
}
static cs_mfsv_result request(const uint8_t *name,size_t length,size_t map_size,size_t stage_size)
{
    return cs_startup_resource_map_read(&volume,&work,name,length,map,map_size,staging,stage_size,&descriptor);
}
static cs_mfsv_result read_map(void)
{
    return request(wanted,6,sizeof map,sizeof staging);
}
static int unchanged(const void *buffer,size_t count,uint8_t value)
{
    const uint8_t *p=buffer;
    for(size_t i=0;i<count;++i)if(p[i]!=value)return 0;
    return 1;
}
static int published(void)
{
    CHECK(descriptor.file_id==12 && descriptor.fork_length==FILE_BYTES);
    CHECK(descriptor.data_offset==512 && descriptor.data_length==512);
    CHECK(descriptor.map_offset==MAP_AT && descriptor.map_length==MAP_BYTES);
    for(unsigned i=0;i<MAP_BYTES;++i){
        unsigned at=MAP_AT+i;
        CHECK(map[i]==disk[chain_lbas[at/512]][at%512]);
    }
    CHECK(unchanged(map+MAP_BYTES,sizeof map-MAP_BYTES,0xa5));
    CHECK(reads[4]==1 && !reads[9] && !reads[11]);
    return 0;
}
static int refused(cs_mfsv_result actual,cs_mfsv_result expected)
{
    CHECK(actual==expected);
    CHECK(unchanged(map,sizeof map,0xa5));
    CHECK(unchanged(&descriptor,sizeof descriptor,0xc9));
    return 0;
}
/* A separate sparse fixture puts the map above 64 KiB inside one large
 * allocation block. Any catch-all read would conceal offset truncation. */
static cs_block_io_result wide_read(void *context,uint32_t lba,uint8_t *out)
{
    if(lba<=6)return read_block(context,lba,out);
    if(lba>=136 && lba<=138)return read_block(context,chain_lbas[lba-134],out);
    return CS_BLOCK_IO_UNAVAILABLE;
}
static int wide_offset(void)
{
    const cs_block_device device={262,wide_read,NULL};
    CHECK(!fixture());
    word(disk[2]+18,1);longword(disk[2]+20,131072);word(disk[2]+34,0);
    memset(disk[2]+64,0,9);disk[2][65]=0x10; /* Block 2 -> EOF. */
    longword(disk[4]+58+34,70000);longword(disk[4]+58+38,131072);
    longword(disk[6]+4,65536u+MAP_AT);
    CHECK(cs_mfsv_mount(&device,&work,&volume)==CS_MFSV_OK);
    CHECK(read_map()==CS_MFSV_OK);
    CHECK(descriptor.fork_length==70000 && descriptor.map_offset==65536u+MAP_AT);
    for(unsigned i=0;i<MAP_BYTES;++i){
        unsigned at=MAP_AT+i;
        CHECK(map[i]==disk[chain_lbas[at/512]][at%512]);
    }
    return 0;
}
static int map_plan(void)
{
    uint8_t raw[96], before[sizeof raw];
    cs_startup_resource_map info = {12, 70100, 256, 65536, 70000, sizeof raw};
    cs_startup_heap heap;
    uint32_t handle = 0xfeedbeef;
    memset(raw, 0, sizeof raw);
    memset(raw, 0xbb, 22); /* On-disk reserved bytes have no pointer authority. */
    word(raw+24,28); word(raw+26,78); word(raw+28,0);
    memcpy(raw+30,"TEST",4); word(raw+34,1); word(raw+36,10);
    word(raw+40,0xffff); word(raw+52,0);
    raw[43]=0; raw[44]=0xfe; raw[45]=0;
    memset(raw+46,0xa5,4); memset(raw+58,0xc6,4);
    raw[78]=4; memcpy(raw+79,"Name",4);
    cs_startup_heap_init(&heap);
    cs_startup_heap original=heap;
    for (unsigned bad=0; bad<8; ++bad) {
        uint8_t altered[sizeof raw];
        memcpy(altered,raw,sizeof raw);
        switch (bad) {
        case 0: word(altered+24,0xffff); break;
        case 1: word(altered+28,4095); break;
        case 2: word(altered+36,8); break;
        case 3: word(altered+34,4); break;
        case 4: altered[78]=255; break;
        case 5: altered[55]=0xff; break;
        case 6: altered[54]=4; break;    /* Late preload. */
        case 7: altered[54]=0x80; break; /* Cross-file reference. */
        }
        memcpy(before,altered,sizeof before);
        CHECK(cs_startup_map_plan(&heap,&info,2,altered,sizeof altered,&handle) ==
              (bad<6 ? CS_MFSV_FORMAT : CS_MFSV_UNAVAILABLE));
        CHECK(!memcmp(before,altered,sizeof before) && handle==0xfeedbeef);
        CHECK(!memcmp(&heap,&original,sizeof heap));
    }
    heap.system_next=CS_STARTUP_SYS_LIMIT-4;
    memcpy(before,raw,sizeof before);
    CHECK(cs_startup_map_plan(&heap,&info,2,raw,sizeof raw,&handle)==CS_MFSV_CAPACITY);
    CHECK(heap.system_next==CS_STARTUP_SYS_LIMIT-4 && !memcmp(before,raw,sizeof raw));
    heap=original;
    CHECK(cs_startup_map_plan(&heap,&info,2,raw,sizeof raw,&handle)==CS_MFSV_OK);
    CHECK(handle==original.system_next && heap.system_next==handle+4+sizeof raw);
    CHECK(heap.application_next==original.application_next);
    longword(before,256); longword(before+4,70000); longword(before+8,65536);
    longword(before+12,sizeof raw); longword(before+16,0); word(before+20,2);
    word(before+22,0x80); longword(before+46,0); longword(before+58,0);
    CHECK(!memcmp(raw,before,sizeof before));
    return 0;
}

int main(void)
{
    CHECK(!map_plan());
    cs_startup_fork_slot slot = {0};
    cs_mfs_entry scratch_entry;
    uint32_t eof = 0xbad0cafe;
    CHECK(!fixture());
    CHECK(cs_startup_fork_eof(&slot, 0, &eof) == -51 && eof == 0xbad0cafe);
    fail_lba = 8;
    CHECK(cs_startup_resource_map_open(&volume,&work,wanted,6,map,sizeof map,staging,sizeof staging,
        &descriptor,&slot) == CS_MFSV_IO && !slot.reference && !slot.entry.file_id);
    fail_lba = UINT16_MAX;
    CHECK(cs_startup_resource_map_open(&volume,&work,wanted,6,map,sizeof map,staging,sizeof staging,
        &descriptor,&slot) == CS_MFSV_OK);
    CHECK(slot.reference && slot.entry.file_id == descriptor.file_id);
    CHECK(cs_startup_fork_eof(&slot, slot.reference, &eof) == 0 && eof == FILE_BYTES);
    CHECK(cs_startup_open_resource(&slot,&volume,&work,wanted,6,0,0,1,&scratch_entry) == CS_STARTUP_OPEN_DEFER);
    CHECK(cs_startup_resource_map_open(&volume,&work,wanted,6,map,sizeof map,staging,sizeof staging,
        &descriptor,&slot) == CS_MFSV_ARGUMENT && slot.entry.file_id == 12);
    slot.reference = 0;
    CHECK(cs_startup_open_resource(&slot,&volume,&work,wanted,6,0,0,2,&scratch_entry) == CS_STARTUP_OPEN_DEFER);
    CHECK(cs_startup_open_resource(&slot,&volume,&work,wanted,6,0,0,1,&scratch_entry) == 0);
    CHECK(slot.reference && slot.entry.file_id == 12);
    CHECK(!wide_offset());
    CHECK(!fixture());CHECK(read_map()==CS_MFSV_OK);CHECK(!published());
    CHECK(reads[6]==1 && reads[7]==1 && reads[10]==1 && reads[8]==1);
    CHECK(!fixture());file_entry(disk[4],0,12);file_entry(disk[4]+58,7,99);
    CHECK(read_map()==CS_MFSV_OK);CHECK(!published());

    CHECK(!fixture());disk[4][58+1]=4;
    CHECK(!refused(read_map(),CS_MFSV_NOT_FOUND));CHECK(!reads[6]);
    CHECK(!fixture());disk[4][58+53]=0x80;
    CHECK(!refused(read_map(),CS_MFSV_UNAVAILABLE));CHECK(!reads[6]);
    CHECK(!fixture());CHECK(!refused(request((const uint8_t *)"Finder",6,1024,1024),CS_MFSV_NOT_FOUND));
    CHECK(!refused(request((const uint8_t *)".Sony",5,1024,1024),CS_MFSV_UNAVAILABLE));
    CHECK(!refused(request((const uint8_t *)"A:B",3,1024,1024),CS_MFSV_UNAVAILABLE));
    CHECK(!refused(request((const uint8_t *)"\200",1,1024,1024),CS_MFSV_UNAVAILABLE));
    CHECK(!fixture());volume.map[6]=0;volume.map[7]=0x50; /* late loop */
    CHECK(!refused(read_map(),CS_MFSV_CHAIN));CHECK(!reads[6]);
    CHECK(!fixture());longword(disk[4]+58+34,15);
    CHECK(!refused(read_map(),CS_MFSV_FORMAT));CHECK(!reads[6]);
    CHECK(!fixture());longword(disk[6]+12,29);
    CHECK(!refused(read_map(),CS_MFSV_FORMAT));CHECK(!reads[7]);
    CHECK(!fixture());longword(disk[6]+4,15);
    CHECK(!refused(read_map(),CS_MFSV_FORMAT));CHECK(!reads[7]);
    CHECK(!fixture());longword(disk[6],12);
    CHECK(!refused(read_map(),CS_MFSV_FORMAT));CHECK(!reads[7]);
    CHECK(!fixture());longword(disk[6],MAP_AT+5);
    CHECK(!refused(read_map(),CS_MFSV_FORMAT));CHECK(!reads[7]);
    CHECK(!fixture());longword(disk[6]+4,1023);
    CHECK(!refused(read_map(),CS_MFSV_FORMAT));CHECK(!reads[7]);
    CHECK(!fixture());longword(disk[6],UINT32_MAX-2);longword(disk[6]+8,20);
    CHECK(!refused(read_map(),CS_MFSV_FORMAT));CHECK(!reads[7]);
    CHECK(!fixture());longword(disk[6]+4,UINT32_MAX-2);
    CHECK(!refused(read_map(),CS_MFSV_FORMAT));CHECK(!reads[7]);
    CHECK(!fixture());longword(disk[6]+4,FILE_BYTES-10);
    CHECK(!refused(read_map(),CS_MFSV_FORMAT));CHECK(!reads[7]);
    CHECK(!fixture());longword(disk[6],MAP_AT);longword(disk[6]+8,0);longword(disk[6]+12,30);
    CHECK(read_map()==CS_MFSV_OK && descriptor.map_length==30 && descriptor.data_length==0);
    CHECK(unchanged(map+30,sizeof map-30,0xa5));
    CHECK(!fixture());CHECK(!refused(request(wanted,6,MAP_BYTES-1,1024),CS_MFSV_CAPACITY));
    CHECK(!refused(request(wanted,6,1024,MAP_BYTES-1),CS_MFSV_CAPACITY));CHECK(!reads[7]);
    CHECK(!refused(cs_startup_resource_map_read(&volume,&work,wanted,6,map,MAP_BYTES,
        map+1,MAP_BYTES,&descriptor),CS_MFSV_ARGUMENT));
    CHECK(!fixture());fail_lba=6;CHECK(!refused(read_map(),CS_MFSV_IO));
    CHECK(!fixture());fail_lba=8;CHECK(!refused(read_map(),CS_MFSV_IO));CHECK(reads[10]==1);
    put_fork(MAP_AT+MAP_BYTES-1,0xfe);fail_lba=UINT16_MAX;
    CHECK(read_map()==CS_MFSV_OK && map[MAP_BYTES-1]==0xfe);
    uint8_t committed[sizeof map];memcpy(committed,map,sizeof map);
    cs_startup_resource_map prior=descriptor;
    fail_lba=8;put_fork(MAP_AT,0x27);
    CHECK(read_map()==CS_MFSV_IO);
    CHECK(memcmp(map,committed,sizeof map)==0 && memcmp(&prior,&descriptor,sizeof descriptor)==0);
    printf("Startup raw resource map: %u checks passed\n",checks);
    return 0;
}
