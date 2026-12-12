#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Qualify the startup NewHandle on authored disks on both startup targets.

NewHandle needs no volume, so the authored callers run straight after the boot loader. The suite checks what the
service must do (a four-byte master pointer and a payload from the same zones NewPtr uses, memFullErr with a NIL
handle and an untouched heap on exhaustion, CLEAR zeroing exactly the requested payload bytes, D0's high word and
D1/A1 preserved, the flags of a word test of D0) and what it must not (touch another trap slot, or run when a RAM
routine owns the slot)."""
import argparse
from importlib import import_module
from pathlib import Path
import struct
from tempfile import TemporaryDirectory

from m68k_windows_toolchain import sha

fonts = import_module("Test-StartupInitFonts")
gr, ir, maps, normal, boot, build, cursor = fonts.gr, fonts.ir, fonts.maps, fonts.normal, fonts.boot, fonts.build, fonts.cursor
SOURCE = build.ROOT / "tests/startup-new-handle.S"
SECTIONS = ("sizes", "exhaust", "patch", "independent", "service")
D1, A1 = 0x2468ace0, 0x9b00
APP_FIRST, SYS_FIRST, APP_LIMIT, SYS_LIMIT, HEAP_END, MEMFULL = 0x10080, 0xa080, 0x1a700, 0x10000, 0x1a700, 0xff94
# name: (section, calls as (trap word, size), extra heap spans as (address, expected bytes))
CASES = {
    # The CLEAR payload at 0x100ac is eight zero bytes; the zero-length handle that follows it puts its master
    # pointer (0x100b8) in the next four, and only the bytes after that keep the 0xa5 fill. The system-zone CLEAR
    # payload is twelve zero bytes, followed by four untouched fill bytes.
    "sizes": ("sizes", [(0xa122, 0x23), (0xa322, 8), (0xa122, 0), (0xa522, 5), (0xa722, 12)],
              [(0x100ac, bytes(8) + struct.pack(">I", 0x100b8) + b"\xa5" * 4), (0xa08e, bytes(12) + b"\xa5" * 4)]),
    "exhaust": ("exhaust", [(0xa122, 0x7fffffff), (0xa722, 0xffffff00), (0xa122, 0xa67d), (0xa122, 0xa67c), (0xa122, 0)], []),
    "patch": ("patch", [(0xa122, 0x40), (0xa722, 0x40)], []),
    "independent": ("independent", [(0xa122, 8)], []),
}


def model(calls):
    """Handle and result code of each call under the SPEC-0146 cursors with a four-byte master pointer."""
    cursors, rows = {False: APP_FIRST, True: SYS_FIRST}, []
    for word, size in calls:
        system = bool(word & 0x0400)
        limit = SYS_LIMIT if system else APP_LIMIT
        total = 0xffffffff if size > HEAP_END else 4 + (size or 2)
        if cursors[system] >= limit or total > limit - cursors[system]:
            rows.append((0, MEMFULL))
            continue
        rows.append((cursors[system], 0))
        cursors[system] += (total + 1) & ~1
    return rows


def record(d0, a0, error, master):
    return struct.pack(">HIIIIHI", 0, d0, a0, D1, A1, error, master)


def expected(name):
    """(transcript with SR words zeroed, [(Z, N) the flags must show, or None], extra heap spans)."""
    _, calls, heap = CASES[name]
    out, flags = b"", []
    if name == "patch":
        for _, size in calls:
            out += record((size & 0xffff0000) | 0x5522, 0x9c00, 0, 0x13572468)
            flags.append(None)
        return out + struct.pack(">H", len(calls)), flags, heap
    for (word, size), (handle, code) in zip(calls, model(calls)):
        out += record((size & 0xffff0000) | code, handle, code, handle + 4 if handle else 0)
        flags.append((code == 0, code != 0))
    if name == "independent":
        out += struct.pack(">H", 0)
    return out, flags, heap


def authored(exe, machine, runtime, floppy, layout, name):
    pc = machine == "pc286"
    base = 0x30000 if pc else 0
    want, flags, heap = expected(name)
    spans = [("trace", 0x9100, len(want)), ("guard", 0x91f0, 1)] + [("heap", at, len(b)) for at, b in heap]
    opts = ["--boot-drive", "hard-disk", "--hard-disk", runtime] if pc else ["--rom", runtime]
    opts += ["--floppy", floppy, "--until", f"{base + 0x91f0}:1:172"]
    for _, at, size in spans:
        opts += ["--inspect", f"{base + at}:{size}"]
    row = boot.guest(exe, machine, opts, 550000000)
    fields = row["memory_ranges"]
    if len(fields) != len(spans) or any((r["address"], len(r["bytes"])) != (base + at, 2 * n) for r, (_, at, n) in zip(fields, spans)):
        raise ValueError("unexpected authored inspection range")
    views = [bytes.fromhex(r["bytes"]) for r in fields]
    if row["status"] != "condition_met":
        raise ValueError(f"{machine}/{name}: wrong terminal ({row['status']})")
    trace = bytearray(views[0])
    for i, flag in enumerate(flags):
        at = 24 * i
        sr = struct.unpack(">H", trace[at:at + 2])[0]
        trace[at:at + 2] = b"\0\0"
        if flag is not None and (sr & 3 or bool(sr & 4) != flag[0] or bool(sr & 8) != flag[1]):
            raise ValueError(f"{machine}/{name}: condition codes {sr:04x} do not describe call {i}")
    if bytes(trace) != want or views[1] != b"\xac" or any(v != b for v, (_, b) in zip(views[2:], heap)):
        raise ValueError(f"{machine}/{name}: guest state differs: {bytes(trace).hex()} {views[1].hex()} {[v.hex() for v in views[2:]]}")
    return dict(cycles=row["cycles"]), views


def sequence(exe, machine, runtime, disk, layout):
    pc = machine == "pc286"
    args = ["--boot-drive", "hard-disk", "--hard-disk", runtime] if pc else ["--rom", runtime]
    args += ["--floppy", disk]
    names = (["sys_error_pc"] + ["startup_step_pc"] * 4 + ["new_ptr_pc"] if pc
             else ["sys_error_pc", "sys_error_return_pc", "line_a_pc", "open_pc", "close_pc", "new_handle_sys_clear_pc",
                   "startup_stop_pc"])
    pcs = [layout[n] for n in names]
    row = boot.guest(exe, machine, [*args, "--until-pc-sequence", ":".join(map(str, pcs))], 700000000)
    trace = row["pc_sequence"]
    n, cycles = trace["count"], trace["cycles"]
    if (trace["addresses"] != pcs or n != len(cycles) or not 0 <= n <= len(pcs) or any(b <= a for a, b in zip(cycles, cycles[1:])) or
            row["status"] not in ("condition_met", "cycle_limit", "halted", "machine_fault") or
            (row["status"] == "condition_met") != (n == len(pcs)) or (n == len(pcs) and row["pc"] != pcs[-1])):
        raise ValueError("unrecognized ordered observation")
    result = dict(checkpoints=names[:n], cycles=cycles, stop=row["status"])
    if pc:
        final = boot.guest(exe, machine, [*args, "--until-post", "0xd2"], 700000000)
        if final["status"] not in ("condition_met", "cycle_limit", "halted", "machine_fault"):
            raise ValueError("unrecognized 286 terminal")
        result.update(terminal=final["status"], terminal_cycles=final["cycles"])
    return result


def as_new_handle(layout):
    """Present the NewHandle checkpoints under the names the InitFonts observer helpers read: the gateway entry of
    the NewHandle trap itself, then its stub, so that the next gateway entry is the request that follows it."""
    return {**layout, "init_fonts_pc": layout["line_a_pc"], "init_fonts_return_pc": layout["new_handle_sys_clear_pc"]}


def controls(service_exe, rom, layout, callers, tmp):
    """Authored disks that call NewHandle (sys + clear) and then run a known trap word: the observation must read it."""
    checkpoint = ir.service_checkpoint(rom, layout)
    base, placeholder, seen = bytes(callers["service"]), bytes.fromhex("a9a0 60fe"), {}
    if base.count(placeholder) != 1:
        raise ValueError("unexpected service control caller")
    for tail in ("a000", "a002", "a8fe", "a912", "a9a0", "a722", "60fe"):
        disk = tmp / "service-control.img"
        disk.write_bytes(bytes(base.replace(placeholder, bytes.fromhex(tail + " 60fe"))))
        got = fonts.following_word(service_exe, rom, disk, as_new_handle(layout), checkpoint)
        want = "none" if tail == "60fe" else tail.upper()
        if got != want:
            raise ValueError(f"published NewHandle service control failed: {tail}: {got}")
        seen[tail.upper()] = got
    return seen, checkpoint


def run(args):
    exe, seq, built = (p.resolve(strict=True) for p in (args.emulator, args.sequence_emulator, args.build))
    disk = args.disk.resolve(strict=True) if args.disk else None
    service_exe = args.service_observer.resolve(strict=True) if args.service_observer else None
    if disk and (not service_exe or sha(service_exe) != ir.service_observer.WRITE_EMULATOR):
        raise ValueError("the System Disk trial needs the admitted service observer")
    if sha(seq) != cursor.pair.SEQUENCE_EMULATOR:
        raise ValueError("use the qualified sequence observer")
    record_ = cursor.pair.check_inputs(exe, built, args.qualification_sha256, disk)
    tools, identity = build.inspect(args.m68k_bin)
    if {k: v["sha256"] for k, v in identity["tools"].items()} != build.M68K_SHA:
        raise ValueError("unexpected guest caller assembler toolchain")
    out = args.output.resolve()
    boot.fresh(out)
    hashes = {p.relative_to(build.ROOT).as_posix(): sha(p) for p in
              (SOURCE, Path(__file__), Path(fonts.__file__), *(Path(m.__file__) for m in (ir, normal, maps, maps.labels, maps.media, cursor,
                                                                                         cursor.pair, build, boot, ir.service_observer)))}
    results, selected = {}, {}
    with TemporaryDirectory(dir=out) as directory:
        tmp = Path(directory)
        callers = normal.caller_disks(tools, tmp, SOURCE, SECTIONS)
        floppy, carrier = tmp / "fixture.raw", tmp / "carrier.img"
        rom, fixed = built / "a" / build.ROM, built / "installed.img"
        for name, (section, _, _) in CASES.items():
            floppy.write_bytes(bytes(callers[section]))
            carrier.write_bytes(bytes(callers[section]).ljust(1228800, b"\0"))
            digests, trial, views = (sha(floppy), sha(carrier)), {}, {}
            for machine, runtime, media, layout in (("mac128k", rom, floppy, record_["mac"]), ("pc286", fixed, carrier, record_["pc"])):
                trial[machine], views[machine] = authored(seq, machine, runtime, media, layout, name)
            if views["mac128k"] != views["pc286"]:
                raise ValueError(f"{name}: the two targets left different guest-visible state")
            if (sha(floppy), sha(carrier)) != digests:
                raise ValueError("authored media changed")
            results[name] = trial
        if disk:
            carrier.write_bytes(maps.media.dc42_data(disk).ljust(1228800, b"\0"))
            transport = sha(carrier)
            for key, machine, runtime, media, layout in (("mac", "mac128k", rom, disk, record_["mac"]),
                                                         ("pc", "pc286", fixed, carrier, record_["pc"])):
                rows = [sequence(seq, machine, runtime, media, layout) for _ in range(3)]
                if any(row != rows[0] for row in rows[1:]):
                    raise ValueError("cold selected trial did not repeat")
                selected[key] = rows
            sealed, checkpoint = controls(service_exe, rom, record_["mac"], callers, tmp)
            followed = [fonts.following_word(service_exe, rom, disk, as_new_handle(record_["mac"]), checkpoint) for _ in range(3)]
            if any(f != followed[0] for f in followed) or sha(carrier) != transport:
                raise ValueError("selected observation did not repeat, or the original disk carrier changed")
            selected.update(following_trap_word=followed[0], controls=sealed)
    cursor.pair.check_inputs(exe, built, args.qualification_sha256, disk)
    if any(sha(build.ROOT / n) != v for n, v in hashes.items()) or sha(seq) != cursor.pair.SEQUENCE_EMULATOR:
        raise ValueError("runner or observer inputs changed")
    report = dict(status="generated-controls-pass", normal_qualification_sha256=args.qualification_sha256, inputs=hashes,
                  m68k_tools=build.M68K_SHA, emulator_sha256=sha(seq), authored=results)
    if disk:
        report.update(selected_sha256=sha(disk), transport_sha256=transport, selected=selected)
    maps.labels.write_json(out / "report.json", report)
    print(f"{2 * len(results)} authored cold boots passed; {sum(map(len, selected.values()))} selected observations recorded")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for n in ("build", "emulator", "sequence-emulator", "output", "m68k-bin"):
        parser.add_argument("--" + n, type=Path, required=True)
    parser.add_argument("--qualification-sha256", required=True, help="SHA-256 of normal twin-build report.json")
    parser.add_argument("--disk", type=Path, help="identified external System Disk (optional, read-only)")
    parser.add_argument("--service-observer", type=Path, help="admitted observer for the Mac service classification")
    run(parser.parse_args())
