/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
#ifndef CLASSICK_STARTUP_SYS_ERROR_H
#define CLASSICK_STARTUP_SYS_ERROR_H

/* SysError ($A9C9) in the disk-startup profile (SPEC-0159). `PROCEDURE SysError(errorCode: INTEGER)`
 * receives the code in the low word of D0 and has no result; its stack frame is the return PC only.
 * The startup profile accepts exactly one code, the startup greeting (40), and draws nothing: this is a
 * labelled scope boundary, not an implementation of the System Error Handler. Every other code is terminal. */
#define CS_STARTUP_SYS_ERROR_GREETING 40u
#define CS_STARTUP_SYS_ERROR_FRAME_BYTES 4u

#endif
