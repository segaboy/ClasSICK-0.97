#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Qualify the startup CompactMem on authored disks on both startup targets.

CompactMem needs no volume, so the authored callers run straight after the boot loader. The suite checks what the
service must do (return the remaining capacity of the current zone for A04C and of the system zone for A44C in all of
D0, whatever D0 held, set the memory-error word to noErr, honour ApplLimit for the application zone only, preserve
every register but D0, show the flags of a word test of D0's low word) and what it must not (move or allocate
anything, touch another trap slot, or run when a RAM routine owns the slot)."""
import argparse
from importlib import import_module
from pathlib import Path
import struct
from tempfile import TemporaryDirectory

from m68k_windows_toolchain import sha

fonts = import_module("Test-StartupInitFonts")
gr, ir, maps, normal, boot, build, cursor = fonts.gr, fonts.ir, fonts.maps, fonts.normal, fonts.boot, fonts.build, fonts.cursor
SOURCE = build.ROOT / "tests/startup-compact-mem.S"
SECTIONS = ("zones", "limit", "patch", "independent", "service")
D1, A1 = 0x2468ace0, 0x9b00
STEPS = 1  # startup_step_pc visits between the NewHandle and InitApplZone callbacks (calibrated on the selected disk)
STEPS_AFTER, STEPS_REL = 1, 1  # ... between the InitApplZone, A04F, and the later callbacks
APP_FIRST, SYS_FIRST, APP_LIMIT, SYS_LIMIT, HEAP_END, MEMFULL = 0xa080, 0x4080, 0x1a700, 0x7600, 0x1a700, 0xff94
Z_APP, Z_SYS, SENTINEL, A0_SENTINEL = 0xa000, 0x4000, 0x5a5a0000, 0x9a00
# name: calls. ("p", trap word, size) allocates, ("c", trap word, D0) is CompactMem, ("zone", v) and ("limit", v) are direct
# stores to TheZone and ApplLimit (no record), ("hook", D0) is CompactMem answered by a RAM routine that returns D0.
CASES = {
    "zones": [("c", 0xa04c, 0x20000), ("c", 0xa44c, 0x20000), ("p", 0xa11e, 0x7fffffff), ("c", 0xa04c, 0x5a5a0000),
              ("p", 0xa11e, 0x10), ("p", 0xa122, 0x20), ("p", 0xa51e, 0x18), ("c", 0xa04c, 0), ("c", 0xa44c, 0xffffffff),
              ("zone", Z_SYS), ("c", 0xa04c, 0x7fffffff), ("c", 0xa44c, 2)],
    "limit": [("limit", 0xa100), ("p", 0xa11e, 0x40), ("c", 0xa04c, 0x20000), ("p", 0xa11e, 0x40), ("c", 0xa04c, 0x20000),
              ("c", 0xa44c, 0x20000), ("limit", 0xa080), ("c", 0xa04c, 0)],
    "patch": [("hook", 0x5522), ("hook", 0x5522), ("p", 0xa11e, 0x10)],
    "independent": [("p", 0xa11e, 8), ("c", 0xa04c, 0x20000), ("c", 0xa44c, 0x20000)],
}


def record(d0, a0, error, zone):
    return struct.pack(">HIIIIHI", 0, d0, a0, D1, A1, error, zone)


def expected(name):
    """(transcript with SR words zeroed, [(Z, N) the flags must show, or None])."""
    cursors, limit, zone, error = {False: APP_FIRST, True: SYS_FIRST}, APP_LIMIT, Z_APP, 0
    out, flags = b"", []
    for call in CASES[name]:
        if call[0] == "zone":
            zone = call[1]
        elif call[0] == "limit":
            limit = call[1]
        elif call[0] == "hook":
            # Bit 8 of $A04C is clear, so the trap dispatcher restores A0 after the routine.
            out += record(call[1], A0_SENTINEL, error, zone)
            flags.append(None)
        elif call[0] == "c":
            system = bool(call[1] & 0x0400) or zone == Z_SYS
            bound = SYS_LIMIT if system else limit
            largest = bound - cursors[system] if cursors[system] < bound else 0
            error = 0
            out += record(largest, A0_SENTINEL, error, zone)
            flags.append((largest & 0xffff == 0, bool(largest & 0x8000)))
        else:
            _, word, size = call
            system = bool(word & 0x0400) or zone == Z_SYS
            bound = SYS_LIMIT if system else limit
            handle = (word & 0xf9ff) == 0xa122
            total = (0xffffffff if size > HEAP_END else 4 + (size or 2)) if handle else size
            if cursors[system] >= bound or total > bound - cursors[system]:
                value, error = 0, MEMFULL
            else:
                value, error = cursors[system], 0
                cursors[system] += 2 if total == 0 else (total + 1) & ~1
            out += record((size & 0xffff0000) | error, value, error, zone)
            flags.append((error == 0, error != 0))
    if name in ("patch", "independent"):
        out += struct.pack(">H", 2 if name == "patch" else 0)
    return out, flags, []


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
    names = (["sys_error_pc"] + ["startup_step_pc"] * 4 + ["new_ptr_pc"] + ["startup_step_pc"] * STEPS + ["new_ptr_pc"] +
             ["startup_step_pc"] * STEPS_AFTER + ["new_ptr_pc"] + ["startup_step_pc"] * STEPS_REL + ["get_resource_pc"] +
             ["startup_step_pc"] * STEPS_REL + ["get_resource_pc"] + ["startup_step_pc"] * STEPS_REL + ["get_resource_pc"] +
             ["startup_step_pc"] * STEPS_REL + ["new_ptr_pc"] if pc
             else ["sys_error_pc", "sys_error_return_pc", "line_a_pc", "open_pc", "close_pc", "new_handle_sys_clear_pc",
                   "init_appl_zone_pc", "rdrvr_install_pc", "release_resource_pc", "get_resource_pc", "detach_resource_pc",
                   "compact_mem_sys_pc", "startup_stop_pc"])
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


def as_compact_mem(layout):
    """Present the CompactMem checkpoints under the names the InitFonts observer helpers read: the gateway entry of the
    A44C trap itself, then its stub (the SYS flavour the selected disk calls), so that the next gateway entry is the
    request that follows it."""
    return {**layout, "init_fonts_pc": layout["line_a_pc"], "init_fonts_return_pc": layout["compact_mem_sys_pc"]}


def controls(service_exe, rom, layout, callers, tmp):
    """Authored disks that call CompactMem and then run a known trap word: the observation must read it."""
    checkpoint = ir.service_checkpoint(rom, layout)
    base, placeholder, seen = bytes(callers["service"]), bytes.fromhex("a9a0 60fe"), {}
    if base.count(placeholder) != 1:
        raise ValueError("unexpected service control caller")
    for tail in ("a000", "a002", "a8fe", "a912", "a9a0", "a722", "60fe"):
        disk = tmp / "service-control.img"
        disk.write_bytes(bytes(base.replace(placeholder, bytes.fromhex(tail + " 60fe"))))
        got = fonts.following_word(service_exe, rom, disk, as_compact_mem(layout), checkpoint)
        want = "none" if tail == "60fe" else tail.upper()
        if got != want:
            raise ValueError(f"published CompactMem service control failed: {tail}: {got}")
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
        for name in CASES:
            section = name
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
            followed = [fonts.following_word(service_exe, rom, disk, as_compact_mem(record_["mac"]), checkpoint) for _ in range(3)]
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
