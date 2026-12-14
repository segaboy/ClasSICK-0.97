/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. Original synthetic fixtures. */
#include "../personality/system1/startup-open.h"
#include "../personality/system1/startup-mount.h"
#include <stdio.h>
#include <string.h>

/* SPEC-0167: GetFileInfo by name on a small authored MFS volume. The expected fifty bytes are written out by hand
 * from the entries below, so the test does not share the implementation's field layout. */
static unsigned checks;
#define CHECK(expr) do { ++checks; if(!(expr)) { fprintf(stderr,"line %d: %s\n",__LINE__,#expr);return 1; } } while(0)
enum { BYTES=CS_STARTUP_FILE_INFO_BYTES, SECTORS=12 };
static uint8_t disk[SECTORS][512];
static unsigned fail_lba;
static cs_mfsv_volume volume;
static cs_mfsv_workspace work;
static struct {uint8_t before[8];uint8_t out[BYTES];uint8_t after[8];} guarded;
static cs_startup_fork_slot resource;
static cs_startup_data_fork data;
static cs_mfs_entry scratch_entry;

static void word(uint8_t *p,unsigned v){p[0]=(uint8_t)(v>>8);p[1]=(uint8_t)v;}
static void longword(uint8_t *p,uint32_t v){word(p,(unsigned)(v>>16));word(p+2,(unsigned)v);}
static cs_block_io_result read_block(void *context,uint32_t lba,uint8_t *out)
{
    (void)context;
    if(lba>=SECTORS)return CS_BLOCK_IO_UNAVAILABLE;
    if(lba==fail_lba){memset(out,0xee,71);return CS_BLOCK_IO_ERROR;}
    memcpy(out,disk[lba],512);
    return CS_BLOCK_IO_OK;
}
/* Directory entry layout (Inside Macintosh Files-105): flag byte, version, sixteen Finder bytes, file number, data
 * start block, data logical and physical length, resource start block, logical and physical length, creation and
 * modification dates, counted name; entries are padded to an even length. */
static unsigned entry_at(unsigned at,unsigned flags,unsigned version,const uint8_t finder[16],uint32_t id,
    unsigned data_start,uint32_t data_logical,uint32_t data_physical,unsigned rsrc_start,uint32_t rsrc_logical,
    uint32_t rsrc_physical,uint32_t created,uint32_t modified,const char *name)
{
    uint8_t *p=disk[4]+at;size_t n=strlen(name);
    p[0]=(uint8_t)flags;p[1]=(uint8_t)version;if(finder)memcpy(p+2,finder,16);
    longword(p+18,id);word(p+22,data_start);longword(p+24,data_logical);longword(p+28,data_physical);
    word(p+32,rsrc_start);longword(p+34,rsrc_logical);longword(p+38,rsrc_physical);
    longword(p+42,created);longword(p+46,modified);
    p[50]=(uint8_t)n;memcpy(p+51,name,n);
    return at+((51u+(unsigned)n+1u)&~1u);
}
static const uint8_t finder_alpha[16]={'T','E','X','T','e','d','i','t',1,2,3,4,5,6,7,8};
static const uint8_t expected_alpha[BYTES]={
    0x01,0x00, 'T','E','X','T','e','d','i','t',1,2,3,4,5,6,7,8, 0,0,0,0x15, 0,2, 0,0,0,0x64, 0,0,2,0, 0,0, 0,0,0,0, 0,0,0,0,
    1,2,3,4, 0xa0,0xb0,0xc0,0xd0};
static const uint8_t expected_beta[BYTES]={
    0x00,0x00, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0x16, 0,0, 0,0,0,0, 0,0,0,0, 0,5, 0,0,2,0x58, 0,0,4,0, 0,0,0,0,
    0,0,0,1};
static const uint8_t expected_delta[BYTES]={
    0x00,0x00, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0x17, 0,9, 0,0,0,5, 0,0,2,0, 0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0,
    0,0,0,0};
static const uint8_t expected_gamma[BYTES]={
    0x01,0x00, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0x18, 0,0, 0,0,0,0, 0,0,0,0, 0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0,
    0,0,0,0};
static void build_directory(void)
{
    unsigned at=0;
    memset(disk[4],0,512);
    /* A same-named entry with a nonzero version comes first: only the version-0 entry answers. */
    at=entry_at(at,0x80,3,NULL,0x1e,1,7,512,0,0,0,0x11111111,0x22222222,"Alpha");
    at=entry_at(at,0x81,0,finder_alpha,0x15,2,100,512,0,0,0,0x01020304,0xa0b0c0d0,"Alpha");
    at=entry_at(at,0x80,0,NULL,0x16,0,0,0,5,600,1024,0,1,"Beta");
    at=entry_at(at,0xfe,0,NULL,0x17,9,5,512,0,0,0,0,0,"Delta");   /* every flag but the lock bit */
    at=entry_at(at,0xff,0,NULL,0x18,0,0,0,0,0,0,0,0,"Gamma");     /* every flag including the lock bit */
}
static int fixture(void)
{
    const cs_block_device device={SECTORS,read_block,NULL};
    memset(disk,0,sizeof disk);
    uint8_t *mdb=disk[2];
    word(mdb,0xd2d7);word(mdb+12,5);word(mdb+14,4);word(mdb+16,1);
    word(mdb+18,6);longword(mdb+20,512);longword(mdb+24,512);
    word(mdb+28,6);longword(mdb+30,18);word(mdb+34,1);mdb[36]=1;mdb[37]='V';
    const uint8_t packed[]={0x00,0x50,0x06,0x00,0x10,0x03,0x00,0x40,0x00};
    memcpy(mdb+64,packed,sizeof packed);
    build_directory();
    fail_lba=UINT16_MAX;
    CHECK(cs_mfsv_mount(&device,&work,&volume)==CS_MFSV_OK);
    memset(&resource,0,sizeof resource);memset(&data,0,sizeof data);memset(&scratch_entry,0x5c,sizeof scratch_entry);
    memset(&guarded,0xa5,sizeof guarded);
    return 0;
}
static int untouched(void)
{
    for(unsigned i=0;i<8u;++i)if(guarded.before[i]!=0xa5 || guarded.after[i]!=0xa5)return 0;
    for(unsigned i=0;i<BYTES;++i)if(guarded.out[i]!=0xa5)return 0;
    return 1;
}
static int32_t ask(const char *name,int16_t vref,uint8_t version,int16_t index)
{
    memset(&guarded,0xa5,sizeof guarded);
    return cs_startup_get_file_info(&volume,&work,(const uint8_t *)name,(unsigned)strlen(name),vref,version,index,
        &resource,&data,&scratch_entry,guarded.out);
}
static int answered(const uint8_t *expected)
{
    for(unsigned i=0;i<8u;++i)if(guarded.before[i]!=0xa5 || guarded.after[i]!=0xa5)return 0;
    return memcmp(guarded.out,expected,BYTES)==0;
}
int main(void)
{
    if(fixture())return 1;
    /* Both flag bytes: the lock bit alone, with the version byte zero, and the version-0 entry's own fields. */
    CHECK(ask("Alpha",-1,0,0)==0 && answered(expected_alpha));
    CHECK(ask("Alpha",0,0,0)==0 && answered(expected_alpha));
    CHECK(ask("Alpha",1,0,0)==0 && answered(expected_alpha));
    CHECK(ask("aLPHA",-1,0,0)==0 && answered(expected_alpha));
    CHECK(ask("Beta",-1,0,0)==0 && answered(expected_beta));
    CHECK(ask("bETA",0,0,0)==0 && answered(expected_beta));
    CHECK(ask("Delta",-1,0,0)==0 && answered(expected_delta));
    CHECK(ask("Gamma",-1,0,0)==0 && answered(expected_gamma));
    /* A zero or negative index asks by name; a positive one is another request. */
    CHECK(ask("Alpha",-1,0,-1)==0 && answered(expected_alpha));
    CHECK(ask("Alpha",-1,0,-32768)==0 && answered(expected_alpha));
    CHECK(ask("Alpha",-1,0,1)==CS_STARTUP_OPEN_DEFER && untouched());
    CHECK(ask("Alpha",-1,0,32767)==CS_STARTUP_OPEN_DEFER && untouched());
    CHECK(ask("Nope",-1,0,1)==CS_STARTUP_OPEN_DEFER && untouched());
    /* Result codes of Files-217, and every refusal leaves the output alone. */
    CHECK(ask("Nope",-1,0,0)==-43 && untouched());
    CHECK(ask("Alph",-1,0,0)==-43 && untouched());
    CHECK(ask("Alphas",-1,0,0)==-43 && untouched());
    CHECK(ask("",-1,0,0)==-37 && untouched());
    CHECK(ask("A\x01",-1,0,0)==-37 && untouched());
    CHECK(ask("Alpha",2,0,0)==-35 && untouched());
    CHECK(ask("Alpha",-2,0,0)==-35 && untouched());
    CHECK(ask("Alpha",5,0,0)==-35 && untouched());
    CHECK(ask("Alpha",32767,0,0)==-35 && untouched());
    CHECK(ask("Nope",5,0,0)==-35 && untouched());                 /* the volume check comes before the lookup */
    CHECK(ask("",5,0,0)==-37 && untouched());                     /* and the name check before both */
    /* Names and versions the profile cannot decide. */
    CHECK(ask("A:B",-1,0,0)==CS_STARTUP_OPEN_DEFER && untouched());
    CHECK(ask(":Alpha",-1,0,0)==CS_STARTUP_OPEN_DEFER && untouched());
    CHECK(ask(".Alpha",-1,0,0)==CS_STARTUP_OPEN_DEFER && untouched());
    CHECK(ask("Alph\x8a",-1,0,0)==CS_STARTUP_OPEN_DEFER && untouched());
    CHECK(ask("Alpha",-1,1,0)==CS_STARTUP_OPEN_DEFER && untouched());
    CHECK(ask("Alpha",-1,255,0)==CS_STARTUP_OPEN_DEFER && untouched());
    CHECK(cs_startup_get_file_info(&volume,&work,NULL,5,-1,0,0,&resource,&data,&scratch_entry,guarded.out)==CS_STARTUP_OPEN_DEFER);
    /* An open fork of the very file defers; another file's open fork, and a free slot, do not. */
    memset(&guarded,0xa5,sizeof guarded);
    resource.reference=2;resource.entry.file_id=0x15;
    CHECK(ask("Alpha",-1,0,0)==CS_STARTUP_OPEN_DEFER && untouched());
    CHECK(ask("Beta",-1,0,0)==0 && answered(expected_beta));
    resource.entry.file_id=0x16;
    CHECK(ask("Alpha",-1,0,0)==0 && answered(expected_alpha));
    CHECK(ask("Beta",-1,0,0)==CS_STARTUP_OPEN_DEFER && untouched());
    resource.reference=0;resource.entry.file_id=0x15;
    CHECK(ask("Alpha",-1,0,0)==0 && answered(expected_alpha));          /* a free slot's stale entry is ignored */
    data.reference=CS_STARTUP_DATA_REFERENCE;data.file_id=0x15;
    CHECK(ask("Alpha",-1,0,0)==CS_STARTUP_OPEN_DEFER && untouched());
    CHECK(ask("Beta",-1,0,0)==0 && answered(expected_beta));
    CHECK(ask("Alpha",-1,0,1)==CS_STARTUP_OPEN_DEFER && untouched());
    data.reference=0;
    CHECK(ask("Alpha",-1,0,0)==0 && answered(expected_alpha));
    resource.reference=2;resource.entry.file_id=0x15;data.reference=CS_STARTUP_DATA_REFERENCE;data.file_id=0x16;
    CHECK(ask("Alpha",-1,0,0)==CS_STARTUP_OPEN_DEFER && untouched());   /* either fork is enough */
    CHECK(ask("Beta",-1,0,0)==CS_STARTUP_OPEN_DEFER && untouched());
    CHECK(ask("Delta",-1,0,0)==0 && answered(expected_delta));
    memset(&resource,0,sizeof resource);memset(&data,0,sizeof data);
    /* Missing arguments are deferrals (or a missing volume), never a write. */
    memset(&guarded,0xa5,sizeof guarded);
    CHECK(cs_startup_get_file_info(&volume,NULL,(const uint8_t *)"Alpha",5,-1,0,0,&resource,&data,&scratch_entry,guarded.out)==CS_STARTUP_OPEN_DEFER);
    CHECK(cs_startup_get_file_info(&volume,&work,(const uint8_t *)"Alpha",5,-1,0,0,NULL,&data,&scratch_entry,guarded.out)==CS_STARTUP_OPEN_DEFER);
    CHECK(cs_startup_get_file_info(&volume,&work,(const uint8_t *)"Alpha",5,-1,0,0,&resource,NULL,&scratch_entry,guarded.out)==CS_STARTUP_OPEN_DEFER);
    CHECK(cs_startup_get_file_info(&volume,&work,(const uint8_t *)"Alpha",5,-1,0,0,&resource,&data,NULL,guarded.out)==CS_STARTUP_OPEN_DEFER);
    CHECK(cs_startup_get_file_info(&volume,&work,(const uint8_t *)"Alpha",5,-1,0,0,&resource,&data,&scratch_entry,NULL)==CS_STARTUP_OPEN_DEFER);
    CHECK(cs_startup_get_file_info(NULL,&work,(const uint8_t *)"Alpha",5,-1,0,0,&resource,&data,&scratch_entry,guarded.out)==-35);
    CHECK(untouched());
    /* A directory read that fails, and a directory the volume layer rejects, leave the output alone. */
    fail_lba=4;
    CHECK(ask("Alpha",-1,0,0)==-36 && untouched());
    fail_lba=UINT16_MAX;
    CHECK(ask("Alpha",-1,0,0)==0 && answered(expected_alpha));
    disk[4][50]=0xff;                                   /* the first entry's name length runs past the block */
    {
        int32_t status=ask("Alpha",-1,0,0);
        CHECK(status==-60 && untouched());
    }
    build_directory();
    CHECK(ask("Alpha",-1,0,0)==0 && answered(expected_alpha));
    printf("%u startup GetFileInfo core checks passed\n",checks);
    return 0;
}
