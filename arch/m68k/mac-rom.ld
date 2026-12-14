/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. */
OUTPUT_FORMAT("elf32-m68k")
OUTPUT_ARCH(m68k)
ENTRY(cs_mac_reset)
MEMORY { ROM (rx) : ORIGIN = 0x400000, LENGTH = 64K
         RAM (rw) : ORIGIN = 0xB00, LENGTH = 0x1500
         MOUNT (rw) : ORIGIN = 0x2000, LENGTH = 0xc00
         RESWORK (rw) : ORIGIN = 0x2c00, LENGTH = 0x1400 }
SECTIONS {
    .vectors : { KEEP(*(.vectors)) } > ROM
    .seal : { KEEP(*(.seal)) } > ROM
    .text : { *(.text*) *(.rodata*) . = ALIGN(4); } > ROM
    __rom_code_end = .;
    .data : AT(__rom_code_end) {
        __data_start = .; *(.data*) . = ALIGN(4); __data_end = .;
    } > RAM
    __data_load = LOADADDR(.data);
    .bss (NOLOAD) : {
        __bss_start = .; *(.bss*) *(COMMON) . = ALIGN(4); __bss_end = .;
    } > RAM
    .mount_storage (NOLOAD) : {
        __mount_work_begin = .; *(.mount_work) __mount_work_end = .;
        KEEP(*(.mount_stack)) __mount_stack_top = .;
    } > MOUNT
    /* Cold reset can use this memory on the way down from $4000. Only the
       returning resource service uses these buffers, after guest handoff. */
    .map_storage (NOLOAD) : {
        __map_work_begin = .; *(.map_work) __map_work_end = .;
    } > RESWORK
    __rom_end = __rom_code_end + SIZEOF(.data);
    /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
ASSERT(SIZEOF(.vectors) == 256, "Reset/vector span differs")
ASSERT(ADDR(.seal) == 0x400100 && SIZEOF(.seal) == 4, "Seal location differs")
ASSERT(__bss_end <= 0x2000, "Own data/BSS exceeds reserved span")
ASSERT(__rom_end <= 0x410000, "Demonstrator ROM exceeds 64 KiB")
