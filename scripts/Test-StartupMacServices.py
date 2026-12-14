#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Qualify the Mac startup profile's DisposHandle, TEInit, InitDialogs, InitAllPacks, SetCursor, GetNextEvent, EventAvail and
GetWMgrPort on authored disks.

These services exist on the Mac target only (SPEC-0181 to SPEC-0184, SPEC-0186, SPEC-0188 and SPEC-0189); the 286 target does not serve the
System Disk's Finder path yet, so the suite has one target. The authored callers run straight after the boot loader and
check what each service must do (the documented effect on the guest-visible globals, every register but the documented
result, the caller's X flag and the stack) and what it must not (touch a neighbouring global or move the allocator's
cursor), and that the cases the profile cannot serve stop it with no guest byte changed."""
import argparse
from importlib import import_module
from pathlib import Path
import struct
from tempfile import TemporaryDirectory

from m68k_windows_toolchain import sha

fonts = import_module("Test-StartupInitFonts")
ir, maps, normal, boot, build, cursor = fonts.ir, fonts.maps, fonts.normal, fonts.boot, fonts.build, fonts.cursor
SOURCE = build.ROOT / "tests/startup-mac-services.S"
SECTIONS = ("dispose", "dispose_live", "teinit", "teinit_full", "initdialogs", "initallpacks", "setcursor", "setcursor_odd",
            "setcursor_over", "event", "event_odd", "event_low", "event_mouse", "wmgr", "wmgr_noport", "wmgr_odd")
D0, D1, A0, A1 = 0x5a5a1234, 0x2468ace0, 0x9a00, 0x9b00
APP_FIRST, SYS_FIRST = 0xa080, 0x4080
SENTINEL_SPAN, CURSOR_AT, CURSOR_SPAN = 0xee, 0x840, 148
REFUSED = {"dispose_live", "teinit_full", "setcursor_odd", "setcursor_over", "event_odd", "event_low", "event_mouse", "wmgr_noport",
           "wmgr_odd"}
NULL_EVENT = struct.pack(">HIIIH", 0, 0, 0x1234, 0x00640032, 0x0080)   # what, message, when (Ticks), where (Mouse), button up
GUARD_VAR = struct.pack(">I", 0x5a5a5a5a)


def record(sr, d0, a0, sp):
    return struct.pack(">HIIIII", sr, d0, a0, D1, A1, sp)


def cursor_record():
    return bytes(0x40 + i for i in range(68))


def expected(name, sp):
    """(transcript, extra spans [(address, bytes)]) for a completing case."""
    if name == "dispose":
        # X is kept and N follows the result word (-109); the memory-error word is nilHandleErr; the cursor did not move.
        return (record(0x2718, 0xffffff93, 0, sp) + struct.pack(">HI", 0xff93, APP_FIRST) + record(0x2708, 0xffffff93, 0, sp),
                [])
    if name == "teinit":
        # One zero-size handle: four bytes of master pointer and a two-byte block, so the next block is six bytes on.
        return (record(0x2710, D0, A0, sp) + struct.pack(">IIIHI", APP_FIRST, 0, APP_FIRST + 4, 0, APP_FIRST + 6) +
                struct.pack(">II", SYS_FIRST, SYS_FIRST + 4), [])
    if name == "initdialogs":
        return record(0x2710, D0, A0, sp) + struct.pack(">III", 0x9c80, sp, 0), []
    if name == "initallpacks":
        return (record(0x2710, D0, A0, sp) + struct.pack(">IIIIIII", 0x22222222, 0x33333333, 0x44444444, 0x55555555,
                                                           0x66666666, 0x77777777, 0x9a80) + struct.pack(">I", 0x5a5a5a5a), [])
    if name == "event":
        # Both calls: FALSE, a null event at Ticks and Mouse; the first leaves its result slot on the stack when rec samples SP.
        return (record(0x2710, D0, A0, (sp - 2) & 0xffffffff) + b"\x00\x00\x00\x00" + struct.pack(">I", sp), [(0x9300, NULL_EVENT * 2)])
    if name == "wmgr":
        return record(0x2710, D0, A0, sp) + struct.pack(">I", 0x00012345), []
    if name == "setcursor":
        span = bytes([SENTINEL_SPAN]) * 4 + cursor_record() + bytes([SENTINEL_SPAN]) * (CURSOR_SPAN - 72)
        return record(0x2710, D0, A0, sp), [(0x9200, span)]
    raise ValueError(name)


def authored(exe, runtime, floppy, layout, name):
    refused = name in REFUSED
    opts = ["--rom", runtime, "--floppy", floppy]
    opts += ["--until-pc", str(layout["startup_stop_pc"])] if refused else ["--until", f"{0x91f0}:1:172"]
    spans = [("sp", 0x91e0, 4), ("guard", 0x91f0, 1)]
    if refused:
        spans += {"teinit_full": [("teinit", 0xab4, 4)], "setcursor_odd": [("span", CURSOR_AT, CURSOR_SPAN)],
                  "setcursor_over": [("span", CURSOR_AT, CURSOR_SPAN)], "event_odd": [("record", 0x9300, 32)],
                  "event_low": [("record", 0x700, 16)], "event_mouse": [("record", 0x82c, 16)],
                  "wmgr_noport": [("variable", 0x9300, 4)], "wmgr_odd": [("variable", 0x9300, 4)]}.get(name, [])
        want_extra = {"teinit_full": [struct.pack(">I", 0x5a5a5a5a)],
                      "setcursor_odd": [bytes([SENTINEL_SPAN]) * CURSOR_SPAN],
                      "setcursor_over": [bytes([SENTINEL_SPAN]) * CURSOR_SPAN], "event_odd": [bytes([SENTINEL_SPAN]) * 32],
                      "event_low": [bytes([SENTINEL_SPAN]) * 16],
                      "event_mouse": [bytes([SENTINEL_SPAN]) * 4 + struct.pack(">I", 0x00640032) + bytes([SENTINEL_SPAN]) * 8],
                      "wmgr_noport": [GUARD_VAR], "wmgr_odd": [GUARD_VAR]}.get(name, [])
    else:
        want, extra = expected(name, 0)          # sizes only, until the stack pointer is known
        spans += [("trace", 0x9100, len(want))] + [("extra", at, len(b)) for at, b in extra]
    for _, at, size in spans:
        opts += ["--inspect", f"{at}:{size}"]
    row = boot.guest(exe, "mac128k", opts, 550000000)
    fields = row["memory_ranges"]
    if len(fields) != len(spans) or any((r["address"], len(r["bytes"])) != (at, 2 * n) for r, (_, at, n) in zip(fields, spans)):
        raise ValueError("unexpected authored inspection range")
    views = [bytes.fromhex(r["bytes"]) for r in fields]
    if row["status"] != "condition_met":
        raise ValueError(f"{name}: wrong terminal ({row['status']})")
    sp = struct.unpack(">I", views[0])[0]
    if sp & 1 or not 0x1000 < sp < 0x8000:
        raise ValueError(f"{name}: unexpected block stack pointer {sp:#x}")
    if refused:
        if row["pc"] != layout["startup_stop_pc"] or views[1] != b"\x5a" or views[2:] != want_extra:
            raise ValueError(f"{name}: the refusal did not stop the profile with the guest untouched: pc {row['pc']:#x} "
                             f"{[v.hex() for v in views[1:]]}")
        return dict(cycles=row["cycles"])
    want, extra = expected(name, sp)
    if views[1] != b"\xac" or views[2] != want or [v for v in views[3:]] != [b for _, b in extra]:
        raise ValueError(f"{name}: guest state differs: {views[2].hex()} != {want.hex()}; {[v.hex() for v in views[3:]]}")
    return dict(cycles=row["cycles"])


def run(args):
    exe, seq, built = (p.resolve(strict=True) for p in (args.emulator, args.sequence_emulator, args.build))
    if sha(seq) != cursor.pair.SEQUENCE_EMULATOR:
        raise ValueError("use the qualified sequence observer")
    record_ = cursor.pair.check_inputs(exe, built, args.qualification_sha256, None)
    tools, identity = build.inspect(args.m68k_bin)
    if {k: v["sha256"] for k, v in identity["tools"].items()} != build.M68K_SHA:
        raise ValueError("unexpected guest caller assembler toolchain")
    out = args.output.resolve()
    boot.fresh(out)
    hashes = {p.relative_to(build.ROOT).as_posix(): sha(p) for p in
              (SOURCE, Path(__file__), Path(fonts.__file__), *(Path(m.__file__) for m in (ir, normal, maps, maps.labels, maps.media, cursor,
                                                                                         cursor.pair, build, boot)))}
    results = {}
    with TemporaryDirectory(dir=out) as directory:
        tmp = Path(directory)
        callers = normal.caller_disks(tools, tmp, SOURCE, SECTIONS)
        floppy, rom = tmp / "fixture.raw", built / "a" / build.ROM
        for name in SECTIONS:
            floppy.write_bytes(bytes(callers[name]))
            digest = sha(floppy)
            results[name] = authored(seq, rom, floppy, record_["mac"], name)
            if sha(floppy) != digest:
                raise ValueError("authored media changed")
    cursor.pair.check_inputs(exe, built, args.qualification_sha256, None)
    if any(sha(build.ROOT / n) != v for n, v in hashes.items()) or sha(seq) != cursor.pair.SEQUENCE_EMULATOR:
        raise ValueError("runner or observer inputs changed")
    report = dict(status="generated-controls-pass", normal_qualification_sha256=args.qualification_sha256, inputs=hashes,
                  m68k_tools=build.M68K_SHA, emulator_sha256=sha(seq), authored=results)
    maps.labels.write_json(out / "report.json", report)
    print(f"{len(results)} authored cold boots passed")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for n in ("build", "emulator", "sequence-emulator", "output", "m68k-bin"):
        parser.add_argument("--" + n, type=Path, required=True)
    parser.add_argument("--qualification-sha256", required=True, help="SHA-256 of normal twin-build report.json")
    run(parser.parse_args())
