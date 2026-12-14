/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. Original synthetic fixtures. */
#include "../personality/system1/startup-segment.h"
#include <stdio.h>
#include <string.h>

/* SPEC-0168: the Segment Loader layout rules, with every expected byte and address worked out by hand. */
static unsigned checks;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);return 1;}}while(0)

static void be32(uint8_t *p,uint32_t v){p[0]=(uint8_t)(v>>24);p[1]=(uint8_t)(v>>16);p[2]=(uint8_t)(v>>8);p[3]=(uint8_t)v;}
static void code0(uint8_t *p,uint32_t above,uint32_t below,uint32_t jump,uint32_t offset)
{be32(p,above);be32(p+4,below);be32(p+8,jump);be32(p+12,offset);}

static int parse_cases(void)
{
    uint8_t image[16+24+8];cs_seg0 got,sentinel;
    memset(image,0x7e,sizeof image);
    /* A segment 0 with three jump table entries: above A5 = 32 + 24, globals 256 bytes, table at offset 32. */
    code0(image,56,256,24,32);
    memset(&got,0xaa,sizeof got);
    CHECK(cs_seg0_parse(image,16+24,&got)==CS_SEG_OK);
    CHECK(got.above==56 && got.below==256 && got.jump_bytes==24 && got.jump_offset==32);
    CHECK(cs_seg0_parse(image,sizeof image,&got)==CS_SEG_OK);                 /* trailing bytes are ignored */
    code0(image,32,4,0,32);                                                    /* no entries at all */
    CHECK(cs_seg0_parse(image,16,&got)==CS_SEG_OK && got.jump_bytes==0 && got.above==32 && got.below==4);
    /* Refusals leave the output alone. */
    memset(&sentinel,0xaa,sizeof sentinel);
    code0(image,56,256,24,32);
    got=sentinel;CHECK(cs_seg0_parse(image,15,&got)==CS_SEG_SHORT && !memcmp(&got,&sentinel,sizeof got));
    got=sentinel;CHECK(cs_seg0_parse(image,16+23,&got)==CS_SEG_SHORT && !memcmp(&got,&sentinel,sizeof got));
    got=sentinel;CHECK(cs_seg0_parse(NULL,40,&got)==CS_SEG_SHORT);
    CHECK(cs_seg0_parse(image,40,NULL)==CS_SEG_SHORT);
    code0(image,52,256,20,32);                                                 /* 20 bytes is not a whole entry count */
    got=sentinel;CHECK(cs_seg0_parse(image,16+24,&got)==CS_SEG_FORMAT && !memcmp(&got,&sentinel,sizeof got));
    code0(image,56,256,24,48);                                                 /* the jump table is always at 32 */
    CHECK(cs_seg0_parse(image,40,&got)==CS_SEG_FORMAT);
    code0(image,57,256,24,32);                                                 /* above A5 is 32 plus the table */
    CHECK(cs_seg0_parse(image,40,&got)==CS_SEG_FORMAT);
    code0(image,48,256,24,32);
    CHECK(cs_seg0_parse(image,40,&got)==CS_SEG_FORMAT);
    code0(image,0xfffffff8u,0,0xffffffe0u,32);                                 /* would wrap 32 + length */
    CHECK(cs_seg0_parse(image,40,&got)==CS_SEG_FORMAT);
    code0(image,0xfffffff8u,0,0xffffffd8u,32);                                 /* well formed, but far too long for the bytes */
    CHECK(cs_seg0_parse(image,40,&got)==CS_SEG_SHORT);
    return 0;
}

static int world_cases(void)
{
    cs_seg0 l={56,256,24,32};uint32_t a5=0x1111,base=0x2222;
    /* Top of the application zone 0x1A700: A5 = 0x1A700 - 56 = 0x1A6C8, globals from 0x1A6C8 - 256 = 0x1A5C8. */
    CHECK(cs_seg0_world(&l,0x1a700,0x10080,&a5,&base)==CS_SEG_OK && a5==0x1a6c8 && base==0x1a5c8);
    CHECK(cs_seg0_world(&l,0x1a700,0x1a5c8,&a5,&base)==CS_SEG_OK && base==0x1a5c8);   /* exactly fits */
    a5=0x1111;base=0x2222;
    CHECK(cs_seg0_world(&l,0x1a700,0x1a5ca,&a5,&base)==CS_SEG_RANGE && a5==0x1111 && base==0x2222);
    CHECK(cs_seg0_world(&l,0x1a701,0,&a5,&base)==CS_SEG_RANGE);            /* odd A5 */
    CHECK(cs_seg0_world(&l,55,0,&a5,&base)==CS_SEG_RANGE);                 /* top below the part above A5 */
    CHECK(cs_seg0_world(&l,56+255,0,&a5,&base)==CS_SEG_RANGE);             /* globals do not fit under A5 */
    CHECK(cs_seg0_world(&l,56+256,0,&a5,&base)==CS_SEG_OK && a5==256 && base==0);
    CHECK(cs_seg0_world(NULL,0x1a700,0,&a5,&base)==CS_SEG_RANGE);
    CHECK(cs_seg0_world(&l,0x1a700,0,NULL,&base)==CS_SEG_RANGE);
    CHECK(cs_seg0_world(&l,0x1a700,0,&a5,NULL)==CS_SEG_RANGE);
    return 0;
}

static int header_cases(void)
{
    cs_seg_header h={0xaaaa,0xbbbb};
    static const uint8_t three[]={0,0,0,3},second[]={0,8,0,2},odd[]={0,4,0,1},too_many[]={0,0,0,4},none[]={0,16,0,0},wide[]={0xff,0xf8,0xff,0xff};
    CHECK(cs_seg_header_parse(three,4,24,&h)==CS_SEG_OK && h.first==0 && h.count==3);     /* 0 + 3 * 8 <= 24 */
    CHECK(cs_seg_header_parse(second,4,24,&h)==CS_SEG_OK && h.first==8 && h.count==2);    /* 8 + 2 * 8 <= 24 */
    CHECK(cs_seg_header_parse(none,4,24,&h)==CS_SEG_OK && h.first==16 && h.count==0);
    h.first=0xaaaa;h.count=0xbbbb;
    CHECK(cs_seg_header_parse(odd,4,24,&h)==CS_SEG_FORMAT && h.first==0xaaaa && h.count==0xbbbb);
    CHECK(cs_seg_header_parse(too_many,4,24,&h)==CS_SEG_RANGE);
    CHECK(cs_seg_header_parse(wide,4,0xffffffffu,&h)==CS_SEG_OK && h.first==0xfff8 && h.count==0xffff);
    CHECK(cs_seg_header_parse(wide,4,24,&h)==CS_SEG_RANGE);
    CHECK(cs_seg_header_parse(three,3,24,&h)==CS_SEG_SHORT);
    CHECK(cs_seg_header_parse(NULL,4,24,&h)==CS_SEG_SHORT);
    CHECK(cs_seg_header_parse(three,4,24,NULL)==CS_SEG_SHORT);
    return 0;
}

static int entry_cases(void)
{
    /* Segment 2, 0x200 bytes long at 0x20000 (header included): three entries with routine offsets 0, 0x10 and
     * 0x1fa, counted from the first byte after the 4-byte header (SPEC-0169 L9). */
    static const uint8_t table[3][8]={
        {0x00,0x00,0x3f,0x3c,0x00,0x02,0xa9,0xf0},
        {0x00,0x10,0x3f,0x3c,0x00,0x02,0xa9,0xf0},
        {0x01,0xfa,0x3f,0x3c,0x00,0x02,0xa9,0xf0}};
    static const uint8_t loaded[3][8]={
        {0x00,0x02,0x4e,0xf9,0x00,0x02,0x00,0x04},
        {0x00,0x02,0x4e,0xf9,0x00,0x02,0x00,0x14},
        {0x00,0x02,0x4e,0xf9,0x00,0x02,0x01,0xfe}};
    uint8_t out[8],back[8],sentinel[8];
    for(unsigned i=0;i<3;++i){
        CHECK(cs_seg_entry_load(table[i],2,0x20000,0x200,out)==CS_SEG_OK && !memcmp(out,loaded[i],8));
        CHECK(cs_seg_entry_unload(out,2,0x20000,0x200,back)==CS_SEG_OK && !memcmp(back,table[i],8));
    }
    memset(sentinel,0xcc,8);
    /* An entry that does not belong to this segment, or is not in the expected state, is refused untouched. */
    memset(out,0xcc,8);
    CHECK(cs_seg_entry_load(table[0],3,0x20000,0x200,out)==CS_SEG_FORMAT && !memcmp(out,sentinel,8));
    CHECK(cs_seg_entry_load(table[0],0,0x20000,0x200,out)==CS_SEG_FORMAT);
    CHECK(cs_seg_entry_load(loaded[0],2,0x20000,0x200,out)==CS_SEG_FORMAT);          /* already loaded */
    {uint8_t bad[8];
     memcpy(bad,table[0],8);bad[2]=0x3f;bad[3]=0x3d;CHECK(cs_seg_entry_load(bad,2,0x20000,0x200,out)==CS_SEG_FORMAT);
     memcpy(bad,table[0],8);bad[7]=0xf1;CHECK(cs_seg_entry_load(bad,2,0x20000,0x200,out)==CS_SEG_FORMAT);
     memcpy(bad,table[0],8);bad[0]=0;bad[1]=3;CHECK(cs_seg_entry_load(bad,2,0x20000,0x200,out)==CS_SEG_RANGE);   /* odd offset */
     memcpy(bad,table[2],8);bad[0]=0x01;bad[1]=0xfc;CHECK(cs_seg_entry_load(bad,2,0x20000,0x200,out)==CS_SEG_RANGE);  /* the segment's end */
     memcpy(bad,table[2],8);bad[0]=0x02;bad[1]=0x00;CHECK(cs_seg_entry_load(bad,2,0x20000,0x200,out)==CS_SEG_RANGE);  /* past it */
     memcpy(bad,table[1],8);bad[0]=0x00;bad[1]=0x11;CHECK(cs_seg_entry_load(bad,2,0x20000,0x200,out)==CS_SEG_RANGE);  /* odd offset */
     memcpy(bad,table[2],8);CHECK(cs_seg_entry_load(bad,2,0x20000,1,out)==CS_SEG_RANGE);                               /* one-byte segment */
     memcpy(bad,table[0],8);CHECK(cs_seg_entry_load(bad,2,0x20000,4,out)==CS_SEG_RANGE);                               /* header only */
     memcpy(bad,table[2],8);CHECK(cs_seg_entry_load(bad,2,0x20000,0x1ff,out)==CS_SEG_RANGE);                          /* word would cross the end */
     memcpy(bad,table[1],8);CHECK(cs_seg_entry_load(bad,2,0xfffffff8u,0x200,out)==CS_SEG_RANGE);                    /* address wraps */
     memcpy(bad,table[0],8);CHECK(cs_seg_entry_load(bad,2,0xfffffff8u,0x200,out)==CS_SEG_OK && out[4]==0xff && out[7]==0xfc);  /* offset 0 at the top: the address is base + 4 */
     memset(out,0xcc,8);
     memcpy(bad,table[0],8);CHECK(cs_seg_entry_load(bad,2,0xfffffffcu,0x200,out)==CS_SEG_RANGE);                    /* base + 4 wraps */
     memcpy(bad,table[0],8);CHECK(cs_seg_entry_load(bad,2,0x20000,6,out)==CS_SEG_OK && out[7]==0x04);               /* first word right after the header */
     memset(out,0xcc,8);
     CHECK(!memcmp(out,sentinel,8));}
    CHECK(cs_seg_entry_load(NULL,2,0x20000,0x200,out)==CS_SEG_FORMAT);
    CHECK(cs_seg_entry_load(table[0],2,0x20000,0x200,NULL)==CS_SEG_FORMAT);
    /* Unloading. */
    CHECK(cs_seg_entry_unload(loaded[1],3,0x20000,0x200,out)==CS_SEG_FORMAT && !memcmp(out,sentinel,8));
    CHECK(cs_seg_entry_unload(table[1],2,0x20000,0x200,out)==CS_SEG_FORMAT);          /* not loaded */
    {uint8_t bad[8];
     memcpy(bad,loaded[1],8);bad[2]=0x4e;bad[3]=0xb9;CHECK(cs_seg_entry_unload(bad,2,0x20000,0x200,out)==CS_SEG_FORMAT);   /* JSR, not JMP */
     memcpy(bad,loaded[1],8);bad[4]=0;bad[5]=1;bad[6]=0xff;bad[7]=0xfc;CHECK(cs_seg_entry_unload(bad,2,0x20000,0x200,out)==CS_SEG_RANGE);   /* before the segment */
     memcpy(bad,loaded[1],8);bad[4]=0;bad[5]=2;bad[6]=0x02;bad[7]=0x04;CHECK(cs_seg_entry_unload(bad,2,0x20000,0x200,out)==CS_SEG_RANGE);  /* at the end */
     memcpy(bad,loaded[1],8);bad[6]=0;bad[7]=0x02;CHECK(cs_seg_entry_unload(bad,2,0x20000,0x200,out)==CS_SEG_RANGE);                    /* inside the header */
     memcpy(bad,loaded[1],8);bad[6]=0;bad[7]=0x15;CHECK(cs_seg_entry_unload(bad,2,0x20000,0x200,out)==CS_SEG_RANGE);                    /* odd target */
     memcpy(bad,loaded[0],8);CHECK(cs_seg_entry_unload(bad,2,0xfffffffdu,0x200,out)==CS_SEG_RANGE);                                    /* base + 4 wraps */
     CHECK(!memcmp(out,sentinel,8));}
    /* A segment longer than 64 KB cannot be addressed by a word offset: unloading refuses a target that far. */
    {uint8_t far_entry[8]={0x00,0x02,0x4e,0xf9,0x00,0x03,0x00,0x04};
     CHECK(cs_seg_entry_unload(far_entry,2,0x20000,0x20000,out)==CS_SEG_RANGE);}
    return 0;
}

int main(void)
{
    if(parse_cases()||world_cases()||header_cases()||entry_cases())return 1;
    printf("%u startup segment checks passed\n",checks);
    return 0;
}
