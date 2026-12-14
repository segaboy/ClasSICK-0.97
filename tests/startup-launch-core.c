/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. Original synthetic fixtures. */
#include "../personality/system1/startup-launch.h"
#include "../personality/system1/startup-mount.h"
#include <stdio.h>
#include <string.h>

/* SPEC-0169: launch preparation on a small authored MFS volume whose "Finder" file holds an authored resource fork.
 * Every expected address and byte below is worked out by hand from the numbers in the comments. */
static unsigned checks;
#define CHECK(expr) do { ++checks; if(!(expr)) { fprintf(stderr,"line %d: %s\n",__LINE__,#expr);return 1; } } while(0)
enum { SECTORS = 24, RAM_BYTES = 0x20000 };
static uint8_t disk[SECTORS][512];
static unsigned fail_lba = UINT16_MAX;
static unsigned reads, fail_after;          /* reads counted since reset_world; fail_lba fails once more than fail_after have run */
static cs_mfsv_volume volume;
static cs_mfsv_workspace work;
static uint8_t ram[RAM_BYTES];
static uint8_t staging[2048];
static cs_startup_fork_slot fork_slot;
static cs_startup_get_work lookup;

static void word(uint8_t *p, unsigned v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void longword(uint8_t *p, uint32_t v) { word(p, (unsigned)(v >> 16)); word(p + 2, (unsigned)v); }
static unsigned rd16(unsigned a) { return (unsigned)ram[a] << 8 | ram[a + 1]; }
static uint32_t rd32(unsigned a) { return (uint32_t)rd16(a) << 16 | rd16(a + 2); }

static cs_block_io_result read_block(void *context, uint32_t lba, uint8_t *out)
{
    (void)context;
    if (lba >= SECTORS) return CS_BLOCK_IO_UNAVAILABLE;
    ++reads;
    if (lba == fail_lba && reads > fail_after) { memset(out, 0xee, 71); return CS_BLOCK_IO_ERROR; }
    memcpy(out, disk[lba], 512);
    return CS_BLOCK_IO_OK;
}

/* 12-bit allocation map entries, packed two to three bytes from MDB offset 64 for block 2 onward. */
static void alloc_next(unsigned block, unsigned next)
{
    unsigned i = block - 2u;
    uint8_t *p = disk[2] + 64u + (i * 3u) / 2u;
    if (i & 1u) { p[0] = (uint8_t)((p[0] & 0xf0u) | ((next >> 8) & 0xfu)); p[1] = (uint8_t)next; }
    else { p[0] = (uint8_t)(next >> 4); p[1] = (uint8_t)((p[1] & 0x0fu) | ((next & 0xfu) << 4)); }
}

/* The Finder fork (all offsets are fork byte offsets):
 *   0      header: data offset 256, map offset 1040, data length 784, map length 94
 *   256    CODE 0  length 44: header (above 56, below 256, table 24, offset 32) + three rows
 *   300    CODE 1  length 704: first-row offset 0, two rows, then 700 - 4 pattern bytes
 *   1004   CODE 2  length 24: header + pattern
 *   1028   ICON 128 length 12
 *   1040   map, 94 bytes: type list at 28 (CODE: 3 refs at +18, ICON: 1 ref at +54), no names
 * CODE 1's payload is 700 bytes and CODE 0 is 40 (the four-byte length prefix is the resource-fork framing). */
enum { FORK_DATA = 256, FORK_MAP = 1040, FORK_LENGTH = 1134, CODE0_LENGTH = 40, CODE1_LENGTH = 700,
       CODE2_LENGTH = 20, ICON_LENGTH = 8, MAP_LENGTH = 94 };
static uint8_t fork[FORK_LENGTH + 512];
static uint8_t code0[CODE0_LENGTH], code1[CODE1_LENGTH], code2[CODE2_LENGTH], icon[ICON_LENGTH];
static unsigned attr_code0, attr_code1, attr_code2, attr_icon;

static void build_fork(void)
{
    memset(fork, 0, sizeof fork);
    /* CODE 0: above A5 = 32 + 24, globals 256, table 24 bytes at offset 32; rows for routines at 8 and 12 in segment 1
     * and 6 in segment 2. */
    memset(code0, 0, sizeof code0);
    longword(code0, 56); longword(code0 + 4, 256); longword(code0 + 8, 24); longword(code0 + 12, 32);
    static const uint8_t rows[24] = {0,8,0x3f,0x3c,0,1,0xa9,0xf0, 0,12,0x3f,0x3c,0,1,0xa9,0xf0, 0,6,0x3f,0x3c,0,2,0xa9,0xf0};
    memcpy(code0 + 16, rows, sizeof rows);
    for (unsigned i = 0; i < sizeof code1; ++i) code1[i] = (uint8_t)(0x10u + i * 7u);
    word(code1, 0); word(code1 + 2, 2);                      /* first row at 0, two rows */
    for (unsigned i = 0; i < sizeof code2; ++i) code2[i] = (uint8_t)(0x80u + i);
    word(code2, 16); word(code2 + 2, 1);                     /* first row at 16 (the third row), one row */
    for (unsigned i = 0; i < sizeof icon; ++i) icon[i] = (uint8_t)(0xc0u + i);
    longword(fork, FORK_DATA); longword(fork + 4, FORK_MAP); longword(fork + 8, 784); longword(fork + 12, MAP_LENGTH);
    uint8_t *d = fork + FORK_DATA;
    longword(d, CODE0_LENGTH); memcpy(d + 4, code0, sizeof code0);                       /* data offset 0 */
    longword(d + 44, CODE1_LENGTH); memcpy(d + 48, code1, sizeof code1);                 /* data offset 44 */
    longword(d + 748, CODE2_LENGTH); memcpy(d + 752, code2, sizeof code2);               /* data offset 748 */
    longword(d + 772, ICON_LENGTH); memcpy(d + 776, icon, sizeof icon);                  /* data offset 772 */
    uint8_t *m = fork + FORK_MAP;
    word(m + 24, 28); word(m + 26, MAP_LENGTH);
    word(m + 28, 1);                                                                      /* two types */
    memcpy(m + 30, "CODE", 4); word(m + 34, 2); word(m + 36, 18);                         /* three CODE refs at +18 */
    memcpy(m + 38, "ICON", 4); word(m + 42, 0); word(m + 44, 54);                         /* one ICON ref at +54 */
    static const unsigned ids[3] = {0, 1, 2}, offsets[3] = {0, 44, 748};
    for (unsigned i = 0; i < 3; ++i) {
        uint8_t *r = m + 46 + 12u * i;
        word(r, ids[i]); word(r + 2, 0xffff);
        r[4] = (uint8_t)(i == 0 ? attr_code0 : i == 1 ? attr_code1 : attr_code2);
        r[5] = 0; word(r + 6, offsets[i]);
    }
    uint8_t *r = m + 82;
    word(r, 128); word(r + 2, 0xffff); r[4] = (uint8_t)attr_icon; r[5] = 0; word(r + 6, 772);
}

static int fixture(void)
{
    const cs_block_device device = {SECTORS, read_block, NULL};
    memset(disk, 0, sizeof disk);
    uint8_t *mdb = disk[2];
    word(mdb, 0xd2d7); word(mdb + 12, 1); word(mdb + 14, 4); word(mdb + 16, 1);
    word(mdb + 18, 12); longword(mdb + 20, 512); longword(mdb + 24, 512);
    word(mdb + 28, 6); longword(mdb + 30, 0x30); word(mdb + 34, 9); mdb[36] = 1; mdb[37] = 'V';
    alloc_next(2, 4); alloc_next(4, 3); alloc_next(3, 1);       /* the fork's blocks, out of order: 2, 4, 3 */
    uint8_t *e = disk[4];
    e[0] = 0x80; e[1] = 0; longword(e + 18, 0x20);
    word(e + 32, 2); longword(e + 34, FORK_LENGTH); longword(e + 38, 1536);
    e[50] = 6; memcpy(e + 51, "Finder", 6);
    build_fork();
    memcpy(disk[6], fork, 512); memcpy(disk[8], fork + 512, 512); memcpy(disk[7], fork + 1024, 512);
    fail_lba = UINT16_MAX;
    CHECK(cs_mfsv_mount(&device, &work, &volume) == CS_MFSV_OK);
    return 0;
}

/* The fixed starting state: system zone cursor 0x4100, application zone cursor 0xa100, ApplLimit 0x1A700, a System
 * map handle at 0x40C0, a caller frame at 0x77A0..0x77C0 and the trap at 0x8340. */
static cs_launch_in make_input(const char *name)
{
    cs_launch_in in;
    memset(&in, 0, sizeof in);
    in.ram = (uintptr_t)ram;
    in.volume = &volume; in.scratch = &work; in.fork = &fork_slot; in.work = &lookup;
    in.staging = staging; in.staging_capacity = sizeof staging;
    in.name = (const uint8_t *)name; in.name_length = (unsigned)strlen(name);
    in.heap.system_next = 0x4100; in.heap.application_next = 0xa100;
    in.application_limit = 0x1a700; in.top = 0x1a700;
    in.system_map = 0x40c0; in.reference = 62; in.return_address = 0x00401234;
    in.keep[0][0] = 0x77a0; in.keep[0][1] = 0x77c0; in.keep[1][0] = 0x8340; in.keep[1][1] = 0x8342;
    return in;
}

static void reset_world(void)
{
    memset(ram, 0x5a, sizeof ram);                       /* every untouched byte is recognisable */
    for (unsigned i = 0; i < 0x1000; ++i) ram[i] = (uint8_t)(i ^ 0x33);   /* low memory */
    memset(&fork_slot, 0, sizeof fork_slot); memset(&lookup, 0, sizeof lookup);
    memset(staging, 0, sizeof staging);
    reads = 0;
}

static uint32_t sum(unsigned from, unsigned to)
{
    uint32_t s = 0;
    for (unsigned i = from; i < to; ++i) s = s * 31u + ram[i] + 1u;
    return s;
}

static int refused(cs_launch_status expected, const char *name, void (*tweak)(cs_launch_in *))
{
    reset_world();
    cs_launch_in in = make_input(name);
    if (tweak) tweak(&in);
    cs_launch_out out; memset(&out, 0xa5, sizeof out);
    uint8_t before_out[sizeof out]; memcpy(before_out, &out, sizeof out);
    /* What a refusal may not change: low memory, the allocated system and application zones, the caller's spans. */
    uint32_t low = sum(0, 0x1000), sys = sum(0x4000, in.heap.system_next), app = sum(0xa000, in.heap.application_next);
    uint32_t frame = sum(0x77a0, 0x77c0), trap = sum(0x8340, 0x8342);
    cs_launch_status status = cs_launch_prepare(&in, &out);
    if (status != expected) fprintf(stderr, "case %s: got %d wanted %d\n", name, (int)status, (int)expected);
    CHECK(status == expected);
    CHECK(!memcmp(&out, before_out, sizeof out));
    CHECK(sum(0, 0x1000) == low && sum(0x4000, in.heap.system_next) == sys && sum(0xa000, in.heap.application_next) == app);
    CHECK(sum(0x77a0, 0x77c0) == frame && sum(0x8340, 0x8342) == trap);
    CHECK(lookup.ready == 0 && (fork_slot.reference == 0 || expected == CS_LAUNCH_ARGUMENT));
    return 0;
}

static void t_sysmap_zero(cs_launch_in *in) { in->system_map = 0; }
static void t_name_long(cs_launch_in *in) { in->name_length = 32; }
static void t_busy(cs_launch_in *in) { in->fork->reference = 2; }
static void t_small_limit(cs_launch_in *in) { in->application_limit = 0xa300; }
static void t_keep_map(cs_launch_in *in) { in->keep[0][0] = 0x4110; in->keep[0][1] = 0x4120; }
static void t_keep_world(cs_launch_in *in) { in->keep[1][0] = 0x1a600; in->keep[1][1] = 0x1a601; }
static void t_keep_segment(cs_launch_in *in) { in->keep[1][0] = 0xa200; in->keep[1][1] = 0xa201; }
static void t_odd_cursor(cs_launch_in *in) { in->heap.system_next = 0x4101; }
static void t_zero_ref(cs_launch_in *in) { in->reference = 0; }
static void t_system_full(cs_launch_in *in) { in->heap.system_next = 0x75e0; }
static void t_tiny_limit(cs_launch_in *in) { in->application_limit = 0xa3c8; }
static void t_keep_far(cs_launch_in *in) { in->keep[1][0] = 0x1a000; in->keep[1][1] = 0x1a001; }

static int expect_success(void)
{
    cs_launch_in in = make_input("Finder");
    reset_world();
    uint32_t frame = sum(0x77a0, 0x77c0), trap = sum(0x8340, 0x8342);
    cs_launch_out out; memset(&out, 0xa5, sizeof out);
    CHECK(cs_launch_prepare(&in, &out) == CS_LAUNCH_OK);
    /* Resident map: system zone cursor 0x4100 -> master pointer there, map at 0x4104, 94 + 4 bytes reserved. */
    CHECK(out.map_handle == 0x4100 && out.heap.system_next == 0x4162 && rd32(0x4100) == 0x4104);
    CHECK(rd32(0x4104) == FORK_DATA && rd32(0x4108) == FORK_MAP && rd32(0x410c) == 784 && rd32(0x4110) == MAP_LENGTH);
    CHECK(rd32(0x4114) == 0x40c0 && rd16(0x4118) == 62 && (ram[0x4104 + 23] & 0x80u) == 0x80u);   /* next map, ref, readOnly */
    CHECK(rd16(0x4104 + 24) == 28 && rd16(0x4104 + 26) == MAP_LENGTH);
    /* A5 world: top 0x1A700, above 56 -> A5 0x1A6C8; below 256 -> base 0x1A5C8; table at A5 + 32 = 0x1A6E8. */
    CHECK(out.a5 == 0x1a6c8 && out.base == 0x1a5c8 && out.sp == 0x1a5c4 && rd32(0x1a5c4) == 0x00401234);
    for (unsigned i = 0x1a5c8; i < 0x1a6e8; ++i) CHECK(ram[i] == 0);                  /* globals and parameters are zero */
    /* Segment 1 at the first application cell: master pointer 0xa100, payload 0xa104, 704 bytes reserved. */
    CHECK(out.segment_handle == 0xa100 && out.heap.application_next == 0xa3c0 && rd32(0xa100) == 0xa104);
    CHECK(memcmp(ram + 0xa104, code1, sizeof code1) == 0);
    /* Rows 0 and 1 are loaded: segment 1, JMP, payload + routine offset (8 and 12, counted from the first byte after the segment header); row 2 is untouched. */
    CHECK(rd16(0x1a6e8) == 1 && rd16(0x1a6ea) == 0x4ef9 && rd32(0x1a6ec) == 0xa110);
    CHECK(rd16(0x1a6f0) == 1 && rd16(0x1a6f2) == 0x4ef9 && rd32(0x1a6f4) == 0xa114);
    CHECK(rd16(0x1a6f8) == 6 && rd16(0x1a6fa) == 0x3f3c && rd16(0x1a6fc) == 2 && rd16(0x1a6fe) == 0xa9f0);
    CHECK(out.entry == 0xa110 && out.application_limit == 0x185c8);
    /* The reference record for CODE 1 (map + 46 + 12) holds the segment handle; the others hold none. */
    CHECK(rd32(0x4104 + 46 + 8) == 0 && rd32(0x4104 + 58 + 8) == 0xa100 && rd32(0x4104 + 70 + 8) == 0 && rd32(0x4104 + 82 + 8) == 0);
    /* Globals. */
    CHECK(rd32(0x130) == 0x185c8 && rd16(0x900) == 62 && rd32(0x904) == 0x1a6c8 && rd32(0x908) == 0x1a5c8);
    CHECK(ram[0x910] == 6 && !memcmp(ram + 0x911, "Finder", 6));
    for (unsigned i = 0x917; i < 0x930; ++i) CHECK(ram[i] == 0);
    CHECK(rd16(0x934) == 32 && rd32(0xa50) == 0x4100 && rd16(0xa5a) == 62 && rd16(0xa60) == 0);
    /* The lookup state now serves the new file: ICON 128 and CODE 2 resolve through the attached resident map. */
    CHECK(fork_slot.reference == 62 && lookup.ready == 1 && lookup.map == ram + 0x4104);
    cs_get_plan plan;
    CHECK(cs_startup_get_locate(&lookup, &volume, &work, &fork_slot, ram + 0x4104, MAP_LENGTH, staging, sizeof staging,
          0x49434f4e, 128, &plan) == CS_GET_FOUND && plan.length == ICON_LENGTH && plan.offset == FORK_DATA + 776u && plan.attributes == 0);
    CHECK(cs_startup_get_locate(&lookup, &volume, &work, &fork_slot, ram + 0x4104, MAP_LENGTH, staging, sizeof staging,
          0x434f4445, 2, &plan) == CS_GET_FOUND && plan.length == CODE2_LENGTH && plan.record == 70);
    CHECK(cs_startup_get_locate(&lookup, &volume, &work, &fork_slot, ram + 0x4104, MAP_LENGTH, staging, sizeof staging,
          0x434f4445, 3, &plan) == CS_GET_ABSENT);
    /* The caller's own spans were not written. */
    CHECK(sum(0x77a0, 0x77c0) == frame && sum(0x8340, 0x8342) == trap);
    return 0;
}

static int bounded_limit(void)
{
    /* A lower ApplLimit than the stack would give stays: the limit is never raised. */
    cs_launch_in in = make_input("Finder");
    in.application_limit = 0x18000;
    reset_world();
    cs_launch_out out;
    CHECK(cs_launch_prepare(&in, &out) == CS_LAUNCH_OK && out.application_limit == 0x18000 && rd32(0x130) == 0x18000);
    /* Looking the name up is case-insensitive like the other startup lookups. */
    in = make_input("fINDER");
    reset_world();
    CHECK(cs_launch_prepare(&in, &out) == CS_LAUNCH_OK && ram[0x910] == 6 && !memcmp(ram + 0x911, "fINDER", 6));
    return 0;
}

static void rebuild(void)
{
    build_fork();
    memcpy(disk[6], fork, 512); memcpy(disk[8], fork + 512, 512); memcpy(disk[7], fork + 1024, 512);
}

/* resPreload (SPEC-0169 L10): flagged resources load at launch, in map order, into the zone their attributes name. */
static int preload_cases(void)
{
    cs_launch_out out;
    cs_get_plan plan;
    /* CODE 2 (20 bytes) and ICON 128 (8 bytes) preload: blocks follow segment 1's at 0xA3C0 (24 bytes, then 12). */
    attr_code2 = 0x04; attr_icon = 0x04; rebuild();
    cs_launch_in in = make_input("Finder");
    reset_world();
    CHECK(cs_launch_prepare(&in, &out) == CS_LAUNCH_OK);
    CHECK(out.heap.application_next == 0xa3e4 && out.heap.system_next == 0x4162);
    CHECK(rd32(0xa3c0) == 0xa3c4 && memcmp(ram + 0xa3c4, code2, sizeof code2) == 0);
    CHECK(rd32(0xa3d8) == 0xa3dc && memcmp(ram + 0xa3dc, icon, sizeof icon) == 0);
    CHECK(rd32(0x4104 + 46 + 8) == 0 && rd32(0x4104 + 58 + 8) == 0xa100 && rd32(0x4104 + 70 + 8) == 0xa3c0 &&
          rd32(0x4104 + 82 + 8) == 0xa3d8);
    CHECK(out.entry == 0xa110 && lookup.preload_ok == 1);
    CHECK(cs_startup_get_locate(&lookup, &volume, &work, &fork_slot, ram + 0x4104, MAP_LENGTH, staging, sizeof staging,
          0x49434f4e, 128, &plan) == CS_GET_FOUND && plan.attributes == 0x04);        /* later lookups accept the flag */
    lookup.preload_ok = 0;                                                            /* the default profile still stops */
    CHECK(cs_startup_get_locate(&lookup, &volume, &work, &fork_slot, ram + 0x4104, MAP_LENGTH, staging, sizeof staging,
          0x49434f4e, 128, &plan) == CS_GET_STOP);
    /* The system-heap flag moves a preload block after the map in the system zone. */
    attr_code2 = 0; attr_icon = 0x44; rebuild();
    in = make_input("Finder"); reset_world();
    CHECK(cs_launch_prepare(&in, &out) == CS_LAUNCH_OK);
    CHECK(out.heap.system_next == 0x416e && out.heap.application_next == 0xa3c0);
    CHECK(rd32(0x4162) == 0x4166 && memcmp(ram + 0x4166, icon, sizeof icon) == 0 && rd32(0x4104 + 82 + 8) == 0x4162);
    /* CODE 0 and CODE 1 flagged resPreload load nothing extra: segment 0 is consumed directly, segment 1 once. */
    attr_icon = 0; attr_code0 = 0x04; attr_code1 = 0x04; rebuild();
    in = make_input("Finder"); reset_world();
    CHECK(cs_launch_prepare(&in, &out) == CS_LAUNCH_OK);
    CHECK(out.heap.application_next == 0xa3c0 && out.heap.system_next == 0x4162 && out.segment_handle == 0xa100);
    CHECK(rd32(0x4104 + 46 + 8) == 0 && rd32(0x4104 + 58 + 8) == 0xa100);
    /* A preload resource that does not fit stops the launch with memFull-class MEMORY and changes nothing. */
    attr_code0 = 0; attr_code1 = 0; attr_code2 = 0x04; rebuild();
    if (refused(CS_LAUNCH_MEMORY, "Finder", t_tiny_limit)) return 1;
    /* A read error while loading a preload resource: count the reads a launch without the flag makes, then fail
     * the first reads after them (CODE 2's length prefix is in the fork's second block, LBA 8; its last payload bytes are in the third, LBA 7). */
    attr_code2 = 0; rebuild();
    in = make_input("Finder"); reset_world();
    CHECK(cs_launch_prepare(&in, &out) == CS_LAUNCH_OK);
    const unsigned before_preload = reads;
    attr_code2 = 0x04; rebuild();
    fail_lba = 8; fail_after = before_preload;           /* the length prefix: the lookup cannot tell this from damage */
    if (refused(CS_LAUNCH_FORMAT, "Finder", NULL)) return 1;
    fail_lba = 7;                                          /* the payload's last bytes, while streaming */
    if (refused(CS_LAUNCH_IO, "Finder", NULL)) return 1;
    fail_lba = UINT16_MAX; fail_after = 0;
    /* A caller span anywhere in the free application zone is refused, even past the 32 KB native staging cap. */
    if (refused(CS_LAUNCH_MEMORY, "Finder", t_keep_far)) return 1;
    attr_code2 = 0; rebuild();
    return 0;
}


/* _LoadSeg (SPEC-0171). After a launch the third jump table row (A5 + 32 + 16 = 0x1A6F8) is an unloaded entry for
 * segment 2, whose CODE resource is 20 bytes with a single row at routine offset 6. */
static cs_loadseg_in make_loadseg(const cs_launch_out *launched, const cs_launch_in *in)
{
    cs_loadseg_in l;
    memset(&l, 0, sizeof l);
    l.ram = (uintptr_t)ram;
    l.volume = &volume; l.scratch = &work; l.fork = in->fork; l.work = in->work;
    l.heap = launched->heap;
    l.application_limit = launched->application_limit;
    l.map = launched->map_handle + 4u; l.a5 = launched->a5; l.jump_bytes = launched->jump_bytes;
    l.entry = launched->a5 + 32u + 16u; l.number = 2;
    l.keep[0][0] = 0x77a0; l.keep[0][1] = 0x77c0;
    return l;
}

static void ls_odd_entry(cs_loadseg_in *l) { l->entry += 1; }
static void ls_outside(cs_loadseg_in *l) { l->entry = l->a5 + 32u + l->jump_bytes; }
static void ls_below(cs_loadseg_in *l) { l->entry = l->a5 + 24u; }
static void ls_zero(cs_loadseg_in *l) { l->number = 0; }
static void ls_wrong_number(cs_loadseg_in *l) { l->number = 3; }
static void ls_loaded_row(cs_loadseg_in *l) { l->entry = l->a5 + 32u; l->number = 1; }
static void ls_small_limit(cs_loadseg_in *l) { l->application_limit = 0xa3c8; }
static void ls_keep_block(cs_loadseg_in *l) { l->keep[1][0] = 0xa3c0; l->keep[1][1] = 0xa3c1; }
static void ls_keep_far(cs_loadseg_in *l) { l->keep[1][0] = 0x18000; l->keep[1][1] = 0x18001; }   /* free zone, far from the block */
static void ls_odd_cursor(cs_loadseg_in *l) { l->heap.application_next += 1; }
static void ls_high_limit(cs_loadseg_in *l) { l->application_limit = l->a5 + 2u; }
static void ls_no_work(cs_loadseg_in *l) { l->work = NULL; }
static void ls_other_map(cs_loadseg_in *l) { l->map += 2u; }
static void ls_odd_table(cs_loadseg_in *l) { l->jump_bytes = 20; }
static void ls_big_table(cs_loadseg_in *l) { l->jump_bytes = 520; }
static void ls_sibling_waiting(cs_loadseg_in *l)       /* row 1 (outside segment 2's run) also waits for segment 2 */
{
    uint8_t *row = ram + l->a5 + 32u + 8u;
    row[2] = 0x3f; row[3] = 0x3c; row[4] = 0; row[5] = 2; row[6] = 0xa9; row[7] = 0xf0;
}

static int loadseg_refused(cs_launch_status expected, const char *label, void (*tweak)(cs_loadseg_in *))
{
    cs_launch_in in = make_input("Finder");
    reset_world();
    cs_launch_out launched;
    CHECK(cs_launch_prepare(&in, &launched) == CS_LAUNCH_OK);
    cs_loadseg_in l = make_loadseg(&launched, &in);
    if (tweak) tweak(&l);
    cs_loadseg_out out; memset(&out, 0xa5, sizeof out);
    uint8_t before_out[sizeof out]; memcpy(before_out, &out, sizeof out);
    uint32_t low = sum(0, 0x1000), sys = sum(0x4000, launched.heap.system_next), app = sum(0xa000, launched.heap.application_next);
    uint32_t table = sum(launched.a5, 0x1a700), frame = sum(0x77a0, 0x77c0);
    cs_launch_status status = cs_launch_load_segment(&l, &out);
    if (status != expected) fprintf(stderr, "loadseg case %s: got %d wanted %d\n", label, (int)status, (int)expected);
    CHECK(status == expected);
    CHECK(!memcmp(&out, before_out, sizeof out));
    CHECK(sum(0, 0x1000) == low && sum(0x4000, launched.heap.system_next) == sys && sum(0xa000, launched.heap.application_next) == app);
    CHECK(sum(launched.a5, 0x1a700) == table && sum(0x77a0, 0x77c0) == frame);
    return 0;
}

static int loadseg_cases(void)
{
    cs_launch_out launched;
    cs_loadseg_out out;
    attr_code0 = attr_code1 = attr_code2 = attr_icon = 0; rebuild();
    /* A segment that is not yet resident: the block follows segment 1's (0xA3C0), 4 + 20 bytes, then the row converts. */
    cs_launch_in in = make_input("Finder");
    reset_world();
    CHECK(cs_launch_prepare(&in, &launched) == CS_LAUNCH_OK && launched.jump_bytes == 24 && launched.heap.application_next == 0xa3c0);
    cs_loadseg_in l = make_loadseg(&launched, &in);
    uint32_t low = sum(0, 0x1000), sys = sum(0x4000, 0x4162), rows01 = sum(0x1a6e8, 0x1a6f8), globals = sum(0x1a5c8, 0x1a6e8);
    memset(&out, 0xa5, sizeof out);
    CHECK(cs_launch_load_segment(&l, &out) == CS_LAUNCH_OK);
    CHECK(out.block == 0xa3c0 && out.heap.application_next == 0xa3d8 && out.heap.system_next == launched.heap.system_next);
    CHECK(rd32(0xa3c0) == 0xa3c4 && memcmp(ram + 0xa3c4, code2, sizeof code2) == 0);
    /* The row: segment 2, JMP, payload + 4 + routine offset 6; its neighbours are untouched. */
    CHECK(rd16(0x1a6f8) == 2 && rd16(0x1a6fa) == 0x4ef9 && rd32(0x1a6fc) == 0xa3ce);
    CHECK(sum(0x1a6e8, 0x1a6f8) == rows01 && sum(0x1a5c8, 0x1a6e8) == globals && sum(0, 0x1000) == low);
    /* The reference record for CODE 2 (map + 70) now holds the handle; the other records do not change. */
    CHECK(rd32(0x4104 + 70 + 8) == 0xa3c0 && rd32(0x4104 + 58 + 8) == 0xa100 && rd32(0x4104 + 46 + 8) == 0);
    CHECK(sum(0x4000, 0x4104 + 70 + 8) + sum(0x4104 + 70 + 12, 0x4162) != 0 && sys != 0);
    /* A second call for the same entry finds a loaded row and refuses; a call for another waiting segment still works. */
    l.heap = out.heap;
    cs_loadseg_out again; memset(&again, 0xa5, sizeof again);
    CHECK(cs_launch_load_segment(&l, &again) == CS_LAUNCH_ENTRY);
    /* A segment that a preload made resident is reused: no allocation, the same handle. */
    attr_code2 = 0x04; rebuild();
    in = make_input("Finder"); reset_world();
    CHECK(cs_launch_prepare(&in, &launched) == CS_LAUNCH_OK && launched.heap.application_next == 0xa3d8);
    l = make_loadseg(&launched, &in);
    CHECK(cs_launch_load_segment(&l, &out) == CS_LAUNCH_OK);
    CHECK(out.block == 0xa3c0 && out.heap.application_next == 0xa3d8 && rd32(0xa3c0) == 0xa3c4);
    CHECK(rd16(0x1a6f8) == 2 && rd16(0x1a6fa) == 0x4ef9 && rd32(0x1a6fc) == 0xa3ce && rd32(0x4104 + 70 + 8) == 0xa3c0);
    /* Caller errors and malformed state. */
    attr_code2 = 0; rebuild();
    if (loadseg_refused(CS_LAUNCH_ARGUMENT, "odd entry", ls_odd_entry) || loadseg_refused(CS_LAUNCH_ARGUMENT, "outside", ls_outside) ||
        loadseg_refused(CS_LAUNCH_ARGUMENT, "below", ls_below) || loadseg_refused(CS_LAUNCH_ARGUMENT, "zero", ls_zero) ||
        loadseg_refused(CS_LAUNCH_ARGUMENT, "odd cursor", ls_odd_cursor) || loadseg_refused(CS_LAUNCH_ARGUMENT, "high limit", ls_high_limit) ||
        loadseg_refused(CS_LAUNCH_ARGUMENT, "no work", ls_no_work) || loadseg_refused(CS_LAUNCH_ARGUMENT, "other map", ls_other_map) ||
        loadseg_refused(CS_LAUNCH_ARGUMENT, "odd table", ls_odd_table) || loadseg_refused(CS_LAUNCH_ARGUMENT, "big table", ls_big_table))
        return 1;
    if (loadseg_refused(CS_LAUNCH_ENTRY, "wrong number", ls_wrong_number) || loadseg_refused(CS_LAUNCH_ENTRY, "loaded row", ls_loaded_row) ||
        loadseg_refused(CS_LAUNCH_ENTRY, "sibling waiting", ls_sibling_waiting))
        return 1;
    if (loadseg_refused(CS_LAUNCH_MEMORY, "small limit", ls_small_limit) || loadseg_refused(CS_LAUNCH_MEMORY, "keep block", ls_keep_block) ||
        loadseg_refused(CS_LAUNCH_MEMORY, "keep far", ls_keep_far))
        return 1;
    /* The row names a segment the file does not hold. */
    in = make_input("Finder"); reset_world();
    CHECK(cs_launch_prepare(&in, &launched) == CS_LAUNCH_OK);
    ram[0x1a6fd] = 3;
    l = make_loadseg(&launched, &in); l.number = 3;
    memset(&out, 0xa5, sizeof out);
    CHECK(cs_launch_load_segment(&l, &out) == CS_LAUNCH_NO_CODE && out.block == 0xa5a5a5a5u);
    /* A failed read of the payload. */
    in = make_input("Finder"); reset_world();
    CHECK(cs_launch_prepare(&in, &launched) == CS_LAUNCH_OK);
    l = make_loadseg(&launched, &in);
    fail_lba = 7; fail_after = reads;                        /* the payload's last bytes, after the launch's own reads */
    CHECK(cs_launch_load_segment(&l, &out) == CS_LAUNCH_IO && rd16(0x1a6f8) == 6 && rd32(0x4104 + 70 + 8) == 0);
    fail_lba = UINT16_MAX; fail_after = 0;
    /* A segment header that names rows beyond the table, or none. */
    for (unsigned k = 0; k < 2; ++k) {
        build_fork(); fork[FORK_DATA + 748 + 4 + 3] = k ? 0 : 2;
        memcpy(disk[6], fork, 512); memcpy(disk[8], fork + 512, 512); memcpy(disk[7], fork + 1024, 512);
        in = make_input("Finder"); reset_world();
        CHECK(cs_launch_prepare(&in, &launched) == CS_LAUNCH_OK);
        l = make_loadseg(&launched, &in);
        CHECK(cs_launch_load_segment(&l, &out) == CS_LAUNCH_BAD_CODE && rd16(0x1a6f8) == 6);
    }
    /* A segment whose header names rows that do not include the caller's entry. */
    build_fork(); fork[FORK_DATA + 748 + 4 + 1] = 8;       /* the run is row 1, not row 2 (row 1 already names segment 1) */
    memcpy(disk[6], fork, 512); memcpy(disk[8], fork + 512, 512); memcpy(disk[7], fork + 1024, 512);
    in = make_input("Finder"); reset_world();
    CHECK(cs_launch_prepare(&in, &launched) == CS_LAUNCH_OK);
    l = make_loadseg(&launched, &in);
    CHECK(cs_launch_load_segment(&l, &out) == CS_LAUNCH_ENTRY);
    rebuild();
    return 0;
}

int main(void)
{
    if (fixture()) return 1;
    if (expect_success() || bounded_limit() || preload_cases() || loadseg_cases()) return 1;
    /* Caller errors. */
    if (refused(CS_LAUNCH_ARGUMENT, "Finder", t_sysmap_zero) || refused(CS_LAUNCH_ARGUMENT, "Finder", t_zero_ref) ||
        refused(CS_LAUNCH_ARGUMENT, "Finder", t_busy) || refused(CS_LAUNCH_ARGUMENT, "Finder", t_odd_cursor) ||
        refused(CS_LAUNCH_ARGUMENT, "Finder", t_name_long))
        return 1;
    /* The file, the medium and memory. */
    if (refused(CS_LAUNCH_NO_FILE, "Nothing", NULL) || refused(CS_LAUNCH_MEMORY, "Finder", t_small_limit) ||
        refused(CS_LAUNCH_MEMORY, "Finder", t_keep_map) || refused(CS_LAUNCH_MEMORY, "Finder", t_keep_world) ||
        refused(CS_LAUNCH_MEMORY, "Finder", t_keep_segment) || refused(CS_LAUNCH_CAPACITY, "Finder", t_system_full))
        return 1;
    fail_lba = 8;                        /* the fork's second block, inside segment 1 */
    if (refused(CS_LAUNCH_IO, "Finder", NULL)) return 1;
    fail_lba = 6;                        /* the header block: the open itself fails */
    if (refused(CS_LAUNCH_IO, "Finder", NULL)) return 1;
    fail_lba = UINT16_MAX;
    /* Damaged or unusable code: patch the authored fork and put it back each time. */
    attr_code1 = 0x40; rebuild();                                        /* segment 1 asks for the system heap */
    if (refused(CS_LAUNCH_BAD_CODE, "Finder", NULL)) return 1;
    attr_code1 = 0x80; rebuild();                                        /* an indirect reference: the map is not usable */
    if (refused(CS_LAUNCH_UNAVAILABLE, "Finder", NULL)) return 1;
    attr_code1 = 0; attr_icon = 0x80; rebuild();
    if (refused(CS_LAUNCH_UNAVAILABLE, "Finder", NULL)) return 1;
    attr_icon = 0; attr_code0 = 0x40; rebuild();
    if (refused(CS_LAUNCH_BAD_CODE, "Finder", NULL)) return 1;
    attr_code0 = 0; rebuild();
    CHECK(cs_mfsv_mount(&(const cs_block_device){SECTORS, read_block, NULL}, &work, &volume) == CS_MFSV_OK);
    {
        /* Change one byte of the authored fork and refuse: [file offset in fork] = value. */
        static const struct { unsigned at; unsigned char value; cs_launch_status status; } damage[] = {
            {FORK_DATA + 4 + 15, 48, CS_LAUNCH_BAD_CODE},          /* table offset 48 instead of 32 */
            {FORK_DATA + 4 + 11, 25, CS_LAUNCH_BAD_CODE},          /* table length 25: not whole rows */
            {FORK_DATA + 4 + 16 + 5, 2, CS_LAUNCH_ENTRY},          /* the first row names segment 2 */
            {FORK_DATA + 4 + 16 + 2, 0x3e, CS_LAUNCH_ENTRY},       /* the first row's push word is wrong */
            {FORK_DATA + 4 + 16 + 7, 0xf1, CS_LAUNCH_ENTRY},       /* the first row's trap word is wrong */
            {FORK_DATA + 4 + 16 + 8 + 5, 2, CS_LAUNCH_ENTRY},      /* row 1 names segment 2: segment 1's run is short */
            {FORK_DATA + 4 + 16 + 16 + 5, 1, CS_LAUNCH_ENTRY},     /* row 2 names segment 1 outside its run */
            {FORK_DATA + 4 + 16 + 16 + 5, 0, CS_LAUNCH_ENTRY},     /* a row naming segment 0 */
            {FORK_DATA + 4 + 7, 0xff, CS_LAUNCH_BAD_CODE},         /* globals of 255 bytes: below A5 is odd */
            {FORK_DATA + 4 + 16 + 1, 7, CS_LAUNCH_BAD_CODE},       /* routine offset 7 is odd */
            {FORK_DATA + 4 + 16, 16, CS_LAUNCH_BAD_CODE},          /* routine offset 0x1008 lies beyond the segment */
            {FORK_DATA + 44 + 4 + 3, 0, CS_LAUNCH_BAD_CODE},       /* segment 1 declares no rows */
            {FORK_DATA + 44 + 4 + 3, 3, CS_LAUNCH_ENTRY},          /* segment 1 declares all three rows; the third names segment 2 */
            {FORK_DATA + 44 + 4 + 3, 4, CS_LAUNCH_BAD_CODE},       /* four rows: past the table's end */
            {FORK_DATA + 44 + 4 + 1, 8, CS_LAUNCH_ENTRY},          /* segment 1's first row at 8: the run is rows 1..2, so row 0 is outside it */
        };
        for (unsigned i = 0; i < sizeof damage / sizeof damage[0]; ++i) {
            build_fork();
            fork[damage[i].at] = damage[i].value;
            memcpy(disk[6], fork, 512); memcpy(disk[8], fork + 512, 512); memcpy(disk[7], fork + 1024, 512);
            if (refused(damage[i].status, "Finder", NULL)) { fprintf(stderr, "damage case %u\n", i); return 1; }
        }
    }
    /* Only the first-row rule is broken: row 0 names segment 2, rows 1 and 2 name segment 1 and segment 1's header
     * covers exactly rows 1 and 2, so every other consistency check passes. */
    build_fork();
    fork[FORK_DATA + 4 + 16 + 5] = 2; fork[FORK_DATA + 4 + 16 + 16 + 5] = 1; fork[FORK_DATA + 44 + 4 + 1] = 8;
    memcpy(disk[6], fork, 512); memcpy(disk[8], fork + 512, 512); memcpy(disk[7], fork + 1024, 512);
    if (refused(CS_LAUNCH_ENTRY, "Finder", NULL)) return 1;
    rebuild();
    /* A world that cannot fit: globals of 0xF000 bytes leave no room for the stack below ApplLimit (the application zone
     * starts at 0xA000 since SPEC-0179, so the free space is 0x10600 bytes less segment 1's block). */
    build_fork(); longword(fork + FORK_DATA + 4 + 4, 0xf000);
    memcpy(disk[6], fork, 512); memcpy(disk[8], fork + 512, 512); memcpy(disk[7], fork + 1024, 512);
    if (refused(CS_LAUNCH_MEMORY, "Finder", NULL)) return 1;
    /* Segment 1 absent: the map names no CODE 1 (change its ID to 5). */
    build_fork(); word(fork + FORK_MAP + 46 + 12, 5);
    memcpy(disk[6], fork, 512); memcpy(disk[8], fork + 512, 512); memcpy(disk[7], fork + 1024, 512);
    if (refused(CS_LAUNCH_NO_CODE, "Finder", NULL)) return 1;
    /* Segment 0 absent likewise. */
    build_fork(); word(fork + FORK_MAP + 46, 9);
    memcpy(disk[6], fork, 512); memcpy(disk[8], fork + 512, 512); memcpy(disk[7], fork + 1024, 512);
    if (refused(CS_LAUNCH_NO_CODE, "Finder", NULL)) return 1;
    printf("%u startup launch checks passed\n", checks);
    return 0;
}
