/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#ifndef CLASSICK_SYSTEM1_STARTUP_SCRAP_H
#define CLASSICK_SYSTEM1_STARTUP_SCRAP_H
#include <stdint.h>

/* SPEC-0178. The Scrap Manager's published scrap information record (Inside Macintosh: More Macintosh Toolbox,
 * "Scrap Manager"; Inside Macintosh Volume II/IV low-memory globals) lives in low memory at $960: ScrapSize (long,
 * the scrap's size in bytes), ScrapHandle (long, the scrap's handle when it is in memory, otherwise NIL), ScrapCount
 * (word, a number that changes whenever ZeroScrap is called), ScrapState (word: positive, the scrap is in memory;
 * zero, on disk; negative, not initialized) and ScrapName (long, a pointer to the file name when the scrap is on
 * disk). The startup profile seeds the record uninitialized, and the first _InfoScrap creates an empty scrap in
 * memory (the published InfoScrap calls ZeroScrap for an uninitialized scrap; ZeroScrap creates a scrap that does not
 * exist, in memory). Every value other than those four statements is a port decision (SPEC-0178 S1-S3). */
#define CS_STARTUP_SCRAP_ADDRESS 0x960u
#define CS_STARTUP_SCRAP_BYTES 16u

void cs_startup_scrap_seed(volatile uint8_t *scrap);
/* ScrapState as a signed word: negative not initialized, zero on disk, positive in memory. */
int16_t cs_startup_scrap_state(const volatile uint8_t *scrap);
/* ZeroScrap for a scrap that does not exist: an empty scrap in memory held by `handle`. */
void cs_startup_scrap_create(volatile uint8_t *scrap, uint32_t handle);
/* ZeroScrap for a scrap in memory: empty it and change ScrapCount. */
void cs_startup_scrap_empty(volatile uint8_t *scrap);

#endif
