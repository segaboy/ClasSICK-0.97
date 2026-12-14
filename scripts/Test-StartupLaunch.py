#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Qualify the startup Launch (A9F2, SPEC-0169) on authored MFS disks.

The Mac callers mount an authored volume that holds an authored System file and an authored "Finder" file, run
InitResources and InitApplZone and launch the Finder with a launch parameter block on the stack. The authored
application (tests/startup-launch.S) records what it finds. The suite checks what Launch must do (build the A5 world
and the stack, load segment 1 and convert its jump table rows to loaded entries counted from after the segment header,
publish the low-memory words and the resident map with its handles, load the preload resource, start the application
with every other register zero in supervisor mode, and let a call through the jump table and FlushEvents run) and what it
must not (launch a file that is absent, or a parameter block whose parameter word is not zero). The 286 profile does not
serve Launch: it must refuse the same call.

A second authored application (SPEC-0171) calls an unloaded entry of a second code segment: _LoadSeg must load it,
convert both of its entries, resume the caller with every register, the status register and the stack as before the
call plus the callee's return address on top, and refuse an entry for a segment the file does not hold with no change."""
import argparse
from importlib import import_module
from pathlib import Path
import struct
import subprocess
from tempfile import TemporaryDirectory

from m68k_windows_toolchain import sha

fonts = import_module("Test-StartupInitFonts")
ir, maps, normal, boot, build, cursor = fonts.ir, fonts.maps, fonts.normal, fonts.boot, fonts.build, fonts.cursor
SOURCE = build.ROOT / "tests/startup-launch.S"
SECTIONS = ("launch", "nofile", "param")
TRACE, TRACE_BYTES, GUARD = 0x9100, 0x100, 0x91f0
TOP, APP_ZONE, CELL, STACK, REFERENCE = 0x1a700, 0xa000, 128, 0x2000, 62
SYS_ZONE, SYS_LIMIT = 0x4000, 0x7600       # SPEC-0179: the system zone's extent; the application zone starts at APP_ZONE
ABOVE, BELOW, SECOND_ROUTINE = 48, 256, 0x200
# name: (caller section, whether the application runs, which application)
CASES = {"launch-finder": ("launch", True, "plain"), "file-absent": ("nofile", False, "plain"),
         "parameter-word": ("param", False, "plain"), "load-segment": ("launch", True, "multi"),
         "load-segment-absent": ("launch", False, "multi-absent"), "init-graf": ("launch", True, "graf"),
         "init-graf-bad": ("launch", False, "graf-bad"), "init-fonts-absent": ("launch", False, "graf-nofont"),
         "init-fonts-app": ("launch", False, "graf-appfont"), "init-windows": ("launch", True, "graf-wm"),
         "init-windows-lower": ("launch", True, "graf-wm"),
         "init-windows-nograf": ("launch", False, "graf-wm-nograf"), "init-windows-twice": ("launch", False, "graf-wm-twice"),
         "init-windows-a5": ("launch", False, "graf-wm-a5"), "more-masters": ("launch", True, "graf-mm"),
         "more-masters-full": ("launch", True, "graf-mm-full"), "more-masters-count": ("launch", True, "graf-mm-count"),
         "more-masters-sys": ("launch", True, "graf-mm-sys"), "more-masters-bad": ("launch", False, "graf-mm-bad"),
         "scrap": ("launch", True, "graf-sc"), "scrap-zero-first": ("launch", True, "graf-sc-zero"),
         "scrap-disk": ("launch", False, "graf-sc-disk"), "scrap-disk-info": ("launch", False, "graf-sc-diskinfo"),
         "scrap-full": ("launch", False, "graf-sc-full"), "get-resource-chain": ("launch", True, "graf-ch"),
         "appl-limit": ("launch", True, "graf-al"), "appl-limit-odd": ("launch", False, "graf-al-odd"),
         "appl-limit-low": ("launch", False, "graf-al-low"), "get-cursor": ("launch", True, "graf-cu"),
         "port-services": ("launch", True, "graf-qp"), "port-nograf": ("launch", False, "graf-qp-nograf"),
         "port-odd": ("launch", False, "graf-qp-odd"), "port-text-nothing": ("launch", False, "graf-qp-noport"),
         "port-bad-region": ("launch", False, "graf-qp-badrgn"), "port-no-window-port": ("launch", False, "graf-qp-nowm")}
FONT_CASES = {
    "width-system": None, "width-override": None, "width-default": "DEFAULT_SIZE",
    "width-application": "APPLICATION_FONT", "width-face": "STYLED",
    "width-extra": "SPACED", "width-absent": "ABSENT_SIZE",
}
for case, variant in FONT_CASES.items():
    CASES[case] = ("launch", variant in (None, "DEFAULT_SIZE"), case)
TE_CASES = {"te-distinct": None, "te-shared": "TE_SAME", "te-odd": "TE_ODD",
            "te-full": "TE_FULL", "te-bad-font": None, "te-absent": None}
for case in TE_CASES:
    CASES[case] = ("launch", case in ("te-distinct", "te-shared"), case)
MENU_CASES = {"menus-empty": None, "menus-system": "MENU_SYSTEM", "menus-no-fonts": "MENU_NOFONTS",
              "menus-no-windows": "MENU_NOWM", "menus-full": "MENU_FULL", "menus-twice": "MENU_TWICE"}
for case in MENU_CASES:
    CASES[case] = ("launch", case in ("menus-empty", "menus-system"), case)
GET_MENU_CASES = {"menu-app": None, "menu-system": None, "menu-absent": None,
                  "menu-truncated": None, "menu-custom": None, "menu-early": "GETMENU_EARLY",
                  "menu-unsupported-message": "GETMENU_DRAW"}
for case in GET_MENU_CASES:
    CASES[case] = ("launch", case in ("menu-app", "menu-system", "menu-absent"), case)
DETACH_CASES = ("menu-detach-app", "menu-detach-system")
INSERT_CASES = {"insert-before": None, "insert-unknown": "INS_MISSING", "insert-full": "INS_FULL",
                "insert-submenu": "INS_SUBMENU", "insert-bad": "INS_BAD"}
for case, variant in INSERT_CASES.items():
    CASES[case] = ("launch", variant in (None, "INS_MISSING"), case)
for case in DETACH_CASES:
    GET_MENU_CASES[case] = "MENU_DETACH"
    CASES[case] = ("launch", True, case)
ICON = bytes(0xc0 + i for i in range(8))
FONT = bytes(0x30 + i for i in range(24))      # an authored stand-in payload for the system font resource
APPFONT = bytes(0x70 + i for i in range(24))   # the application's own 'FONT' 12 in the chain case: different bytes
CHAP, CHAS, SYSR = b"chap-only-12", b"chas-sysh-12", b"sysr-only-12"
# Authored 68-byte stand-ins for CURS payloads (not cursor art): the application's own, its sysHeap one and the System file's.
CURA, CURH, CURS_SYS = (bytes(base + i for i in range(68)) for base in (0x10, 0x50, 0x90))
# The second application's transcript: 0x91f0 (guard, launch-returned flag) through 0x92af.
# Its jump table has four rows (32 bytes), so the space above A5 is 32 + 32 = 64.
MTRACE, MBYTES, TABLE_BYTES, SEG2_ROUTINE, ABOVE2 = 0x91f0, 0xc0, 32, 0x40, 64
TABLE = TOP - ABOVE2 + 32


def application(tools, tmp):
    """The authored application's bytes: section .app of tests/startup-launch.S, ending with its own marker."""
    obj, raw = tmp / "startup-launch-app.o", tmp / "startup-launch-app.bin"
    subprocess.run([tools["gcc"], "-m68000", "-c", SOURCE, "-o", obj], check=True, timeout=60)
    subprocess.run([tools["objcopy"], "-j", ".app", "-O", "binary", obj, raw], check=True, timeout=60)
    app = raw.read_bytes()
    if len(app) != SECOND_ROUTINE + 16 or app[-4:] != b"ENDA":
        raise ValueError("unexpected authored application")
    return app


def section_bytes(tools, tmp, section, marker, define=None):
    """A section of tests/startup-launch.S, assembled with an optional macro, ending with its own marker."""
    obj, raw = tmp / f"startup-launch{section}{bool(define)}.o", tmp / f"startup-launch{section}{bool(define)}.bin"
    subprocess.run([tools["gcc"], "-m68000", *([f"-D{define}=1"] if define else []), "-c", SOURCE, "-o", obj], check=True, timeout=60)
    subprocess.run([tools["objcopy"], "-j", section, "-O", "binary", obj, raw], check=True, timeout=60)
    data = raw.read_bytes()
    if data[-4:] != marker or len(data) % 2:
        raise ValueError(f"unexpected authored section {section}")
    return data


def multi_fork(app, seg2, font=False, *, font_id=12, font_data=FONT, menu=None):
    """The resource fork of the second application: CODE 0 (four rows: segment 1 once, segment 2 twice at routine
    offsets 0 and 0x40, and segment 3, which the file does not hold), CODE 1 and CODE 2 behind their 4-byte segment
    headers (first row at byte 0 for one row, at byte 8 for two) and the preload ICON, in a map of 94 bytes; with
    `font` also an authored 'FONT' resource in a map of 114 bytes."""
    rows = [(0, 1), (0, 2), (SEG2_ROUTINE, 2), (0, 3)]
    code0 = struct.pack(">4I", ABOVE2, BELOW, 32, 32) + b"".join(struct.pack(">HHHH", o, 0x3f3c, n, 0xa9f0) for o, n in rows)
    code1, code2 = struct.pack(">HH", 0, 1) + app, struct.pack(">HH", 8, 2) + seg2
    groups = [(b"CODE", [(0, 0, code0), (1, 0, code1), (2, 0, code2)]), (b"ICON", [(128, 4, ICON)])]
    if font:
        groups.append((b"FONT", [(font_id, 0, font_data)]))
    if menu is not None:
        groups.append((b"MENU", [(37, 0, menu)]))
    return resource_map(groups), code1, code2


def finder_fork(app):
    """The resource fork: CODE 0 (two rows for segment 1), CODE 1 (the application behind its 4-byte segment header,
    rows 0 and 1) and a preload ICON 128, in a map of 82 bytes."""
    code0 = struct.pack(">4I", ABOVE, BELOW, 16, 32) + struct.pack(">HHHH", 0, 0x3f3c, 1, 0xa9f0) + \
        struct.pack(">HHHH", SECOND_ROUTINE, 0x3f3c, 1, 0xa9f0)
    code1 = struct.pack(">HH", 0, 2) + app
    data, offsets = b"", []
    for payload in (code0, code1, ICON):
        offsets.append(len(data))
        data += struct.pack(">I", len(payload)) + payload
    length = 82
    m = bytearray(length)
    struct.pack_into(">HH", m, 24, 28, length)
    struct.pack_into(">H", m, 28, 1)
    m[30:34] = b"CODE"; struct.pack_into(">HH", m, 34, 1, 18)
    m[38:42] = b"ICON"; struct.pack_into(">HH", m, 42, 0, 42)
    for at, ident, attributes, which in ((46, 0, 0, 0), (58, 1, 0, 1), (70, 128, 4, 2)):
        struct.pack_into(">hH", m, at, ident, 0xffff)
        m[at + 4] = attributes
        m[at + 5:at + 8] = offsets[which].to_bytes(3, "big")
    head = struct.pack(">4I", 16, 16 + len(data), len(data), length)
    m[:16] = head
    return head + data + bytes(m), code1


def system_fork(font=False):
    """An authored System file resource fork: no resources (a 32-byte map right after the 16-byte header), or with
    `font` one 'FONT' resource, ID 12, of 24 authored bytes (not font data) in a 50-byte map."""
    if not font:
        m = bytearray(32)
        struct.pack_into(">HHH", m, 24, 28, 30, 0xffff)
        head = struct.pack(">4I", 16, 16, 0, 32)
        m[:16] = head
        return head + bytes(m)
    data = struct.pack(">I", len(FONT)) + FONT
    m = bytearray(50)
    struct.pack_into(">HH", m, 24, 28, 50)
    struct.pack_into(">H", m, 28, 0)
    m[30:34] = b"FONT"; struct.pack_into(">HH", m, 34, 0, 10)
    struct.pack_into(">hH", m, 38, 12, 0xffff)
    m[42] = 0; m[43:46] = (0).to_bytes(3, "big")
    head = struct.pack(">4I", 16, 16 + len(data), len(data), 50)
    m[:16] = head
    return head + data + bytes(m)


def resource_map(groups):
    """A resource fork from [(type, [(id, attributes, payload), ...]), ...]: the 16-byte header, each payload behind its
    four-byte length, and the map (type list, then every reference record of a type together, 12 bytes each)."""
    data, refs = b"", []
    for _, items in groups:
        for ident, attributes, payload in items:
            refs.append((ident, attributes, len(data)))
            data += struct.pack(">I", len(payload)) + payload
    first = 30 + 8 * len(groups)
    m = bytearray(first + 12 * len(refs))
    struct.pack_into(">HH", m, 24, 28, len(m))
    struct.pack_into(">H", m, 28, len(groups) - 1)
    at, reference = 30, first - 28
    for kind, items in groups:
        m[at:at + 4] = kind
        struct.pack_into(">HH", m, at + 4, len(items) - 1, reference)
        at, reference = at + 8, reference + 12 * len(items)
    for n, (ident, attributes, offset) in enumerate(refs):
        record = first + 12 * n
        struct.pack_into(">hH", m, record, ident, 0xffff)
        m[record + 4] = attributes
        m[record + 5:record + 8] = offset.to_bytes(3, "big")
    head = struct.pack(">4I", 16, 16 + len(data), len(data), len(m))
    m[:16] = head
    return head + data + bytes(m)


def chain_forks(app, seg2):
    """The chain case (SPEC-0177): the application holds CODE 0-2, a preload ICON 128, CHAP 7, its own FONT 12 (bytes that
    differ from the System file's) and CHAS 9 with the sysHeap attribute; the System file holds FONT 12 and SYSR 3
    (sysHeap). Returns (application fork, segment 1, segment 2, System fork)."""
    rows = [(0, 1), (0, 2), (SEG2_ROUTINE, 2), (0, 3)]
    code0 = struct.pack(">4I", ABOVE2, BELOW, 32, 32) + b"".join(struct.pack(">HHHH", o, 0x3f3c, n, 0xa9f0) for o, n in rows)
    code1, code2 = struct.pack(">HH", 0, 1) + app, struct.pack(">HH", 8, 2) + seg2
    application_fork = resource_map([(b"CODE", [(0, 0, code0), (1, 0, code1), (2, 0, code2)]), (b"ICON", [(128, 4, ICON)]),
                                     (b"CHAP", [(7, 0, CHAP)]), (b"FONT", [(12, 0, APPFONT)]), (b"CHAS", [(9, 0x40, CHAS)])])
    return application_fork, code1, code2, resource_map([(b"FONT", [(12, 0, FONT)]), (b"SYSR", [(3, 0x40, SYSR)])])


def cursor_forks(app, seg2):
    """The GetCursor case (SPEC-0185): the application holds CODE 0-2, a preload ICON 128, CURS 4 and CURS 6 (sysHeap); the
    System file holds CURS 5. Returns (application fork, segment 1, segment 2, System fork)."""
    rows = [(0, 1), (0, 2), (SEG2_ROUTINE, 2), (0, 3)]
    code0 = struct.pack(">4I", ABOVE2, BELOW, 32, 32) + b"".join(struct.pack(">HHHH", o, 0x3f3c, n, 0xa9f0) for o, n in rows)
    code1, code2 = struct.pack(">HH", 0, 1) + app, struct.pack(">HH", 8, 2) + seg2
    application_fork = resource_map([(b"CODE", [(0, 0, code0), (1, 0, code1), (2, 0, code2)]), (b"ICON", [(128, 4, ICON)]),
                                     (b"CURS", [(4, 0, CURA), (6, 0x40, CURH)])])
    return application_fork, code1, code2, resource_map([(b"CURS", [(5, 0, CURS_SYS)])])


def width_font(normal, missing):
    """Two synthetic characters, one missing, plus the fallback. Two one-word rows."""
    header = struct.pack(">13H", 0x9000, 0x20, 0x21, 9, 0, 0xffff, 9, 2, 11, 1, 1, 0, 1)
    image = bytes.fromhex("1234 5678")
    locations = struct.pack(">4H", 0, 3, 3, 7)
    return header + image + locations + struct.pack(">4H", normal, 0xffff, missing, 0xffff)


def menu_fixture(number, definition=0):
    head = struct.pack(">5HI", number, 0, 0, definition, 0, 7)
    return head + b"\x03Arc\x02Up\0\0\0\0\x01Z\0P\0\0\0"


def case_forks(tools, tmp):
    """kind -> (Finder fork, segment 1 bytes, segment 2 bytes or None, System fork) for every authored application."""
    fork, code1 = finder_fork(application(tools, tmp))
    seg2 = section_bytes(tools, tmp, ".seg2", b"END3")
    forks = {"plain": (fork, code1, None, system_fork()),
             "multi": (*multi_fork(section_bytes(tools, tmp, ".app2", b"END2"), seg2), system_fork()),
             "multi-absent": (*multi_fork(section_bytes(tools, tmp, ".app2", b"END2", "ABSENT"), seg2), system_fork())}
    for kind, define, font, own in (("graf", None, True, False), ("graf-bad", "BADGRAF", True, False),
                                    ("graf-nofont", None, False, False), ("graf-appfont", None, True, True)):
        forks[kind] = (*multi_fork(section_bytes(tools, tmp, ".app3", b"END4", define), seg2, own), system_fork(font))
    for kind, define in (("graf-wm", None), ("graf-wm-nograf", "NOGRAF"), ("graf-wm-twice", "TWICE"),
                         ("graf-wm-a5", "A5BAD")):
        forks[kind] = (*multi_fork(section_bytes(tools, tmp, ".app4", b"END5", define), seg2), system_fork(True))
    for kind, define in (("graf-mm", None), ("graf-mm-full", "FULL"), ("graf-mm-count", "COUNT"), ("graf-mm-sys", "SYSZONE"),
                         ("graf-mm-bad", "BADZONE")):
        forks[kind] = (*multi_fork(section_bytes(tools, tmp, ".app5", b"END6", define), seg2), system_fork(True))
    for kind, define in (("graf-sc", None), ("graf-sc-zero", "ZEROFIRST"), ("graf-sc-disk", "DISK"), ("graf-sc-diskinfo", "DISKINFO"),
                         ("graf-sc-full", "SYSFULL")):
        forks[kind] = (*multi_fork(section_bytes(tools, tmp, ".app6", b"END7", define), seg2), system_fork(True))
    forks["graf-ch"] = chain_forks(section_bytes(tools, tmp, ".app7", b"END8"), seg2)
    for kind, define in (("graf-al", None), ("graf-al-odd", "ODD"), ("graf-al-low", "LOW")):
        forks[kind] = (*multi_fork(section_bytes(tools, tmp, ".app8", b"END9", define), seg2), system_fork(True))
    forks["graf-cu"] = cursor_forks(section_bytes(tools, tmp, ".app9", b"ENDB"), seg2)
    for kind, define in (("graf-qp", None), ("graf-qp-nograf", "NOGRAF"), ("graf-qp-odd", "ODD"), ("graf-qp-noport", "NOPORT"),
                         ("graf-qp-badrgn", "BADRGN"), ("graf-qp-nowm", "NOWM")):
        forks[kind] = (*multi_fork(section_bytes(tools, tmp, ".app10", b"ENDC", define), seg2), system_fork(True))
    system = resource_map([(b"FONT", [(396, 0, width_font(4, 7))])])
    for name, variant in FONT_CASES.items():
        app = section_bytes(tools, tmp, ".app11", b"ENDD", variant)
        forks[name] = (*multi_fork(app, seg2, name == "width-override", font_id=396, font_data=width_font(6, 9)), system)
    for name, variant in TE_CASES.items():
        app = section_bytes(tools, tmp, ".app12", b"ENDE", variant)
        # A nonzero leading distinguishes baseline spacing from image height.
        data = bytearray(width_font(4, 7))
        struct.pack_into(">H", data, 22, 3)
        if name == "te-bad-font":
            data = data[:18]
        ident = 397 if name == "te-absent" else 396
        forks[name] = (*multi_fork(app, seg2), resource_map([(b"FONT", [(ident, 0, bytes(data))])]))
    for name, variant in MENU_CASES.items():
        app = section_bytes(tools, tmp, ".app13", b"ENDF", variant)
        forks[name] = (*multi_fork(app, seg2), system_fork(True))
    for name, variant in GET_MENU_CASES.items():
        app = section_bytes(tools, tmp, ".app14", b"ENDG", variant)
        groups = [(b"FONT", [(12, 0, width_font(4, 7))])]
        if name != "menu-absent":
            groups.append((b"MENU", [(37, 0, menu_fixture(52))]))
        menu = {"menu-app": menu_fixture(53), "menu-detach-app": menu_fixture(53), "menu-truncated": menu_fixture(53)[:-1],
                "menu-custom": menu_fixture(53, 1)}.get(name)
        forks[name] = (*multi_fork(app, seg2, menu=menu), resource_map(groups))
    for name, variant in INSERT_CASES.items():
        app = section_bytes(tools, tmp, ".app15", b"ENDH", variant)
        items = [(37, 0, menu_fixture(52)), (38, 0, menu_fixture(53)), (39, 0, menu_fixture(54))]
        groups = [(b"FONT", [(12, 0, width_font(4, 7))]), (b"MENU", items)]
        forks[name] = (*multi_fork(app, seg2), resource_map(groups))
    return forks


def media(boot_image, finder, system):
    """A 400K authored MFS volume in the layout of the repository's own fixture (Test-MfsVolumeMedia): the boot blocks of
    the caller (with the System file named "Start"), a master directory block at sector 2, two directory sectors from
    sector 4 (one entry each, at the start of its sector) and 1024-byte allocation blocks from sector 16. "Start" holds
    the System resource fork in allocation block 2 and "Finder" its fork in block 3."""
    raw = bytearray(409600)
    raw[:1024] = boot_image[:1024]
    raw[10:26] = b"\x05Start".ljust(16, b"\0")
    header = memoryview(raw)[2 * 512:3 * 512]
    struct.pack_into(">HIIHHHHHIIHIH", header, 0, 0xd2d7, 1, 0, 0, 2, 4, 2, 16, 1024, 1024, 16, 4, 14)
    header[36:43] = b"\x06OwnMFS"
    for at, (a, b) in ((0, (1, 1)),):                      # blocks 2 and 3 are one-block chains: end-of-file links
        header[64:67] = bytes((a >> 4, ((a & 15) << 4) | (b >> 8), b & 255))
    for lba, name, number, block, fork in ((4, b"Start", 2, 2, system), (5, b"Finder", 3, 3, finder)):
        if len(fork) > 1024:
            raise ValueError("authored fork exceeds one allocation block")
        at = lba * 512
        raw[at] = 0x80
        struct.pack_into(">IHIIHIIII", raw, at + 18, number, 0, 0, 0, block, len(fork), 1024, 0, 0)
        raw[at + 50] = len(name)
        raw[at + 51:at + 51 + len(name)] = name
        start = (16 + (block - 2) * 2) * 512
        raw[start:start + len(fork)] = fork
    return bytes(raw)


def layout_of(code1, icon=ICON):
    """The addresses and words the callers' transcript must show for the authored fork."""
    block = APP_ZONE + CELL                                   # the first application zone block: segment 1
    payload = block + 4
    icon_block = block + ((4 + len(code1) + 1) & ~1)
    a5 = TOP - ABOVE
    base = a5 - BELOW
    return dict(block=block, payload=payload, icon_block=icon_block, a5=a5, base=base, sp=base - 4, limit=base - STACK,
                rows=struct.pack(">HHIHHI", 1, 0x4ef9, payload + 4, 1, 0x4ef9, payload + 4 + SECOND_ROUTINE))


def multi_layout(code1, code2):
    """The addresses the second application must see: segment 1 first, the preload ICON behind it, then the block that
    _LoadSeg allocates for segment 2 (four bytes of header plus the payload, an even extent each)."""
    block = APP_ZONE + CELL
    icon = block + ((4 + len(code1) + 1) & ~1)
    block2 = icon + ((4 + len(ICON) + 1) & ~1)
    a5 = TOP - ABOVE2
    return dict(block=block, block2=block2, payload=block + 4, payload2=block2 + 4, a5=a5, sp=a5 - BELOW - 4,
                rows=struct.pack(">HHI", 1, 0x4ef9, block + 4 + 4 + 0))


def check_multi(machine, name, trace, rows, segment, code1, code2):
    """Compare the second application's transcript, the jump table and the loaded segment with what the contract
    determines. `trace` starts at 0x91f0; `rows` is the 32-byte jump table; `segment` the master pointer and first bytes."""
    want = multi_layout(code1, code2)
    word = lambda at, fmt: struct.unpack_from(fmt, trace, at - MTRACE)[0]
    problems = []

    def expect(label, got, wanted):
        if got != wanted:
            problems.append(f"{label}: {got:#x} != {wanted:#x}" if isinstance(got, int) else f"{label}: {got.hex()} != {wanted.hex()}")
    unloaded = lambda offset, number: struct.pack(">HHHH", offset, 0x3f3c, number, 0xa9f0)
    row0 = struct.pack(">HHI", 1, 0x4ef9, want["payload"] + 4)
    if name == "load-segment-absent":
        expect("guard", trace[0], 0x5a)
        expect("rows", rows, row0 + unloaded(0, 2) + unloaded(SEG2_ROUTINE, 2) + unloaded(0, 3))
        expect("nothing recorded after the call", bytes(trace[0x60:0x9c]), bytes(0x3c))
        expect("returned", trace[1], 0)
    else:
        loaded = lambda offset: struct.pack(">HHI", 2, 0x4ef9, want["payload2"] + 4 + offset)
        regs = b"".join(struct.pack(">I", 0xd0d0d0d0 + 0x01010101 * n) for n in range(8)) + \
            b"".join(struct.pack(">I", 0xa0a0a0a0 + 0x01010101 * n) for n in range(5)) + struct.pack(">I", 0xa6a6a6a6)
        sp0, ret = word(0x9290, ">I"), word(0x92a8, ">I")
        expect("guard", trace[0], 0xac)
        expect("returned", trace[1], 0)
        expect("registers in the callee", bytes(trace[0x10:0x48]), regs)
        expect("registers after the return", bytes(trace[0x60:0x98]), regs)
        expect("SP before the first call", sp0, want["sp"])
        expect("SP in the callee", word(0x9238, ">I"), sp0 - 4)
        expect("return address in the callee", word(0x923c, ">I"), ret)
        expect("SP after the return", word(0x9288, ">I"), sp0)
        expect("A5", word(0x92a4, ">I"), want["a5"])
        # The condition codes are not specified across the call (the ROM's trap gateway hands the service its own), so
        # only the system byte is compared.
        expect("SR system byte before the call", word(0x92a2, ">H") & 0xff00, 0x2700)
        expect("SR system byte in the callee", word(0x92a0, ">H") & 0xff00, 0x2700)
        expect("callee marker", word(0x9240, ">I"), 0x5ec0d002)
        expect("second callee marker", word(0x928c, ">I"), 0x5ec0d003)
        expect("rows", rows, row0 + loaded(0) + loaded(SEG2_ROUTINE) + unloaded(0, 3))
        expect("segment 2 master pointer", struct.unpack(">I", segment[:4])[0], want["payload2"])
        expect("segment 2 first bytes", bytes(segment[4:16]), code2[:12])
    if problems:
        raise ValueError(f"{machine}/{name}: " + "; ".join(problems))


def graf_expected(screen=TOP):
    """The 130 bytes of QuickDraw globals InitGraf must leave, lowest address first (randSeed, screenBits, arrow, dkGray,
    ltGray, gray, black, white, thePort), derived here from the published layout and densities and from the
    placeholder shapes of SPEC-0172 (the arrow is the data image below, its mask that image dilated by one pixel)."""
    data = [0x8000, 0xc000, 0xe000, 0xf000, 0xf800, 0xfc00, 0xfe00, 0xfc00, 0xd800, 0x8c00, 0x0c00, 0x0600, 0x0600, 0, 0, 0]
    pixel = lambda r, c: 0 <= r < 16 and 0 <= c < 16 and (data[r] >> (15 - c)) & 1
    mask = [sum(1 << (15 - c) for c in range(16) if any(pixel(r + a, c + b) for a in (-1, 0, 1) for b in (-1, 0, 1)))
            for r in range(16)]
    return (struct.pack(">I", 1) + struct.pack(">IHHHHH", screen, 64, 0, 0, 342, 512) +
            struct.pack(">16H16H2H", *data, *mask, 0, 0) + bytes([0xee, 0xbb] * 4) + bytes([0x11, 0x44] * 4) +
            bytes([0xaa, 0x55] * 4) + bytes([0xff] * 8) + bytes(8) + bytes(4))


def check_graf(machine, name, trace, qd, cell, font, code1):
    """Compare the third application's transcript, the QuickDraw globals, the pointer at A5 and the system font block."""
    want = multi_layout(code1, None)
    word = lambda at, fmt: struct.unpack_from(fmt, trace, at - MTRACE)[0]
    ptr, problems = want["a5"] - 4, []

    def expect(label, got, wanted):
        if got != wanted:
            problems.append(f"{label}: {got:#x} != {wanted:#x}" if isinstance(got, int) else f"{label}: {got.hex()} != {wanted.hex()}")
    called = name != "init-graf-bad"
    expect("QuickDraw globals", bytes(qd), graf_expected() if called else bytes(130))
    expect("pointer at A5", bytes(cell), struct.pack(">I", ptr) if called else bytes(4))
    expect("guard", trace[0], 0xac if name == "init-graf" else 0x5a)
    expect("returned", trace[1], 0)
    regs = b"".join(struct.pack(">I", 0xd0d0d0d0 + 0x01010101 * n) for n in range(8)) + \
        b"".join(struct.pack(">I", 0xa0a0a0a0 + 0x01010101 * n) for n in range(5)) + struct.pack(">I", 0xa6a6a6a6)
    if name == "init-graf":
        expect("registers after both calls", bytes(trace[0x60:0x98]), regs)
        expect("SP after both calls", word(0x9288, ">I"), word(0x9290, ">I"))
        expect("SP before", word(0x9290, ">I"), want["sp"])
        expect("A5", word(0x92a4, ">I"), want["a5"])
        expect("SR system byte", word(0x92a2, ">H") & 0xff00, 0x2700)
        expect("font handle", word(0x9294, ">I"), want["block2"])
        expect("font master pointer", struct.unpack(">I", font[:4])[0], want["payload2"])
        expect("font payload", bytes(font[4:28]), FONT)
    else:
        expect("nothing recorded after the refusal", bytes(trace[0x60:0x98]), bytes(0x38))
        expect("no font handle", word(0x9294, ">I"), 0)
    if problems:
        raise ValueError(f"{machine}/{name}: " + "; ".join(problems))


WM_LOW, WM_LOW_BYTES, WM_BAR = 0x9d6, 154, 0xbaa     # the Window Manager's globals the third copy covers, and MBarHeight
WM_PORT_BYTES, WM_HANDLE_BYTES, SCREEN_BYTES = 108, 14, 342 * 64


def wm_black(x, y):
    """One pixel of SPEC-0174's placeholder desktop, worked out from its description with integer geometry: a corner
    block of 8 x 8 is black outside the circle of radius 8 around its inner corner (centre (8, 8) or (504, 8) or
    (8, 334) or (504, 334)); the menu bar is white with a black bottom line (row 19); below it the 50 percent pattern."""
    cx, cy = (8 if x < 256 else 504), (8 if y < 171 else 334)
    if (x < 8 or x >= 504) and (y < 8 or y >= 334):
        if (2 * x + 1 - 2 * cx) ** 2 + (2 * y + 1 - 2 * cy) ** 2 > 4 * 8 * 8:
            return 1
    if y < 19:
        return 0
    return 1 if y == 19 else int((x + y) % 2 == 0)


def wm_screen():
    return bytes(sum(wm_black(xb * 8 + bit, y) << (7 - bit) for bit in range(8)) for y in range(342) for xb in range(64))


def wm_expected(port, screen=TOP):
    """What InitWindows must leave from the published records: the 108-byte port, then the three regions' 14-byte handle
    blocks (a master pointer, then the size word and the bounding rectangle), at `port`, `port + 108`, `+ 122`, `+ 136`."""
    vis, clip, gray = port + 108, port + 122, port + 136
    record = bytearray(108)
    struct.pack_into(">IH4h", record, 2, screen, 64, 0, 0, 342, 512)             # portBits
    struct.pack_into(">4h", record, 16, 0, 0, 342, 512)                           # portRect
    struct.pack_into(">II", record, 24, vis, clip)                                # visRgn, clipRgn
    record[40:48] = bytes([0xff] * 8)                                             # fillPat (bkPat at 32 stays white)
    struct.pack_into(">2h", record, 52, 1, 1)                                     # pnSize
    struct.pack_into(">h", record, 56, 8)                                         # pnMode patCopy
    record[58:66] = bytes([0xff] * 8)                                             # pnPat
    struct.pack_into(">h", record, 72, 1)                                         # txMode srcOr
    struct.pack_into(">II", record, 80, 33, 30)                                   # fgColor black, bkColor white
    handle = lambda at, r: struct.pack(">IH4h", at + 4, 10, *r)
    return (bytes(record) + handle(vis, (0, 0, 342, 512)) + handle(clip, (-32768, -32768, 32767, 32767)) +
            handle(gray, (20, 0, 342, 512)))


def screen_inspect(first, last):
    """--inspect options for screen rows [first, last): BootHush reads at most 4096 bytes a range, so 64 rows at a time."""
    out = []
    for row in range(first, last, 64):
        out += ["--inspect", f"{TOP + row * 64}:{(min(last, row + 64) - row) * 64}"]
    return out


# What each Mac run of the fourth application inspects after the trace: the whole 21,888-byte screen does not fit one
# BootHush read (16 KiB), so the successful application runs twice and the second run reads the lower rows.
WM_INSPECT = {
    "init-windows": ["--inspect", "0x9300:150", "--inspect", "0x9400:162", "--inspect", "0x9500:162", "--inspect", "0x9600:56",
                     "--inspect", f"{TOP + SCREEN_BYTES}:64", *screen_inspect(0, 128)],
    "init-windows-lower": screen_inspect(128, 342),
    "init-windows-nograf": ["--inspect", "0x9de:4", "--inspect", "0x9ee:4", "--inspect", "0xa3c:8", "--inspect", f"{WM_BAR:#x}:2",
                            *screen_inspect(0, 128), *screen_inspect(278, 342)],
    "init-windows-twice": ["--inspect", "0x9de:4", "--inspect", "0x9ee:4", *screen_inspect(0, 128)],
    "init-windows-a5": ["--inspect", "0x9de:4", "--inspect", "0x9ee:4", "--inspect", f"{TOP + 0x400}:64"]}


def check_windows(machine, name, trace, ranges, code1):
    want = multi_layout(code1, None)
    word = lambda at, fmt: struct.unpack_from(fmt, trace, at - MTRACE)[0]
    problems, whole = [], wm_screen()

    def expect(label, got, wanted):
        if got != wanted:
            problems.append(f"{label}: {got:#x} != {wanted:#x}" if isinstance(got, int) else f"{label}: {got.hex()} != {wanted.hex()}")
    zero = lambda data: not any(data)
    if name == "init-windows":
        copies, before, after, regs_after, past = ranges[1:6]
        port = word(0x92a8, ">I")
        expect("guard", trace[0], 0xac)
        expect("returned", trace[1], 0)
        regs = b"".join(struct.pack(">I", 0xd0d0d0d0 + 0x01010101 * n) for n in range(8)) + \
            b"".join(struct.pack(">I", 0xa0a0a0a0 + 0x01010101 * n) for n in range(5)) + struct.pack(">I", 0xa6a6a6a6)
        expect("registers before", bytes(trace[0x60:0x98]), regs)
        expect("registers after", bytes(regs_after), regs)
        expect("SP after all calls", word(0x9288, ">I"), word(0x9290, ">I"))
        expect("SP before", word(0x9290, ">I"), want["sp"])
        expect("A5", word(0x92a4, ">I"), want["a5"])
        expect("SR system byte", word(0x92a2, ">H") & 0xff00, 0x2700)
        if port & 1 or not SYS_ZONE <= port <= SYS_LIMIT - 150:
            problems.append(f"WMgrPort {port:#x} is not in the system zone")
        expect("port, regions and GrayRgn", bytes(copies), wm_expected(port))
        expect("next system block", word(0x92ac, ">I"), port + 150)
        patched = bytearray(before[:WM_LOW_BYTES])
        struct.pack_into(">I", patched, 0x9de - WM_LOW, port)
        struct.pack_into(">I", patched, 0x9ee - WM_LOW, port + 136)
        patched[0x9d6 - WM_LOW:0x9da - WM_LOW] = bytes(4)
        patched[0xa3c - WM_LOW:0xa44 - WM_LOW] = bytes([0xaa, 0x55] * 4)
        patched[0xa6c - WM_LOW:0xa70 - WM_LOW] = bytes(4)
        expect("Window Manager globals (everything else unchanged)", bytes(after[:WM_LOW_BYTES]), bytes(patched))
        expect("MBarHeight", struct.unpack(">H", after[0xa0:0xa2])[0], 20)
        expect("screen rows 0-127", b"".join(map(bytes, ranges[6:8])), whole[:128 * 64])
        if not zero(past):
            problems.append("bytes past the screen changed")
    elif name == "init-windows-lower":
        expect("guard", trace[0], 0xac)
        expect("screen rows 128-341", b"".join(map(bytes, ranges[1:5])), whole[128 * 64:])
    else:
        expect("guard (the stop came before the end)", trace[0], 0x5a)
        if name == "init-windows-a5":
            for label, data in (("WMgrPort", ranges[1]), ("GrayRgn", ranges[2]), ("the screen", ranges[3])):
                if not zero(data):
                    problems.append(f"{label} changed by a refused call")
        elif name == "init-windows-nograf":
            for label, data in (("WMgrPort", ranges[1]), ("GrayRgn", ranges[2]), ("DeskPattern", ranges[3]), ("MBarHeight", ranges[4]),
                                ("screen rows 0-127", b"".join(map(bytes, ranges[5:7]))), ("screen rows 278-341", ranges[7])):
                if not zero(data):
                    problems.append(f"{label} changed by a refused call")
        else:
            port = struct.unpack(">I", bytes(ranges[1]))[0]
            expect("GrayRgn after the refused second call", struct.unpack(">I", bytes(ranges[2]))[0], port + 136)
            if port & 1 or not SYS_ZONE <= port <= SYS_LIMIT - 150:
                problems.append(f"WMgrPort {port:#x} is not in the system zone")
            expect("screen rows 0-127 after the refused second call", b"".join(map(bytes, ranges[3:5])), whole[:128 * 64])
    if problems:
        raise ValueError(f"{machine}/{name}: " + "; ".join(problems))


def zone_record(limit, more):
    """The 54-byte zone record the published layout describes (SPEC-0176): bkLim at 0, moreMast at 20, the rest zero."""
    return limit.to_bytes(4, "big") + bytes(16) + more.to_bytes(2, "big") + bytes(32)


def check_masters(machine, name, trace, rows, code1):
    """MoreMasters (SPEC-0175, SPEC-0176): the application's own transcript against the published behaviour: another block
    of master pointers (four bytes each) per call in the current zone, as many as the zone record's moreMast says (64 in the
    application zone, 32 in the system zone, 272 after the program sets it), the result in D0, MemErr set, and nothing else
    changed. `rows` is the 256 bytes at $9700, which include the two zone records the program copied before anything ran."""
    want = multi_layout(code1, None)
    word = lambda at, fmt: struct.unpack_from(fmt, trace, at - MTRACE)[0]
    row = lambda at, fmt: struct.unpack_from(fmt, rows, at - 0x9700)[0]
    problems, full = [], name.endswith("full")
    count, system, bad = name.endswith("count"), name.endswith("sys"), name.endswith("bad")

    def expect(label, got, wanted):
        if got != wanted:
            problems.append(f"{label}: {got:#x} != {wanted:#x}" if isinstance(got, int) else f"{label}: {got.hex()} != {wanted.hex()}")
    if bad:
        expect("guard (a call with TheZone naming no zone is refused)", trace[0], 0x5a)
        if problems:
            raise ValueError(f"{machine}/{name}: " + "; ".join(problems))
        return
    expect("guard", trace[0], 0xac)
    expect("application zone record", bytes(rows[0x80:0x80 + 54]), zone_record(0x1a700, 64))
    expect("system zone record", bytes(rows[0xc0:0xc0 + 54]), zone_record(SYS_LIMIT, 32))
    first, after = row(0x9718, ">I"), row(0x971c, ">I")
    if full:
        room = row(0x9714, ">I")                    # what CompactMem said the zone could still give
        if room & 1 or room < 400:
            problems.append(f"room {room:#x}")
        expect("the second block starts where the first ends, past a failed call", after, first + room - 100)
        expect("D0 (memFullErr, -108)", row(0x9720, ">I"), 0xffffff94)
        expect("MemErr", row(0x9702, ">H"), 0xff94)
        expect("flags (X kept, N set)", row(0x9700, ">H"), 0x2718)
    else:
        block = 4 * (0x110 if count else 32 if system else 64)
        if system and not SYS_ZONE + 0x80 <= first < SYS_LIMIT:
            problems.append(f"the system zone's first block {first:#x}")
        expect(f"two calls took two blocks of {block // 4} master pointers", after, first + 16 + 2 * block)
        expect("D0 (noErr)", row(0x9720, ">I"), 0)
        expect("MemErr", row(0x9702, ">H"), 0)
        expect("flags (X kept, Z set)", row(0x9700, ">H"), 0x2714)
    regs = b"".join(struct.pack(">I", 0xd0d0d0d0 + 0x01010101 * n) for n in range(1, 8)) + \
        b"".join(struct.pack(">I", 0xa0a0a0a0 + 0x01010101 * n) for n in range(5)) + struct.pack(">I", 0xa6a6a6a6)
    expect("every register but D0", bytes(rows[0x24:0x24 + 0x34]), regs)
    expect("SP after", word(0x9288, ">I"), word(0x9290, ">I"))
    expect("SP before", word(0x9290, ">I"), want["sp"])
    expect("A5", word(0x92a4, ">I"), want["a5"])
    if problems:
        raise ValueError(f"{machine}/{name}: " + "; ".join(problems))


def check_scrap(machine, name, trace, rows, code1):
    """InfoScrap and ZeroScrap (SPEC-0178) against the published Scrap Manager: the record at $960 starts uninitialized
    (ScrapState negative); the first call creates an empty scrap in memory (a zero-size system-zone handle, state positive,
    ScrapCount changed); ZeroScrap empties a scrap in memory and changes ScrapCount; InfoScrap returns the record's address and
    changes nothing; a scrap on disk, or no room for the handle, is refused. `rows` is the 256 bytes at $9700."""
    want = multi_layout(code1, None)
    word = lambda at, fmt: struct.unpack_from(fmt, trace, at - MTRACE)[0]
    row = lambda at, fmt: struct.unpack_from(fmt, rows, at - 0x9700)[0]
    problems = []

    def expect(label, got, wanted):
        if got != wanted:
            problems.append(f"{label}: {got:#x} != {wanted:#x}" if isinstance(got, int) else f"{label}: {got.hex()} != {wanted.hex()}")
    if "disk" in name or "full" in name:
        expect("guard (a scrap on disk, or no room for its handle, is refused)", trace[0], 0x5a)
        if problems:
            raise ValueError(f"{machine}/{name}: " + "; ".join(problems))
        return
    expect("guard", trace[0], 0xac)
    first, after = row(0x9714, ">I"), row(0x9718, ">I")
    handle = first + 2
    record = lambda count, size=0, state=1, held=handle: struct.pack(">IIHHI", size, held, count, state, 0)
    expect("record before (uninitialized)", bytes(rows[0x80:0x90]), struct.pack(">IIHHI", 0, 0, 0, 0xffff, 0))
    expect("record after the first call", bytes(rows[0x90:0xa0]), record(1))
    expect("record after ZeroScrap emptied it", bytes(rows[0xa0:0xb0]), record(2))
    expect("record after InfoScrap", bytes(rows[0xb0:0xc0]), record(2))
    expect("record after the last ZeroScrap", bytes(rows[0xc0:0xd0]), record(3))
    expect("the first call's result", row(0x9704, ">I"), 0 if name.endswith("zero-first") else 0x960)
    expect("ZeroScrap result (noErr)", row(0x9708, ">I"), 0)
    expect("InfoScrap result (the record's address)", row(0x970c, ">I"), 0x960)
    expect("last ZeroScrap result (noErr)", row(0x9710, ">I"), 0)
    expect("the scrap handle's master pointer", row(0x971c, ">I"), handle + 4)
    expect("the scrap cost one six-byte handle", after, first + 2 + 6)
    expect("MemErr", row(0x9702, ">H"), 0)
    expect("flags (X kept)", row(0x9700, ">H"), 0x2710)
    regs = b"".join(struct.pack(">I", 0xd0d0d0d0 + 0x01010101 * n) for n in range(8)) + \
        b"".join(struct.pack(">I", 0xa0a0a0a0 + 0x01010101 * n) for n in range(5)) + struct.pack(">I", 0xa6a6a6a6)
    expect("every register", bytes(rows[0x20:0x20 + 0x38]), regs)
    expect("SP after (the result slot is still on the stack)", word(0x9288, ">I"), word(0x9290, ">I") - 4)
    expect("SP before", word(0x9290, ">I"), want["sp"])
    expect("A5", word(0x92a4, ">I"), want["a5"])
    if problems:
        raise ValueError(f"{machine}/{name}: " + "; ".join(problems))


def check_limit(machine, name, trace, rows, code1):
    """_SetApplLimit (SPEC-0180) against the published Memory Manager: the call returns noErr in D0 and clears MemErr, the
    limit becomes the request, a request above CurStackBase - 8 KB is lowered to it (TN1070), the lowered limit bounds the
    application zone and the raised one frees it again, and every register but D0 and the caller's X flag are unchanged. An
    odd limit, or one below the allocator's cursor, is refused. `rows` is the 256 bytes at $9700."""
    want = multi_layout(code1, None)
    word = lambda at, fmt: struct.unpack_from(fmt, trace, at - MTRACE)[0]
    row = lambda at, fmt: struct.unpack_from(fmt, rows, at - 0x9700)[0]
    problems = []

    def expect(label, got, wanted):
        if got != wanted:
            problems.append(f"{label}: {got:#x} != {wanted:#x}" if isinstance(got, int) else f"{label}: {got.hex()} != {wanted.hex()}")
    if name.endswith(("odd", "low")):
        expect("guard (an odd limit, or one below the cursor, is refused)", trace[0], 0x5a)
        if problems:
            raise ValueError(f"{machine}/{name}: " + "; ".join(problems))
        return
    expect("guard", trace[0], 0xac)
    base = want["a5"] - BELOW
    old = base - STACK
    cursor_at, asked = want["block2"], old - 0x1000
    expect("CurStackBase", row(0x9710, ">I"), base)
    expect("ApplLimit before", row(0x9714, ">I"), old)
    expect("the allocator's cursor", row(0x9718, ">I"), cursor_at)
    expect("the limit asked for", row(0x971c, ">I"), asked)
    expect("flags (X kept, Z set by D0)", row(0x9700, ">H"), 0x2714)
    expect("MemErr", row(0x9702, ">H"), 0)
    expect("ApplLimit after", row(0x9704, ">I"), asked)
    regs = struct.pack(">I", 0) + b"".join(struct.pack(">I", 0xd0d0d0d0 + 0x01010101 * n) for n in range(1, 8)) + \
        struct.pack(">I", asked) + b"".join(struct.pack(">I", 0xa0a0a0a0 + 0x01010101 * n) for n in range(1, 5)) + struct.pack(">I", 0xa6a6a6a6)
    expect("registers (D0 is noErr, A0 the request)", bytes(rows[0x20:0x20 + 0x38]), regs)
    size = old - cursor_at - 2
    expect("the size that exactly filled the old limit", row(0x9758, ">I"), size)
    expect("NewPtr under the lowered limit: NIL", row(0x9708, ">I"), 0)
    expect("NewPtr under the lowered limit: MemErr (memFullErr)", row(0x975c, ">H"), 0xff94)
    expect("ApplLimit after the high request (clamped to CurStackBase - 8 KB)", row(0x970c, ">I"), old)
    expect("NewPtr under the raised limit: the cursor", row(0x9760, ">I"), cursor_at + 2)
    expect("NewPtr under the raised limit: MemErr", row(0x9764, ">H"), 0)
    expect("SP after", word(0x9288, ">I"), word(0x9290, ">I"))
    expect("SP before", word(0x9290, ">I"), want["sp"])
    expect("A5", word(0x92a4, ">I"), want["a5"])
    if problems:
        raise ValueError(f"{machine}/{name}: " + "; ".join(problems))


def check_port(machine, name, trace, rows, code1):
    """The port, region, text-setter and window-port services (SPEC-0189 to SPEC-0192) against the published QuickDraw and
    Window Manager chapters: OpenPort allocates visRgn and clipRgn (a master pointer and a ten-byte region each) from the
    current zone, initializes the record as InitPort's table says and makes it the current port; GetPort returns it; NewRgn
    returns the empty region (size ten, bounding rectangle zero); RectRgn and SetRectRgn make a region the rectangle, or the
    empty region when it is empty; the Text calls set txFont, txFace, txMode and txSize of the current port; GetWMgrPort
    returns WMgrPort; every register but the documented result and the caller's X flag is kept. `rows` is the 512 bytes at $9700."""
    want = multi_layout(code1, None)
    word = lambda at, fmt: struct.unpack_from(fmt, trace, at - MTRACE)[0]
    row = lambda at, fmt: struct.unpack_from(fmt, rows, at - 0x9700)[0]
    problems = []

    def expect(label, got, wanted):
        if got != wanted:
            problems.append(f"{label}: {got:#x} != {wanted:#x}" if isinstance(got, int) else f"{label}: {got.hex()} != {wanted.hex()}")
    if name != "port-services":
        expect("guard (the call is refused)", trace[0], 0x5a)
        if problems:
            raise ValueError(f"{machine}/{name}: " + "; ".join(problems))
        return
    expect("guard", trace[0], 0xac)
    cursor_at = want["block2"]
    vis, clip, rgn = cursor_at + 2, cursor_at + 16, cursor_at + 30
    expect("the allocator's cursor before OpenPort", row(0x971c, ">I"), cursor_at)
    expect("thePort after InitGraf", row(0x9704, ">I"), 0)
    expect("flags (X kept)", row(0x9700, ">H"), 0x2710)
    regs = b"".join(struct.pack(">I", 0xd0d0d0d0 + 0x01010101 * n) for n in range(8)) + \
        b"".join(struct.pack(">I", 0xa0a0a0a0 + 0x01010101 * n) for n in range(5)) + struct.pack(">I", 0xa6a6a6a6)
    expect("registers after OpenPort", bytes(rows[0x20:0x20 + 0x38]), regs)
    expect("thePort after OpenPort", row(0x9708, ">I"), 0x9c00)
    expect("GetPort after OpenPort", row(0x970c, ">I"), 0x9c00)
    port = bytearray(108)
    struct.pack_into(">IH4h", port, 2, TOP, 64, 0, 0, 342, 512)                  # portBits
    struct.pack_into(">4h", port, 16, 0, 0, 342, 512)                            # portRect
    struct.pack_into(">II", port, 24, vis, clip)                                 # visRgn, clipRgn
    port[40:48] = bytes([0xff] * 8)                                              # fillPat (bkPat at 32 stays white)
    struct.pack_into(">2h", port, 52, 1, 1)                                      # pnSize
    struct.pack_into(">h", port, 56, 8)                                          # pnMode patCopy
    port[58:66] = bytes([0xff] * 8)                                              # pnPat
    struct.pack_into(">h", port, 72, 1)                                          # txMode srcOr
    struct.pack_into(">II", port, 80, 33, 30)                                    # fgColor black, bkColor white
    expect("the port record", bytes(rows[0x60:0x60 + 108]), bytes(port))
    handle = lambda at, r: struct.pack(">IH4h", at + 4, 10, *r)
    expect("visRgn's block", bytes(rows[0xcc:0xcc + 14]), handle(vis, (0, 0, 342, 512)))
    expect("clipRgn's block", bytes(rows[0xda:0xda + 14]), handle(clip, (-32768, -32768, 32767, 32767)))
    expect("NewRgn's handle (the block after the two regions)", row(0x9758, ">I"), rgn)
    expect("NewRgn's block (the empty region)", bytes(rows[0xe8:0xe8 + 14]), handle(rgn, (0, 0, 0, 0)))
    region = lambda r: struct.pack(">H4h", 10, *r)
    expect("RectRgn (top 10, left 20, bottom 30, right 40)", bytes(rows[0x100:0x10a]), region((10, 20, 30, 40)))
    expect("SetRectRgn (left 100, top 50, right 300, bottom 200)", bytes(rows[0x10a:0x114]), region((50, 100, 200, 300)))
    expect("SetRectRgn of an empty rectangle", bytes(rows[0x114:0x11e]), region((0, 0, 0, 0)))
    expect("flags after the text calls (X kept)", row(0x9858, ">H"), 0x2710)
    expect("registers after the text calls", bytes(rows[0x120:0x120 + 0x38]), regs)
    struct.pack_into(">h", port, 68, 3)                                          # txFont
    port[70] = 3                                                                 # txFace: bold and italic
    struct.pack_into(">hh", port, 72, 2, 12)                                     # txMode, txSize
    expect("the port record after the Text calls", bytes(rows[0x160:0x160 + 108]), bytes(port))
    wmgr = row(0x9714, ">I")
    if wmgr & 1 or not SYS_ZONE + 0x80 <= wmgr < SYS_LIMIT:
        problems.append(f"WMgrPort is not in the system zone: {wmgr:#x}")
    expect("GetWMgrPort", row(0x9718, ">I"), wmgr)
    expect("GetPort after SetPort(WMgrPort)", row(0x9710, ">I"), wmgr)
    expect("SP after (every argument and result popped)", word(0x9288, ">I"), word(0x9290, ">I"))
    expect("SP before", word(0x9290, ">I"), want["sp"])
    expect("A5", word(0x92a4, ">I"), want["a5"])
    if problems:
        raise ValueError(f"{machine}/{name}: " + "; ".join(problems))


def check_cursor(machine, name, trace, rows, code1):
    """_GetCursor (SPEC-0185): the Toolbox Utilities reference describes it as a handle to the CURS resource of the given ID,
    read into memory if necessary, and NIL when it cannot be read; the profile serves it as GetResource of type CURS, so the
    same chain applies (the application's map first, then the System file's; a sysHeap resource loads into the system zone;
    a second call returns the same handle; an absent ID returns NIL and ResErr resNotFound, -192). `rows` holds five 32-byte
    rows at $9900: handle, ResErr, master pointer and the first twelve payload bytes."""
    want = multi_layout(code1, None)
    word = lambda at, fmt: struct.unpack_from(fmt, trace, at - MTRACE)[0]
    row = lambda n, at, fmt: struct.unpack_from(fmt, rows, 32 * n + at)[0]
    problems = []

    def expect(label, got, wanted):
        if got != wanted:
            problems.append(f"{label}: {got:#x} != {wanted:#x}" if isinstance(got, int) else f"{label}: {got.hex()} != {wanted.hex()}")
    expect("guard", trace[0], 0xac)
    extent = lambda payload: (4 + len(payload) + 1) & ~1
    first = want["block2"]
    expect("CURS 4 (application only): handle, the first block after the preload", row(0, 0, ">I"), first)
    expect("CURS 5 (System file only): handle, in the application zone behind it", row(1, 0, ">I"), first + extent(CURA))
    expect("CURS 4 again: the same handle", row(2, 0, ">I"), first)
    sysh = row(3, 0, ">I")
    if sysh & 1 or not SYS_ZONE + 0x80 <= sysh < SYS_LIMIT:
        problems.append(f"CURS 6 (sysHeap) is not in the system zone: {sysh:#x}")
    for n, payload in ((0, CURA), (1, CURS_SYS), (2, CURA), (3, CURH)):
        expect(f"row {n} payload", bytes(rows[32 * n + 12:32 * n + 24]), payload[:12])
        expect(f"row {n} ResErr", row(n, 4, ">H"), 0)
        expect(f"row {n} master pointer", row(n, 8, ">I"), row(n, 0, ">I") + 4)
    expect("CURS 9: NIL", row(4, 0, ">I"), 0)
    expect("CURS 9: ResErr (resNotFound)", row(4, 4, ">H"), 0xff40)
    expect("SP after (every result popped)", word(0x9288, ">I"), word(0x9290, ">I"))
    expect("SP before", word(0x9290, ">I"), want["sp"])
    expect("A5", word(0x92a4, ">I"), want["a5"])
    if problems:
        raise ValueError(f"{machine}/{name}: " + "; ".join(problems))


def check_chain(machine, name, trace, rows, code1):
    """_GetResource over the application's map and the System map (SPEC-0177) against the Resource Manager's published
    search order: the application's resources first, then the System file's; a resource with the sysHeap attribute loads
    into the system zone, every other one into the current zone (the application's); a second call for a resident
    resource returns the same handle; an absent one returns NIL and ResErr resNotFound (-192). `rows` holds the seven
    32-byte rows at $9900: handle, ResErr, master pointer and the first twelve payload bytes."""
    want = multi_layout(code1, None)
    word = lambda at, fmt: struct.unpack_from(fmt, trace, at - MTRACE)[0]
    row = lambda n, at, fmt: struct.unpack_from(fmt, rows, 32 * n + at)[0]
    problems = []

    def expect(label, got, wanted):
        if got != wanted:
            problems.append(f"{label}: {got:#x} != {wanted:#x}" if isinstance(got, int) else f"{label}: {got.hex()} != {wanted.hex()}")
    expect("guard", trace[0], 0xac)
    extent = lambda payload: (4 + len(payload) + 1) & ~1
    chap = want["block2"]                       # the first block after segment 1 and the preload ICON
    expect("CHAP 7 (application only): handle, in the application zone after the preload", row(0, 0, ">I"), chap)
    expect("FONT 12 (both files, the application's wins): handle", row(1, 0, ">I"), chap + extent(CHAP))
    for n, payload in ((0, CHAP), (1, APPFONT[:12]), (3, CHAS), (6, ICON)):
        expect(f"row {n} payload", bytes(rows[32 * n + 12:32 * n + 12 + min(12, len(payload))]), payload[:12])
    expect("row 2 payload (SYSR 3, System file only)", bytes(rows[64 + 12:64 + 24]), SYSR)
    sysr, chas = row(2, 0, ">I"), row(3, 0, ">I")
    if not SYS_ZONE + 0x80 <= sysr < SYS_LIMIT:
        problems.append(f"SYSR 3 (sysHeap) is not in the system zone: {sysr:#x}")
    expect("CHAS 9 (sysHeap, application's map): the next system-zone block", chas, sysr + extent(SYSR))
    expect("CHAP 7 again: the same handle", row(4, 0, ">I"), chap)
    expect("NONE 1: NIL", row(5, 0, ">I"), 0)
    expect("NONE 1: ResErr (resNotFound)", row(5, 4, ">H"), 0xff40)
    expect("ICON 128: the resident preload", row(6, 0, ">I"), want["block2"] - ((4 + len(ICON) + 1) & ~1))
    for n in (0, 1, 2, 3, 4, 6):
        expect(f"row {n} ResErr", row(n, 4, ">H"), 0)
        if n != 4:
            expect(f"row {n} master pointer", row(n, 8, ">I"), row(n, 0, ">I") + 4)
    expect("row 4 master pointer", row(4, 8, ">I"), chap + 4)
    expect("SP after (every result popped)", word(0x9288, ">I"), word(0x9290, ">I"))
    expect("SP before", word(0x9290, ">I"), want["sp"])
    expect("A5", word(0x92a4, ">I"), want["a5"])
    if problems:
        raise ValueError(f"{machine}/{name}: " + "; ".join(problems))


def check_launch(machine, trace, code1):
    """Compare the application's transcript with what the authored volume and the contract determine."""
    want = layout_of(code1)
    word = lambda at, fmt: struct.unpack_from(fmt, trace, at - TRACE)[0]
    problems = []

    def expect(label, got, wanted):
        if got != wanted:
            problems.append(f"{label}: {got:#x} != {wanted:#x}" if isinstance(got, int) else f"{label}: {got.hex()} != {wanted.hex()}")
    expect("registers", bytes(trace[:56]), bytes(56))
    expect("A5", word(0x9140, ">I"), want["a5"])
    expect("SP", word(0x9144, ">I"), want["sp"])
    expect("SR", word(0x9148, ">H"), 0x2700)
    expect("ApplLimit", word(0x914a, ">I"), want["limit"])
    expect("CurApRefNum", word(0x914e, ">H"), REFERENCE)
    expect("CurrentA5", word(0x9150, ">I"), want["a5"])
    expect("CurStackBase", word(0x9154, ">I"), want["base"])
    expect("CurJTOffset", word(0x9158, ">H"), 32)
    top, system = word(0x915a, ">I"), word(0x9160, ">I")
    expect("CurMap", word(0x915e, ">H"), REFERENCE)
    if top & 1 or not SYS_ZONE <= top < SYS_LIMIT or system & 1 or not SYS_ZONE <= system < top:
        problems.append(f"map handles {top:#x} {system:#x}")
    expect("map pointer", word(0x9164, ">I"), top + 4)
    expect("next map", word(0x9168, ">I"), system)
    expect("map reference", word(0x916c, ">H"), REFERENCE)
    expect("ResErr", word(0x9170, ">H"), 0)
    expect("CODE 1 handle", word(0x9174, ">I"), want["block"])
    expect("CODE 1 master pointer", word(0x9178, ">I"), want["payload"])
    expect("ICON handle", word(0x917c, ">I"), want["icon_block"])
    expect("ICON bytes", bytes(trace[0x80:0x88]), ICON)
    expect("CODE 1 first bytes", bytes(trace[0x88:0x90]), code1[:8])
    expect("jump table rows", bytes(trace[0x90:0xa0]), want["rows"])
    expect("call through row 1", word(0x91a0, ">I"), 0x5eed5eed)
    expect("FlushEvents D0", word(0x91a4, ">I"), 0x12340000)
    expect("name", bytes(trace[0xb0:0xd0]), b"\x06Finder".ljust(32, b"\0"))
    expect("guard", trace[0xf0], 0xac)
    expect("launch returned", trace[0xf1], 0)
    if problems:
        raise ValueError(f"{machine}: " + "; ".join(problems))


def check_font(name, ranges, code1):
    trace, transcript, port, error, result = ranges
    sp, normal, missing, outside, after = struct.unpack_from(">I3HI", transcript)
    if sp != multi_layout(code1, None)["sp"] or trace[1] or port != transcript[32:140]:
        raise ValueError(f"{name}: missing pre-call snapshot, changed GrafPort or bad stack")
    font, face, size, extra = struct.unpack_from(">HB3xHI", port, 68)
    expected = (1 if name == "width-application" else 3, int(name == "width-face"),
                {"width-default": 0, "width-absent": 13}.get(name, 12), 65536 if name == "width-extra" else 0)
    if (font, face, size, extra) != expected:
        raise ValueError(f"{name}: wrong input port")
    if CASES[name][1]:
        widths = (6, 9, 9) if name == "width-override" else (4, 7, 7)
        if trace[0] != 0xac or after != sp or (normal, missing, outside) != widths or error != bytes(2):
            raise ValueError(f"{name}: wrong widths, stack, guard or ResErr")
    elif trace[0] != 0x5a or result != bytes.fromhex("6bb6") or error != bytes.fromhex("7d13") or any(transcript[4:14]):
        raise ValueError(f"{name}: refusal changed result, ResErr or transcript")


def check_te_new(name, ranges, code1):
    trace, transcript, port, error, slot, rects, *extra = ranges
    sp, after, handle, rec, text_data = struct.unpack_from(">5I", transcript)
    layout = multi_layout(code1, None)
    if (sp != layout["sp"] or trace[1] or port != transcript[32:140] or
            rects != struct.pack(">8h", -4, 5, 64, 128, 8, 10, 32, 112)):
        raise ValueError(f"{name}: invalid frame, port or input rectangles")
    if not CASES[name][1]:
        if trace[0] != 0x5a or slot != bytes.fromhex("6bb60ee0") or error != bytes.fromhex("7d13") or any(transcript[4:20]):
            raise ValueError(f"{name}: refusal changed result, ResErr or transcript")
        if name == "te-full":
            first, width = struct.unpack_from(">IH", transcript, 20)
            at = first - layout["block2"]
            if width != 4 or at < 0 or extra[0][at:at+4] != bytes.fromhex("51e17a11"):
                raise ValueError("partial TENew allocation overwrote the first master pointer")
        return
    if (trace[0] != 0xac or after != sp or error != bytes(2) or handle & 1 or
            not layout["block2"] <= handle < sp - STACK - 107 or rec != handle + 4 or text_data != rec + 102):
        raise ValueError(f"{name}: bad result handle, text block, stack, guard or ResErr")
    want = bytearray(98)
    want[:16] = rects[:8] * 2 if name == "te-shared" else rects
    struct.pack_into(">HH", want, 24, 5, 1)
    struct.pack_into(">I", want, 62, rec + 98)
    struct.pack_into(">HBBHHI", want, 74, 3, 0, 0, 2, 12, 0x9c00)
    if transcript[144:242] != want:
        raise ValueError(f"{name}: wrong empty edit record")


def check_menus(name, ranges, code1):
    trace, log, cell, blocks, screen = ranges
    sp, first, zone, port, after, current, now, following = struct.unpack_from(">8I", log)
    layout = multi_layout(code1, None)
    offset = first - layout["block2"]
    if (sp != layout["sp"] or zone != APP_ZONE or trace[1] or offset < 2 or offset + 16 > len(blocks)
            or screen[1280] != 0x3c or trace[0] != (0xac if CASES[name][1] else 0x5a)):
        raise ValueError(f"{name}: wrong input, guard or overwritten desktop byte")
    block = blocks[offset:offset+16]
    if name in ("menus-full", "menus-no-fonts", "menus-no-windows"):
        if (cell != bytes.fromhex("7db61c66") or block != bytes.fromhex("a56af00d") * 4 or
                screen[:1280] != b"\xff\0" * 640 or any(log[16:32])):
            raise ValueError(f"{name}: refusal changed list, heap, screen or transcript")
        return
    expected_zone = SYS_ZONE if name == "menus-system" else APP_ZONE
    expected_next = 0 if name == "menus-twice" else first + 16
    if (after != sp or current != expected_zone or now != port or following != expected_next or
            log[32:88] != log[96:152] or not any(log[32:88]) or cell != struct.pack(">I", first) or
            block != struct.pack(">I", first + 4) + bytes(12) or screen[:1280] != wm_screen()[:1280]):
        raise ValueError(f"{name}: wrong menu handle, record, bar or preserved state")


def check_get_menu(name, ranges, code1, layout):
    trace, log, cell, error, slot = ranges
    sp, before, handle, after, block, routine, callback_sp, resident = struct.unpack_from(">8I", log)
    if (trace[0] != (0xac if CASES[name][1] else 0x5a) or trace[1] or sp != multi_layout(code1, None)["sp"]
            or before != int.from_bytes(cell, "big") or (name != "menu-early" and not before)):
        raise ValueError(f"{name}: guard, menu list or input frame differs")
    if name in ("menu-early", "menu-truncated", "menu-custom"):
        if any(log[8:]) or slot != bytes.fromhex("6bb60ee0") or error != bytes.fromhex("7d13"):
            raise ValueError(f"{name}: refused GetMenu changed result or ResErr")
        return
    if name == "menu-absent":
        if after != sp or handle or error != struct.pack(">h", -192) or any(log[16:]):
            raise ValueError("missing MENU did not return NIL and resNotFound")
        return
    original = menu_fixture(53 if name in ("menu-app", "menu-detach-app") else 52)
    want = bytearray(original)
    struct.pack_into(">HHI", want, 2, 63, 32, layout["menu_proc_handle"])
    if (not handle or handle & 1 or block != handle + 4 or sp != after or routine != layout["standard_menu_pc"]
            or error != bytes(2) or log[32:64] != want):
        raise ValueError(f"{name}: wrong record, callback, handle, stack or ResErr")
    if name == "menu-unsupported-message":
        if callback_sp or resident or any(log[64:]):
            raise ValueError("unsupported menu operation returned")
    elif callback_sp != sp or handle != resident or log[64:96] != want:
        raise ValueError(f"{name}: size callback or GetResource identity failed")
    if name in DETACH_CASES:
        first, again, new, final_sp, old_data = struct.unpack_from(">hhIII", log, 96)
        if ((first, again) != (0, -192) or not new or new == handle or new & 1 or final_sp != sp or
                old_data != block or log[112:144] != want or log[144:176] != original):
            raise ValueError(f"{name}: detach, old handle or reload differed")


def check_insert(name, ranges, code1):
    trace, log, cell, error, screen, count = ranges
    sp, master, initial, first, second, third, after, data = struct.unpack_from(">8I", log)
    if (sp != multi_layout(code1, None)["sp"] or not first or master + 4 != initial or
            master != int.from_bytes(cell, "big") or error != bytes.fromhex("7d13") or
            screen != wm_screen()[:1280] or trace[1]):
        raise ValueError(f"{name}: wrong list, error word, stack or screen")
    if not CASES[name][1]:
        if trace[0] != 0x5a or any(log[20:]) or count != bytes(2):
            raise ValueError(f"{name}: failed insertion published a list or returned")
        return
    if (trace[0] != 0xac or sp != after or data == initial or not APP_ZONE <= data < TOP or
            log[32:38] != bytes.fromhex("7d13") * 3 or count != b"\0\3" or not second or not third
            or len({first, second, third}) != 3):
        raise ValueError(f"{name}: missing menus or duplicate was inserted")
    order = (third, first, second) if name == "insert-before" else (first, second, third)
    want = struct.pack(">3H", 18, 107, 0)
    for at, handle in enumerate(order):
        want += struct.pack(">IH", handle, 8 + 33 * at)
    if log[64:94] != want + bytes(6):
        raise ValueError(f"{name}: wrong order, spacing or list trailer")


def authored(exe, machine, runtime, floppy, layout, name, code1, code2=None):
    pc = machine == "pc286"
    _, runs, kind = CASES[name]
    wm, mm, sc, ch, al, cu, qp = (kind.startswith("graf-" + k) for k in ("wm", "mm", "sc", "ch", "al", "cu", "qp"))
    multi, graf = kind.startswith("multi"), kind.startswith("graf") and not (wm or mm or sc or ch or al or cu or qp)
    base = 0x30000 if pc else 0
    opts = ["--boot-drive", "hard-disk", "--hard-disk", runtime] if pc else ["--rom", runtime]
    opts += ["--floppy", floppy]
    mac_runs = runs and not pc
    opts += ["--until", f"{base + GUARD}:1:172"] if mac_runs else (
        ["--until-post", "0xd2"] if pc else ["--until-pc", str(layout["startup_stop_pc"])])
    if name in INSERT_CASES:
        opts += ["--inspect", f"{base + MTRACE}:{MBYTES}"]
        if not pc:
            opts += ["--inspect", "0x9700:94", "--inspect", "0xa1c:4", "--inspect", "0xa60:2",
                     *screen_inspect(0, 20), "--inspect", f"{layout['menu_count']}:2"]
    elif name in GET_MENU_CASES:
        opts += ["--inspect", f"{base + MTRACE}:{MBYTES}"]
        if not pc:
            slot = multi_layout(code1, None)["sp"] - 4
            count = 176 if name in DETACH_CASES else 96
            opts += ["--inspect", f"0x9700:{count}", "--inspect", "0xa1c:4", "--inspect", "0xa60:2", "--inspect", f"{slot}:4"]
    elif name in MENU_CASES:
        opts += ["--inspect", f"{base + MTRACE}:{MBYTES}"]
        if not pc:
            start = multi_layout(code1, None)["block2"]
            opts += ["--inspect", "0x9700:152", "--inspect", "0xa1c:4",
                     "--inspect", f"{start}:256", *screen_inspect(0, 21)]
    elif name in TE_CASES:
        opts += ["--inspect", f"{base + MTRACE}:{MBYTES}"]
        if not pc:
            positions = multi_layout(code1, None)
            opts += ["--inspect", "0x9700:242", "--inspect", "0x9c00:108", "--inspect", "0xa60:2",
                     "--inspect", f"{positions['sp'] - 4}:4", "--inspect", "0x9d00:16"]
            if name == "te-full":
                opts += ["--inspect", f"{positions['block2']}:256"]
    elif name in FONT_CASES:
        opts += ["--inspect", f"{base + MTRACE}:{MBYTES}"]
        if not pc:
            slot = multi_layout(code1, None)["sp"] - 2
            opts += ["--inspect", "0x9700:140", "--inspect", "0x9c00:108",
                     "--inspect", "0xa60:2", "--inspect", f"{slot}:2"]
    elif wm:
        opts += ["--inspect", f"{base + MTRACE}:{MBYTES}"]
        if not pc:
            opts += WM_INSPECT[name]
    elif ch or cu:
        opts += ["--inspect", f"{base + MTRACE}:{MBYTES}"]
        if not pc:
            opts += ["--inspect", "0x9900:224"]
    elif mm or sc or al:
        opts += ["--inspect", f"{base + MTRACE}:{MBYTES}"]
        if not pc:
            opts += ["--inspect", "0x9700:256"]
    elif qp:
        opts += ["--inspect", f"{base + MTRACE}:{MBYTES}"]
        if not pc:
            opts += ["--inspect", "0x9700:512"]
    elif graf:
        want = multi_layout(code1, code2)
        opts += ["--inspect", f"{base + MTRACE}:{MBYTES}"]
        if not pc:
            opts += ["--inspect", f"{want['a5'] - 130}:130", "--inspect", f"{want['a5']}:4", "--inspect", f"{want['block2']}:28"]
    elif multi:
        opts += ["--inspect", f"{base + MTRACE}:{MBYTES}"]
        if not pc:
            opts += ["--inspect", f"{TABLE}:{TABLE_BYTES}", "--inspect", f"{multi_layout(code1, code2)['block2']}:16"]
    else:
        opts += ["--inspect", f"{base + TRACE}:{TRACE_BYTES}"]
    row = boot.guest(exe, machine, opts, 1200000000)
    ranges = [bytes.fromhex(r["bytes"]) for r in (row.get("memory_ranges") or [row["memory"]])]
    seen = ranges[0]
    if row["status"] != "condition_met" or (not mac_runs and pc and row["post"] != 0xd2):
        raise ValueError(f"{machine}/{name}: wrong terminal ({row['status']})")
    if name in INSERT_CASES and not pc:
        check_insert(name, ranges, code1)
    elif name in GET_MENU_CASES and not pc:
        check_get_menu(name, ranges, code1, layout)
    elif name in MENU_CASES and not pc:
        check_menus(name, ranges, code1)
    elif name in TE_CASES and not pc:
        check_te_new(name, ranges, code1)
    elif name in FONT_CASES and not pc:
        check_font(name, ranges, code1)
    elif wm and not pc:
        check_windows(machine, name, seen, ranges, code1)
    elif mm and not pc:
        check_masters(machine, name, seen, ranges[1], code1)
    elif sc and not pc:
        check_scrap(machine, name, seen, ranges[1], code1)
    elif ch and not pc:
        check_chain(machine, name, seen, ranges[1], code1)
    elif al and not pc:
        check_limit(machine, name, seen, ranges[1], code1)
    elif cu and not pc:
        check_cursor(machine, name, seen, ranges[1], code1)
    elif qp and not pc:
        check_port(machine, name, seen, ranges[1], code1)
    elif graf and not pc:
        check_graf(machine, name, seen, ranges[1], ranges[2], ranges[3], code1)
    elif multi and not pc:
        check_multi(machine, name, seen, ranges[1], ranges[2], code1, code2)
    elif (multi or kind.startswith("graf") or name in FONT_CASES or name in TE_CASES or
          name in MENU_CASES or name in GET_MENU_CASES or name in INSERT_CASES):
        if seen[0] != 0x5a or seen[1] or any(seen[2:]):
            raise ValueError(f"{machine}/{name}: a refused launch left a trace: {seen.hex()}")
    elif mac_runs:
        check_launch(machine, seen, code1)
    elif seen[0xf0] != 0x5a or any(seen[:0xf0]) or seen[0xf1]:
        raise ValueError(f"{machine}/{name}: a refused launch left a trace: {seen.hex()}")
    return dict(cycles=row["cycles"]), seen


def sequence(exe, runtime, disk, layout):
    """Observe overlapping windows of at most 32 linked ROM addresses.

    Require the complete sequence. Matching partial runs cannot prove that the Finder
    inserted the menus. Check our handle, insertion count, ResErr and next decoded trap.
    """
    head = ["sys_error_pc", "sys_error_return_pc", "line_a_pc", "open_pc", "close_pc", "new_handle_sys_clear_pc",
            "init_appl_zone_pc", "rdrvr_install_pc", "release_resource_pc", "get_resource_pc", "detach_resource_pc",
            "compact_mem_sys_pc", "block_move_pc", "block_move_pc", "get_file_info_pc", "launch_pc", "flush_events_pc",
            "line_a_pc", "init_graf_pc", "line_a_pc", "init_fonts_pc", "line_a_pc", "init_windows_pc", "line_a_pc",
            "more_masters_pc", "more_masters_pc", "more_masters_pc", "more_masters_pc", "more_masters_pc", "more_masters_pc",
            "line_a_pc", "zero_scrap_pc"]
    tail = ["zero_scrap_pc", "line_a_pc", "get_resource_pc",
            "get_resource_return_pc", "line_a_pc", "info_scrap_pc", "line_a_pc", "load_seg_pc",
            "te_init_pc", "get_cursor_pc", "set_cursor_pc", "show_cursor_pc", "get_next_event_pc",
            "get_wmgr_port_pc", "open_port_pc", "new_rgn_pc", "rect_rgn_pc", "text_font_pc",
            "char_width_pc", "char_width_return_pc", "line_a_pc", "te_new_pc", "te_new_return_pc",
            "line_a_pc", "init_menus_pc", "init_menus_return_pc", "line_a_pc", "get_menu_pc", "get_menu_return_pc"]
    item = ["get_menu_pc", "get_menu_return_pc", "detach_resource_pc", "detach_resource_return_pc",
            "insert_menu_pc", "insert_menu_return_pc"]
    end = item[1:] + item * 4 + ["line_a_pc", "selector_pc"]
    layout = dict(layout, selector_pc=ir.service_checkpoint(runtime, layout))

    def observe(names, *spans):
        pcs = [layout[n] for n in names]
        if len(pcs) > 32:
            raise ValueError("checkpoint window exceeds observer capacity")
        if sha(disk) != boot.SELECTED:
            raise ValueError("unexpected System Disk")
        options = [arg for span in spans for arg in ("--inspect", span)]
        try:
            row = boot.guest(exe, "mac128k", ["--rom", runtime, "--floppy", disk, "--mac-cpu-state", "1",
                             "--until-pc-sequence", ":".join(map(str, pcs)), *options], 2300000000)
        finally:
            if sha(disk) != boot.SELECTED:
                raise ValueError("System Disk changed during observation")
        trace = row["pc_sequence"]
        n, cycles = trace["count"], trace["cycles"]
        if (trace["addresses"] != pcs or n != len(cycles) or n != len(pcs) or
                any(b <= a for a, b in zip(cycles, cycles[1:])) or row["status"] != "condition_met" or row["pc"] != pcs[-1]):
            raise ValueError(f"incomplete selected sequence: {row['status']}, reached {n} of {len(pcs)}")
        fields = row.get("memory_ranges") or ([row["memory"]] if spans else [])
        if len(fields) != len(spans):
            raise ValueError("missing startup service observations")
        for field, span in zip(fields, spans):
            address, size = (int(part, 0) for part in span.split(":"))
            if field["address"] != address or len(field["bytes"]) != size * 2:
                raise ValueError("service field identity changed")
        return cycles, row["cpu"]["d"][1], [int(field["bytes"], 16) for field in fields]
    first, _, _ = observe(head)
    second, _, (handle,) = observe(tail, f"{layout['menu_last_handle']}:4")
    if handle & 1 or not (SYS_ZONE <= handle < SYS_LIMIT or APP_ZONE <= handle < TOP):
        raise ValueError("GetMenu did not publish a resident handle")
    third, word, (error, count) = observe(end, "0xa60:2", f"{layout['menu_count']}:2")
    if error or count != 5 or first[-1] != second[0] or second[-1] != third[0] or not 0xa000 <= word <= 0xafff:
        raise ValueError("startup windows disagree or the following trap is invalid")
    return dict(checkpoints=head + tail + end, cycles=[first, second, third], res_err=error, inserted_menus=count,
                following_trap=f"{word:04X}", stop="condition_met")


def run(args):
    exe, seq, built = (p.resolve(strict=True) for p in (args.emulator, args.sequence_emulator, args.build))
    disk = args.disk.resolve(strict=True) if args.disk else None
    if sha(seq) != cursor.pair.SEQUENCE_EMULATOR:
        raise ValueError("use the qualified sequence observer")
    record = cursor.pair.check_inputs(exe, built, args.qualification_sha256, disk)
    tools, identity = build.inspect(args.m68k_bin)
    if {k: v["sha256"] for k, v in identity["tools"].items()} != build.M68K_SHA:
        raise ValueError("unexpected guest caller assembler toolchain")
    out = args.output.resolve()
    boot.fresh(out)
    hashes = {p.relative_to(build.ROOT).as_posix(): sha(p) for p in
              (SOURCE, Path(__file__), Path(fonts.__file__), *(Path(m.__file__) for m in (ir, normal, maps, maps.labels, maps.media, cursor,
                                                                                         cursor.pair, build, boot)))}
    results, selected = {}, {}
    with TemporaryDirectory(dir=out) as directory:
        tmp = Path(directory)
        callers = normal.caller_disks(tools, tmp, SOURCE, SECTIONS)
        forks = case_forks(tools, tmp)
        floppy, carrier = tmp / "fixture.raw", tmp / "carrier.img"
        rom, fixed = built / "a" / build.ROM, built / "installed.img"
        for name, (section, _, kind) in CASES.items():
            fork, code1, code2, system = forks[kind]
            image = media(callers[section], fork, system)
            floppy.write_bytes(image)
            carrier.write_bytes(image.ljust(1228800, b"\0"))
            digests, trial = (sha(floppy), sha(carrier)), {}
            for machine, runtime, media_path, layout in (("mac128k", rom, floppy, record["mac"]), ("pc286", fixed, carrier, record["pc"])):
                trial[machine], _ = authored(seq, machine, runtime, media_path, layout, name, code1, code2)
            if (sha(floppy), sha(carrier)) != digests:
                raise ValueError("authored media changed")
            results[name] = trial
        if disk:
            selected["mac"] = [sequence(seq, rom, disk, record["mac"]) for _ in range(3)]
            if any(row != selected["mac"][0] for row in selected["mac"][1:]):
                raise ValueError("cold selected trial did not repeat")
    cursor.pair.check_inputs(exe, built, args.qualification_sha256, disk)
    if any(sha(build.ROOT / n) != v for n, v in hashes.items()) or sha(seq) != cursor.pair.SEQUENCE_EMULATOR:
        raise ValueError("runner or observer inputs changed")
    report = dict(status="generated-controls-pass", normal_qualification_sha256=args.qualification_sha256, inputs=hashes,
                  m68k_tools=build.M68K_SHA, emulator_sha256=sha(seq), authored=results)
    if disk:
        report.update(selected_sha256=sha(disk), selected=selected)
    maps.labels.write_json(out / "report.json", report)
    print(f"{2 * len(results)} authored cold boots passed; {sum(map(len, selected.values()))} selected observations recorded")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for n in ("build", "emulator", "sequence-emulator", "output", "m68k-bin"):
        parser.add_argument("--" + n, type=Path, required=True)
    parser.add_argument("--qualification-sha256", required=True, help="SHA-256 of normal twin-build report.json")
    parser.add_argument("--disk", type=Path, help="identified external System Disk (optional, read-only)")
    run(parser.parse_args())
