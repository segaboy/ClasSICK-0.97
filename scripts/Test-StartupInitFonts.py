#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Qualify InitFonts on authored disks on both startup targets.

InitFonts shares GetResource's lookup, memory placement and publication, so this suite reuses the GetResource
fixture and harness with its own caller blocks, expected transcript and register checks."""
import argparse
from importlib import import_module
from pathlib import Path
import struct
from tempfile import TemporaryDirectory

from m68k_windows_toolchain import sha

gr = import_module("Test-StartupGetResource")
ir, maps, normal, boot, build, cursor = gr.ir, gr.maps, gr.normal, gr.boot, gr.build, gr.cursor
SOURCE = build.ROOT / "tests/startup-init-fonts.S"
S0, GET_BEFORE, GET_AFTER, NEIGHBOR, NOT_FOUND = 0x77fc, 0x77f2, 0x77f8, 0x7643c0de, -192
SYS = gr.SYS
# The caller loads these registers before each InitFonts call; all four must come back unchanged.
SENTINELS = struct.pack(">IIII", 0x13572468, 0x2468ace0, 0x9a00, 0x9b00)
# name: (caller section, resource attributes, completes, sector failed on the payload pass)
CASES = {"patch-only": ("stub", SYS, True, None), "present-sys": ("present", SYS, True, None),
         "present-app": ("present", 0, True, None), "patched": ("patched", SYS, True, None),
         "absent": ("absent", SYS, False, None), "no-memory": ("nomem", 0, False, None),
         "late-read-error": ("present", SYS, False, 25), "malformed-length": ("present", SYS, False, None),
         "corrupt-handle": ("corrupt", SYS, False, None), "before-init": ("before_init", SYS, False, None)}
SECTIONS = ("present", "absent", "nomem", "corrupt", "before_init", "stub", "patched")
SPANS = [*gr.SPANS, ("regs", 0x91a0, 64)]
# Everything below borrows the GetResource harness; point it at this suite's cases, caller source and checks.
gr.CASES, gr.SPANS, gr.SOURCE, gr.SECTIONS, gr.TYPE = CASES, SPANS, SOURCE, SECTIONS, b"FONT"


def fixture(name, callers):
    gr.ID = 13 if name == "absent" else 12            # "absent": the map holds 'FONT' 13, never the system font
    return gr.fixture(name, callers)


def model(name, system, block):
    """The four transcript rows, the register area and the final ResErr after the named case."""
    # The corrupt case plants an odd handle in the map record before the first request, which reads it back.
    absent_get = (GET_BEFORE, GET_AFTER, 0, NEIGHBOR, NOT_FOUND, 0, 0x00010001 if name == "corrupt-handle" else 0, system)
    unloaded = (S0, S0, 0, NEIGHBOR, NOT_FOUND, 0, 0, system)
    loaded = (S0, S0, 0, NEIGHBOR, NOT_FOUND, (block or 0) + 4, block or 0, system)
    hit = (GET_BEFORE, GET_AFTER, block or 0, NEIGHBOR, 0, (block or 0) + 4, block or 0, system)
    refused = (S0, 0, 0, 0, 0, 0, 0, 0)
    zero = (0,) * 8
    if name in ("present-sys", "present-app"):
        return [absent_get, loaded, loaded, hit], 0, {1, 2}
    if name == "patch-only":
        return [absent_get, unloaded, zero, zero], NOT_FOUND, {1}
    if name == "patched":
        return [absent_get, unloaded, loaded, zero], NOT_FOUND, {1, 2}
    if name == "before-init":
        return [refused, zero, zero, zero], 0, set()
    return [absent_get, refused, zero, zero], NOT_FOUND, set()


def expected(name, raw, system, ref, cursors):
    # The heap model is GetResource's; a caller that loads nothing and returns has the same heap as an absent resource.
    _, grown, _, heap, copied = gr.expected("absent" if name == "patch-only" else name, raw, system, ref, cursors)
    c0, a0 = cursors
    block = {"present-sys": c0, "present-app": a0, "patched": c0}.get(name)
    rows, err, returned = model(name, system, block)
    regs = b"".join(SENTINELS if i in returned else bytes(16) for i in range(4))
    return rows, grown, err, heap, copied, regs


def verify(name, machine, row, seen, raw, layout, cursors):
    section, attr, completes, late = CASES[name]
    terminal = row["status"] == "condition_met" and (completes or (row["post"] == 0xd2 if machine == "pc286"
                                                                    else row["pc"] == layout["startup_stop_pc"]))
    if not terminal or seen["guard"] != (b"\xac" if completes else b"\x5a"):
        raise ValueError(f"{machine}/{name}: wrong terminal ({row['status']}) or guard {seen['guard']!r}")
    top, system, ref, current, load, error = ir.global_fields(seen["globals"])
    if section == "before_init":
        if (top, system, ref, current, load, error) != (0,) * 6:
            raise ValueError(f"{machine}/{name}: map globals changed without InitResources")
    elif not (top == system and 0 < ref <= 32767 and ref == current and load == 0xffff):
        raise ValueError(f"{machine}/{name}: InitResources state differs: {top:x} {system:x} {ref} {current} {load:x}")
    if name == "patch-only" and cursors is None:             # no font is loaded here: the baseline heap cursors
        c0, a0, e1, e2 = struct.unpack(">IIhh", seen["probes"])
        if not (c0 % 2 == 0 and c0 >= system + 4 + len(raw) and a0 == gr.APP_FIRST and (e1, e2) == (0, 0)):
            raise ValueError(f"{machine}/{name}: unexpected baseline cursors {c0:x} {a0:x}")
        cursors = (c0, a0)
    rows, grown, err, heap, copied, regs = expected(name, raw, system, ref, cursors)
    got = [struct.unpack_from(">IIIIhIII", seen["trace"], 32 * i) for i in range(4)]
    if got != rows or error != err:
        raise ValueError(f"{machine}/{name}: transcript or ResErr differs: {got} {error} != {rows} {err}")
    if seen["regs"] != regs:
        raise ValueError(f"{machine}/{name}: registers across InitFonts differ: {seen['regs'].hex()}")
    if completes and struct.unpack(">IIhh", seen["probes"]) != grown:
        raise ValueError(f"{machine}/{name}: heap cursors differ: {seen['probes'].hex()} != {grown}")
    if seen["heap"] != heap:                                  # includes a free block and map no failed call may touch
        raise ValueError(f"{machine}/{name}: system heap differs from the model")
    if copied and seen["payload"] != gr.PAYLOAD or (not copied and any(seen["payload"])):
        raise ValueError(f"{machine}/{name}: payload read through the handle differs")
    return cursors


gr.verify = verify


def remap(layout):
    """Present the InitFonts checkpoints under the names the frozen InitResources helpers read."""
    names = {"init_resources_pc": "init_fonts_pc", "init_resources_return_pc": "init_fonts_return_pc",
             "init_resources_publish_pc": "get_resource_publish_pc"}
    return {**layout, **{old: layout[new] for old, new in names.items() if new in layout}}


def sequence(exe, machine, runtime, disk, layout):
    row = ir.sequence(exe, machine, runtime, disk, remap(layout))
    row["checkpoints"] = [n.replace("init_resources", "init_fonts") for n in row["checkpoints"]]
    return row


def following_word(exe, rom, disk, layout, checkpoint):
    """Mac only: the trap word of the next gateway call after InitFonts returns (a published, decoded field)."""
    layout = remap(layout)
    pcs = [layout["init_resources_pc"], layout["init_resources_return_pc"], layout["line_a_pc"], checkpoint]
    row = boot.guest(exe, "mac128k", ["--rom", rom, "--floppy", disk, "--mac-cpu-state", "1",
                     "--until-pc-sequence", ":".join(map(str, pcs))], 550000000)
    trace = row["pc_sequence"]
    if (trace["addresses"] != pcs or trace["count"] != len(trace["cycles"]) or
            any(a >= b for a, b in zip(trace["cycles"], trace["cycles"][1:]))):
        raise ValueError("invalid service classification boundary")
    if row["status"] in ("halted", "machine_fault", "cycle_limit") and trace["count"] < 4:
        return "none"
    if row["status"] != "condition_met" or trace["count"] != 4 or row["pc"] != checkpoint:
        raise ValueError("no qualified normal gateway snapshot")
    word = row["cpu"]["d"][1]
    if type(word) != int or not 0xa000 <= word <= 0xafff:
        raise ValueError("invalid decoded service field")
    return "%04X" % word


def controls(service_exe, rom, layout, callers, tmp):
    """Authored disks whose InitFonts is followed by a known trap word: the observation must read that word."""
    checkpoint = ir.service_checkpoint(rom, layout)
    seen = {}
    for tail in ("a002", "a9c9", "a011", "a057", "a9a0", "60fe"):
        logical, _ = fixture("present-sys", callers)
        code = maps.labels.mount_request() + bytes.fromhex("207c000080c0 227c00000ad8 7005 a02e 558f a995 321f a8fe "
                                                         + tail + " 60fe")
        logical[510:510 + len(code)] = code
        control = tmp / "service-control.img"
        control.write_bytes(logical)
        got = following_word(service_exe, rom, control, layout, checkpoint)
        want = "none" if tail == "60fe" else tail.upper()
        if got != want:
            raise ValueError(f"published InitFonts service control failed: {tail}: {got}")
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
              (SOURCE, Path(__file__), Path(gr.__file__), *(Path(m.__file__) for m in (ir, normal, maps, maps.labels, maps.media, cursor,
                                                                                         cursor.pair, build, boot, ir.service_observer)))}
    results, cursors, selected = {}, {}, {}
    with TemporaryDirectory(dir=out) as directory:
        tmp = Path(directory)
        callers = normal.caller_disks(tools, tmp, SOURCE, SECTIONS)
        floppy, carrier = tmp / "fixture.raw", tmp / "carrier.img"
        rom, fixed = built / "a" / build.ROM, built / "installed.img"
        for name in CASES:                                    # "patch-only" runs first and fixes the baseline cursors
            logical, raw = fixture(name, callers)
            floppy.write_bytes(logical)
            carrier.write_bytes(logical.ljust(1228800, b"\0"))
            digests, trial, views = (sha(floppy), sha(carrier)), {}, {}
            for machine, runtime, media, layout in (("mac128k", rom, floppy, record["mac"]), ("pc286", fixed, carrier, record["pc"])):
                trial[machine], views[machine], cursors[machine] = gr.authored(
                    seq, machine, runtime, media, layout, name, raw, cursors.get(machine))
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
            sealed, checkpoint = controls(service_exe, rom, record["mac"], callers, tmp)
            followed = [following_word(service_exe, rom, disk, record["mac"], checkpoint) for _ in range(3)]
            if any(f != followed[0] for f in followed) or sha(carrier) != transport:
                raise ValueError("selected observation did not repeat, or the original disk carrier changed")
            selected.update(following_trap_word=followed[0], controls=sealed)
    cursor.pair.check_inputs(exe, built, args.qualification_sha256, disk)
    if any(sha(build.ROOT / n) != v for n, v in hashes.items()) or sha(seq) != cursor.pair.SEQUENCE_EMULATOR:
        raise ValueError("runner or observer inputs changed")
    report = dict(status="generated-controls-pass", normal_qualification_sha256=args.qualification_sha256, inputs=hashes,
                  m68k_tools=build.M68K_SHA, emulator_sha256=sha(seq), baseline_cursors=cursors, authored=results)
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
