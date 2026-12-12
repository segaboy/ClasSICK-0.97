#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Qualify the startup SysError greeting on authored disks on both startup targets.

SysError needs no volume or resource map, so the authored callers run straight after the boot loader. The suite
checks what the service must do (return with every register and the stack unchanged for the greeting code) and what
it must not (accept any other code, or the greeting code in the wrong half of D0)."""
import argparse
from importlib import import_module
from pathlib import Path
import struct
from tempfile import TemporaryDirectory

from m68k_windows_toolchain import sha

fonts = import_module("Test-StartupInitFonts")
gr, ir, maps, normal, boot, build, cursor = fonts.gr, fonts.ir, fonts.maps, fonts.normal, fonts.boot, fonts.build, fonts.cursor
SOURCE = build.ROOT / "tests/startup-sys-error.S"
S0 = 0x77fc
D1, A0, A1 = 0x2468ace0, 0x9a00, 0x9b00
# name: (caller section, D0 sentinel of each call that returns, whether the block completes)
CASES = {"greeting": ("greeting", (0x13570028, 0x00000028), True), "other-code": ("other", (), False),
         "zero-low-word": ("zero", (), False), "patch-only": ("stub", (0x13570029,), True),
         "patched": ("patched", (0x13570029, 0x13570028), True), "patched-bad-code": ("patched_bad", (0x13570029,), False)}
SECTIONS = ("greeting", "other", "zero", "stub", "patched", "patched_bad")
SPANS = [("trace", 0x9100, 16), ("regs", 0x91a0, 32), ("guard", 0x91f0, 1)]


def expected(name):
    _, codes, completes = CASES[name]
    rows = [(S0, S0) if i < len(codes) else (S0, 0) if i == len(codes) and not completes else (0, 0) for i in range(2)]
    regs = b"".join(struct.pack(">IIII", codes[i], D1, A0, A1) if i < len(codes) else bytes(16) for i in range(2))
    return b"".join(struct.pack(">II", *row) for row in rows), regs, b"\xac" if completes else b"\x5a"


def authored(exe, machine, runtime, floppy, layout, name):
    pc = machine == "pc286"
    _, _, completes = CASES[name]
    base = 0x30000 if pc else 0
    opts = ["--boot-drive", "hard-disk", "--hard-disk", runtime] if pc else ["--rom", runtime]
    opts += ["--floppy", floppy]
    opts += ["--until", f"{base + 0x91f0}:1:172"] if completes else (
        ["--until-post", "0xd2"] if pc else ["--until-pc", str(layout["startup_stop_pc"])])
    for _, at, size in SPANS:
        opts += ["--inspect", f"{base + at}:{size}"]
    row = boot.guest(exe, machine, opts, 550000000)
    fields = row["memory_ranges"]
    if len(fields) != len(SPANS) or any((r["address"], len(r["bytes"])) != (base + at, 2 * n) for r, (_, at, n) in zip(fields, SPANS)):
        raise ValueError("unexpected authored inspection range")
    seen = {k: bytes.fromhex(r["bytes"]) for r, (k, _, _) in zip(fields, SPANS)}
    trace, regs, guard = expected(name)
    if row["status"] != "condition_met" or (not completes and pc and row["post"] != 0xd2):
        raise ValueError(f"{machine}/{name}: wrong terminal ({row['status']})")
    if (seen["trace"], seen["regs"], seen["guard"]) != (trace, regs, guard):
        raise ValueError(f"{machine}/{name}: guest state differs: {seen['trace'].hex()} {seen['regs'].hex()} {seen['guard'].hex()}")
    return dict(cycles=row["cycles"]), seen


def sequence(exe, machine, runtime, disk, layout):
    pc = machine == "pc286"
    args = ["--boot-drive", "hard-disk", "--hard-disk", runtime] if pc else ["--rom", runtime]
    args += ["--floppy", disk]
    names = (["sys_error_pc", "startup_step_pc", "startup_step_pc"] if pc
             else ["sys_error_pc", "sys_error_return_pc", "line_a_pc", "startup_stop_pc"])
    pcs = [layout[n] for n in names]
    row = boot.guest(exe, machine, [*args, "--until-pc-sequence", ":".join(map(str, pcs))], 550000000)
    trace = row["pc_sequence"]
    n, cycles = trace["count"], trace["cycles"]
    if (trace["addresses"] != pcs or n != len(cycles) or not 0 <= n <= len(pcs) or any(b <= a for a, b in zip(cycles, cycles[1:])) or
            row["status"] not in ("condition_met", "cycle_limit", "halted", "machine_fault") or
            (row["status"] == "condition_met") != (n == len(pcs)) or (n == len(pcs) and row["pc"] != pcs[-1])):
        raise ValueError("unrecognized ordered observation")
    result = dict(checkpoints=names[:n], cycles=cycles, stop=row["status"])
    if pc:
        final = boot.guest(exe, machine, [*args, "--until-post", "0xd2"], 550000000)
        if final["status"] not in ("condition_met", "cycle_limit", "halted", "machine_fault"):
            raise ValueError("unrecognized 286 terminal")
        if final["status"] == "condition_met" and (final["post"] != 0xd2 or n and final["cycles"] <= cycles[-1]):
            raise ValueError("unexpected 286 terminal ordering")
        result.update(dispatcher_refusal=final["status"] == "condition_met", terminal=final["status"],
                      terminal_cycles=final["cycles"])
    return result


def as_fonts(layout):
    """Present the SysError checkpoints under the names the InitFonts observer helpers read."""
    return {**layout, "init_fonts_pc": layout["sys_error_pc"], "init_fonts_return_pc": layout["sys_error_return_pc"]}


def controls(service_exe, rom, layout, tmp):
    """Authored disks whose SysError(40) is followed by a known trap word: the observation must read that word."""
    checkpoint = ir.service_checkpoint(rom, layout)
    seen = {}
    for tail in ("a000", "a002", "a8fe", "a912", "a9a0", "60fe"):
        disk = tmp / "service-control.img"
        disk.write_bytes(bytes(normal.program_disk(bytes.fromhex("303c0028 a9c9 " + tail + " 60fe"))))
        got = fonts.following_word(service_exe, rom, disk, as_fonts(layout), checkpoint)
        want = "none" if tail == "60fe" else tail.upper()
        if got != want:
            raise ValueError(f"published SysError service control failed: {tail}: {got}")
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
    record = cursor.pair.check_inputs(exe, built, args.qualification_sha256, disk)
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
            for machine, runtime, media, layout in (("mac128k", rom, floppy, record["mac"]), ("pc286", fixed, carrier, record["pc"])):
                trial[machine], views[machine] = authored(seq, machine, runtime, media, layout, name)
            if views["mac128k"] != views["pc286"]:
                raise ValueError(f"{name}: the two targets left different guest-visible state")
            if (sha(floppy), sha(carrier)) != digests:
                raise ValueError("authored media changed")
            results[name] = trial
        if disk:
            carrier.write_bytes(maps.media.dc42_data(disk).ljust(1228800, b"\0"))
            transport = sha(carrier)
            for name, machine, runtime, media, layout in (("mac", "mac128k", rom, disk, record["mac"]),
                                                          ("pc", "pc286", fixed, carrier, record["pc"])):
                rows = [sequence(seq, machine, runtime, media, layout) for _ in range(3)]
                if any(row != rows[0] for row in rows[1:]):
                    raise ValueError("cold selected trial did not repeat")
                selected[name] = rows
            sealed, checkpoint = controls(service_exe, rom, record["mac"], tmp)
            followed = [fonts.following_word(service_exe, rom, disk, as_fonts(record["mac"]), checkpoint) for _ in range(3)]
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
