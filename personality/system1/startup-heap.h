/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#ifndef CLASSICK_SYSTEM1_STARTUP_HEAP_H
#define CLASSICK_SYSTEM1_STARTUP_HEAP_H
#include "../../core/memory/manager.h"

/* SPEC-0146 as superseded by SPEC-0179. Guest addresses for the two fixed startup zones. The system zone is
 * [SYS_ZONE, APP_ZONE) but allocations in it stop at SYS_LIMIT: the bytes between SYS_LIMIT and APP_ZONE belong
 * to the startup stack, the handoff code the disk loads at $8000 and the profile's test fixtures. */
#define CS_STARTUP_SYS_ZONE UINT32_C(0x4000)
#define CS_STARTUP_SYS_LIMIT UINT32_C(0x7600)
#define CS_STARTUP_APP_ZONE UINT32_C(0xa000)
#define CS_STARTUP_HEAP_END UINT32_C(0x1a700)
#define CS_STARTUP_MEM_ERR 0x220u

typedef struct {
    uint32_t system_next, application_next;
} cs_startup_heap;

void cs_startup_heap_init(cs_startup_heap *heap);
/* Borrow the full SPEC-0137 low-memory window, beginning at guest $100. */
void cs_startup_heap_globals(volatile uint8_t *page100);
/* Mutates the supplied candidate only on allocation. A port using a fallible
 * RAM backend commits this candidate after completing the required RAM writes.
 * Return 0 on invalid configuration or unsupported trap; leave outputs alone. */
int cs_startup_new_ptr(cs_startup_heap *next, uint32_t current, uint32_t limit,
    uint16_t word, uint32_t size, cs_mm_reply *reply);

/* SPEC-0161. NewHandle (A122 with the same SYS and CLEAR flags). A handle is a four-byte
 * master pointer followed by a payload of at least two bytes, taken from the same
 * cursors with the same exhaustion rules. reply->value is the handle (the master pointer's
 * address); the payload starts four bytes later, and a port stores that address in the master
 * pointer and zeroes `size` payload bytes for CLEAR. Same contract as cs_startup_new_ptr. */
#define CS_STARTUP_HANDLE_MASTER_BYTES 4u
int cs_startup_new_handle(cs_startup_heap *next, uint32_t current, uint32_t limit,
    uint16_t word, uint32_t size, cs_mm_reply *reply);

/* SPEC-0162. InitApplZone discards every block in the application zone: the cursor returns to the
 * first application allocation. The system zone and ApplLimit are untouched. A port stores the
 * application zone as TheZone and clears the memory-error word. */
void cs_startup_init_appl_zone(cs_startup_heap *heap);

/* SPEC-0166. CompactMem (A04C current zone, A44C system zone). The startup allocator has no free blocks, so
 * nothing can move: the largest allocatable block is the zone's remaining capacity, the same bound a NewPtr of
 * that size passes. `largest` is that size (zero when the zone is full or ApplLimit lies below the cursor).
 * Same configuration checks as cs_startup_new_ptr; any other word, or a bad configuration, returns 0 and leaves
 * `largest` alone. The heap is never changed. */
int cs_startup_compact_mem(const cs_startup_heap *heap, uint32_t current, uint32_t limit,
    uint16_t word, uint32_t *largest);
#endif
