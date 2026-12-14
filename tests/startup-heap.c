/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#include "../personality/system1/startup-heap.h"
#include "../personality/system1/startup-globals.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "line %d: %s\n", __LINE__, #expr); exit(1); \
} } while (0)

static void allocation(cs_startup_heap *heap, uint32_t current, uint32_t limit,
    uint16_t trap, uint32_t size, uint32_t expected)
{
    cs_startup_heap previous = *heap;
    cs_mm_reply reply = {22, 33, 44};
    CHECK(cs_startup_new_ptr(heap, current, limit, trap, size, &reply));
    CHECK(reply.value == expected && reply.moved == 0);
    CHECK(reply.code == (expected ? CS_MM_NO_ERROR : CS_MM_FULL));
    if (!expected) {
        CHECK(heap->system_next == previous.system_next);
        CHECK(heap->application_next == previous.application_next);
    }
}

static void refused(cs_startup_heap *heap, uint32_t current, uint32_t limit,
    uint16_t trap)
{
    cs_startup_heap previous = *heap;
    cs_mm_reply reply = {22, 33, 44};
    CHECK(!cs_startup_new_ptr(heap, current, limit, trap, 2, &reply));
    CHECK(reply.code == 22 && reply.value == 33 && reply.moved == 44);
    CHECK(heap->system_next == previous.system_next);
    CHECK(heap->application_next == previous.application_next);
}

/* SPEC-0161: the same contract with a four-byte master pointer in front of the payload. */
static void handle(cs_startup_heap *heap, uint32_t current, uint32_t limit,
    uint16_t trap, uint32_t size, uint32_t expected)
{
    cs_startup_heap previous = *heap;
    cs_mm_reply reply = {22, 33, 44};
    CHECK(cs_startup_new_handle(heap, current, limit, trap, size, &reply));
    CHECK(reply.value == expected && reply.moved == 0);
    CHECK(reply.code == (expected ? CS_MM_NO_ERROR : CS_MM_FULL));
    if (!expected) {
        CHECK(heap->system_next == previous.system_next);
        CHECK(heap->application_next == previous.application_next);
    }
}

static void handle_refused(cs_startup_heap *heap, uint32_t current, uint32_t limit, uint16_t trap)
{
    cs_startup_heap previous = *heap;
    cs_mm_reply reply = {22, 33, 44};
    CHECK(!cs_startup_new_handle(heap, current, limit, trap, 2, &reply));
    CHECK(reply.code == 22 && reply.value == 33 && reply.moved == 44);
    CHECK(heap->system_next == previous.system_next);
    CHECK(heap->application_next == previous.application_next);
}

static void handles(void)
{
    const uint32_t app = 0xa000, sys = 0x4000, end = 0x1a700;
    cs_startup_heap heap;
    cs_startup_heap_init(&heap);
    /* Master pointer plus payload, rounded to even; a zero size reserves two payload bytes. */
    handle(&heap, app, end, 0xa122, 0x23, 0xa080);
    handle(&heap, app, end, 0xa322, 8, 0xa0a8);
    handle(&heap, app, end, 0xa122, 0, 0xa0b4);
    handle(&heap, app, end, 0xa522, 5, 0x4080);
    handle(&heap, sys, end, 0xa122, 1, 0x408a);   /* The current zone can be the system zone. */
    handle(&heap, app, end, 0xa722, 12, 0x4090);
    handle(&heap, app, end, 0xa122, UINT32_MAX, 0);
    handle(&heap, app, end, 0xa322, UINT32_C(0x80000000), 0);
    handle(&heap, app, end, 0xa122, UINT32_C(0x7fffffff), 0);
    handle(&heap, app, end, 0xa122, end + 1, 0);
    /* A four-byte master pointer counts against the room: a size that fits NewPtr can fail here. */
    cs_startup_heap_init(&heap);
    handle(&heap, app, end, 0xa122, 0x1067d, 0);
    handle(&heap, app, end, 0xa122, 0x1067e, 0);
    handle(&heap, app, end, 0xa122, 0x1067c, 0xa080);
    handle(&heap, app, end, 0xa122, 0, 0);
    cs_startup_heap_init(&heap);
    handle(&heap, app, 0xa084, 0xa122, 0, 0);          /* Six bytes do not fit in four. */
    handle(&heap, app, 0xa086, 0xa122, 1, 0xa080);    /* Four plus one rounds to exactly six. */
    handle(&heap, app, 0xa086, 0xa122, 0, 0);
    cs_startup_heap_init(&heap);
    handle(&heap, app, 0xa086, 0xa122, 0, 0xa080);    /* The two reserved payload bytes fit exactly. */
    /* Only NewHandle's own word is accepted, and NewPtr no longer accepts it. */
    cs_startup_heap_init(&heap);
    handle_refused(&heap, app, end, 0xa11e);
    handle_refused(&heap, app, end, 0xa022);
    handle_refused(&heap, app, end, 0xa922);
    handle_refused(&heap, app, end, 0xa12a);
    handle_refused(&heap, app + 2, end, 0xa122);
    handle_refused(&heap, app, end + 2, 0xa122);
    handle_refused(&heap, app, end - 1, 0xa122);
    refused(&heap, app, end, 0xa122);
    refused(&heap, app, end, 0xa722);
    cs_mm_reply reply = {22, 33, 44};
    CHECK(!cs_startup_new_handle(NULL, app, end, 0xa122, 2, &reply));
    CHECK(!cs_startup_new_handle(&heap, app, end, 0xa122, 2, NULL));
}

/* SPEC-0162: InitApplZone returns the application cursor to the zone's start and leaves the system zone alone. */
static void init_appl_zone(void)
{
    const uint32_t app = 0xa000, sys = 0x4000, end = 0x1a700;
    cs_startup_heap heap;
    cs_startup_heap_init(&heap);
    cs_startup_heap fresh = heap;
    cs_startup_init_appl_zone(&heap);            /* A fresh heap is unchanged. */
    CHECK(heap.application_next == fresh.application_next && heap.system_next == fresh.system_next);
    allocation(&heap, app, end, 0xa11e, 0x10, 0xa080);
    handle(&heap, app, end, 0xa122, 0x20, 0xa090);
    allocation(&heap, app, end, 0xa51e, 0x18, 0x4080);
    allocation(&heap, sys, end, 0xa11e, 8, 0x4098);
    CHECK(heap.application_next == 0xa0b4 && heap.system_next == 0x40a0);
    cs_startup_init_appl_zone(&heap);
    CHECK(heap.application_next == 0xa080 && heap.system_next == 0x40a0);
    allocation(&heap, app, end, 0xa11e, 0x10, 0xa080);
    allocation(&heap, sys, end, 0xa11e, 4, 0x40a0);
    /* A full zone is empty again, and a lowered limit still bounds it. */
    allocation(&heap, app, end, 0xa11e, 0x10670, 0xa090);
    allocation(&heap, app, end, 0xa11e, 2, 0);
    cs_startup_init_appl_zone(&heap);
    allocation(&heap, app, end, 0xa11e, 0x1067c, 0xa080);
    cs_startup_init_appl_zone(&heap);
    allocation(&heap, app, 0xa100, 0xa11e, 0x80, 0xa080);
    allocation(&heap, app, 0xa100, 0xa11e, 2, 0);
    cs_startup_init_appl_zone(&heap);
    handle(&heap, app, 0xa100, 0xa122, 0x7a, 0xa080);
    handle(&heap, app, 0xa100, 0xa122, 0, 0);
}

/* SPEC-0166: CompactMem reports a zone's remaining capacity, which is exactly the largest NewPtr that succeeds. */
static void compact(const cs_startup_heap *heap, uint32_t current, uint32_t limit, uint16_t word, uint32_t expected)
{
    cs_startup_heap before = *heap, copy = *heap;
    uint32_t largest = 0xdeadbeef;
    CHECK(cs_startup_compact_mem(heap, current, limit, word, &largest));
    CHECK(largest == expected && memcmp(&before, heap, sizeof before) == 0);
    /* The reported size is allocatable, and two more bytes are not. */
    cs_mm_reply reply = {0, 0, 0};
    uint16_t plain = (uint16_t)(0xa11e | (word & 0x0400u));
    CHECK(cs_startup_new_ptr(&copy, current, limit, plain, largest, &reply));
    CHECK(reply.code == CS_MM_NO_ERROR || largest == 0);
    copy = before;
    CHECK(cs_startup_new_ptr(&copy, current, limit, plain, largest + 2, &reply));
    CHECK(reply.code == CS_MM_FULL && memcmp(&copy, &before, sizeof copy) == 0);
}

static void compact_refused(const cs_startup_heap *heap, uint32_t current, uint32_t limit, uint16_t word)
{
    cs_startup_heap before = *heap;
    uint32_t largest = 0xdeadbeef;
    CHECK(!cs_startup_compact_mem(heap, current, limit, word, &largest));
    CHECK(largest == 0xdeadbeef && memcmp(&before, heap, sizeof before) == 0);
}

static void compact_mem(void)
{
    const uint32_t app = 0xa000, sys = 0x4000, end = 0x1a700;
    cs_startup_heap heap;
    cs_startup_heap_init(&heap);
    compact(&heap, app, end, 0xa04c, 0x10680);       /* current zone: the application zone */
    compact(&heap, app, end, 0xa44c, 0x3580);       /* SYS: the system zone, whatever is current */
    compact(&heap, sys, end, 0xa04c, 0x3580);       /* the system zone is current */
    compact(&heap, sys, end, 0xa44c, 0x3580);
    allocation(&heap, app, end, 0xa11e, 0x10, 0xa080);
    handle(&heap, app, end, 0xa122, 0x20, 0xa090);
    allocation(&heap, sys, end, 0xa11e, 0x18, 0x4080);
    compact(&heap, app, end, 0xa04c, end - 0xa0b4);
    compact(&heap, app, end, 0xa44c, 0x7600 - 0x4098);
    /* ApplLimit bounds the application zone only. */
    compact(&heap, app, 0xa100, 0xa04c, 0xa100 - 0xa0b4);
    compact(&heap, app, 0xa100, 0xa44c, 0x7600 - 0x4098);
    compact(&heap, app, 0xa0b4, 0xa04c, 0);
    compact(&heap, app, 0xa080, 0xa04c, 0);        /* a limit below the cursor leaves nothing */
    /* A full zone reports zero, and a discarded application zone is empty again. */
    allocation(&heap, app, end, 0xa11e, end - 0xa0b4, 0xa0b4);
    compact(&heap, app, end, 0xa04c, 0);
    cs_startup_init_appl_zone(&heap);
    compact(&heap, app, end, 0xa04c, 0x10680);
    allocation(&heap, sys, end, 0xa51e, 0x7600 - 0x4098, 0x4098);
    compact(&heap, sys, end, 0xa44c, 0);
    compact(&heap, app, end, 0xa44c, 0);
    /* Only A04C and A44C, and only a valid configuration. */
    cs_startup_heap_init(&heap);
    static const uint16_t other[] = {0xa24c, 0xa64c, 0xa04d, 0xa04e, 0xa14c, 0xa84c, 0xa11e, 0xa122, 0xa44d, 0x044c, 0};
    for (unsigned i = 0; i < sizeof other / sizeof other[0]; ++i)
        compact_refused(&heap, app, end, other[i]);
    compact_refused(&heap, app + 2, end, 0xa04c);
    compact_refused(&heap, 0, end, 0xa04c);
    compact_refused(&heap, app, end + 2, 0xa04c);
    compact_refused(&heap, app, end - 1, 0xa04c);
    compact_refused(&heap, app, 0xa07e, 0xa04c);
    uint32_t largest = 0xdeadbeef;
    CHECK(!cs_startup_compact_mem(NULL, app, end, 0xa04c, &largest) && largest == 0xdeadbeef);
    CHECK(!cs_startup_compact_mem(&heap, app, end, 0xa04c, NULL));
    cs_startup_heap broken = heap;
    broken.system_next = 0x407e;
    compact_refused(&broken, app, end, 0xa44c);
    broken = heap;
    broken.application_next = end + 2;
    compact_refused(&broken, app, end, 0xa04c);
    broken = heap;
    broken.system_next = CS_STARTUP_SYS_LIMIT + 2;   /* SPEC-0179: the system zone ends at SYS_LIMIT, below the gap */
    compact_refused(&broken, app, end, 0xa44c);
}

static void globals(void)
{
    static const struct { unsigned address; uint32_t value; } locations[] = {
        {0x114, 0x1a700}, {0x118, 0xa000}, {0x130, 0x1a700},
        {0x2a6, 0x4000}, {0x2aa, 0xa000}, {0x31a, 0xffffff}
    };
    uint8_t actual[CS_MAC128K_GLOBALS_BYTES + 2];
    uint8_t expected[sizeof actual];
    memset(actual, 0xcc, sizeof actual);
    memset(expected, 0xcc, sizeof expected);
    for (unsigned i = 0; i < sizeof locations / sizeof locations[0]; ++i) {
        unsigned at = 1 + locations[i].address - CS_MAC128K_GLOBALS_BASE;
        for (unsigned n = 0; n < 4; ++n)
            expected[at + n] = (uint8_t)(locations[i].value >> (24 - 8*n));
    }
    cs_startup_heap_globals(actual + 1);
    /* MemErr describes a completed operation. Seeding the zones preserves it. */
    CHECK(actual[1 + 0x220 - CS_MAC128K_GLOBALS_BASE] == 0xcc);
    CHECK(actual[1 + 0x221 - CS_MAC128K_GLOBALS_BASE] == 0xcc);
    CHECK(memcmp(actual, expected, sizeof actual) == 0);
}

int main(void)
{
    const uint32_t app = 0xa000, sys = 0x4000, end = 0x1a700;
    cs_startup_heap heap;
    globals();
    handles();
    init_appl_zone();
    compact_mem();
    cs_startup_heap_init(&heap);
    allocation(&heap, app, end, 0xa11e, 5, 0xa080);
    allocation(&heap, app, end, 0xa31e, 0, 0xa086);
    allocation(&heap, sys, end, 0xa11e, 3, 0x4080);
    allocation(&heap, app, end, 0xa71e, 0, 0x4084);
    allocation(&heap, app, end, 0xa51e, 2, 0x4086);
    allocation(&heap, app, end, 0xa11e, UINT32_MAX, 0);
    allocation(&heap, app, end, 0xa31e, UINT32_C(0x80000000), 0);
    allocation(&heap, app, end, 0xa31e, UINT32_C(0x7fffffff), 0);
    allocation(&heap, app, 0xa08a, 0xa31e, 3, 0);
    allocation(&heap, app, 0xa08a, 0xa31e, 1, 0xa088);
    allocation(&heap, app, 0xa08a, 0xa11e, 0, 0);
    allocation(&heap, app, 0xa080, 0xa11e, 1, 0);
    allocation(&heap, app, 0xa080, 0xa51e, 0x3578, 0x4088);
    allocation(&heap, sys, end, 0xa11e, 0, 0);
    refused(&heap, app + 2, end, 0xa11e);
    refused(&heap, app, end + 2, 0xa11e);
    refused(&heap, app, end - 1, 0xa11e);
    refused(&heap, app, end, 0xa01e);
    refused(&heap, app, end, 0xa91e);
    allocation(&heap, app, end, 0xa11e, end - 0xa08a, 0xa08a);
    allocation(&heap, app, end, 0xa11e, 1, 0);
    /* SPEC-0179: the zones and the reserved gap between them. The disk's boot blocks load at $8000 and its stack starts
     * at $7800; the profile's authored fixtures sit below $9d00; the application zone starts above all of them. */
    CHECK(CS_STARTUP_SYS_ZONE == 0x4000 && CS_STARTUP_SYS_LIMIT == 0x7600 && CS_STARTUP_APP_ZONE == 0xa000);
    CHECK(CS_STARTUP_SYS_LIMIT <= 0x7800 && CS_STARTUP_APP_ZONE >= 0x9d00 && CS_STARTUP_HEAP_END == 0x1a700);
    cs_startup_heap_init(&heap);
    heap.system_next = CS_STARTUP_SYS_LIMIT + 2;
    refused(&heap, app, end, 0xa11e);
    heap.system_next = CS_STARTUP_SYS_LIMIT;
    allocation(&heap, sys, end, 0xa11e, 0, 0);
    return 0;
}
