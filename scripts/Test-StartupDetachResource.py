#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Qualify the startup DetachResource on authored disks on both startup targets.

The authored callers reuse GetResource's mounted System-file fixture. The suite checks what the service must do (set
the map record's handle to NIL and keep the master pointer and the data, pop the handle argument, set ResErr to zero, make
the handle stop being a resource handle so that a second Detach or a Release of it fails with resNotFound, and let a
later GetResource load the resource again under a new handle) and what it must not (touch a handle that is not in the
resource map, whether NIL, allocated by NewHandle before or after GetResource has run, or detach when a RAM routine
owns the slot)."""
import argparse
from importlib import import_module
from pathlib import Path
import struct
from tempfile import TemporaryDirectory

from m68k_windows_toolchain import sha

gr = import_module("Test-StartupGetResource")
fonts = import_module("Test-StartupInitFonts")
ir, maps, normal, boot, build, cursor = fonts.ir, fonts.maps, fonts.normal, fonts.boot, fonts.build, fonts.cursor
SOURCE = build.ROOT / "tests/startup-detach-resource.S"
SECTIONS = ("detach", "after_release", "absent", "patched", "before_init", "service")
STEPS = 1        # startup_step_pc visits between the NewHandle and InitApplZone callbacks on the 286 (calibrated)
STEPS_AFTER = 1  # ... between the InitApplZone and A04F callbacks
STEPS_REL = 1    # ... between each of the A04F, ReleaseResource, GetResource and DetachResource callbacks
# my case -> GetResource's fixture case (the mounted System file with one 700-byte resource, ID -7, in the system heap)
CASES = {"detach": "present-sys", "after-release": "after-release", "not-resource": "absent", "patched": "patched",
         "before-init": "before-init"}
# Importing the InitFonts suite re-points the shared GetResource harness at InitFonts' cases, caller source and 'FONT'
# type, so this suite points it back at its own: the 'OWN1' -7 resource (system heap) that GetResource's fixture builds.
GR_CASES = {"present-sys": ("detach", gr.SYS, True, None), "absent": ("absent", gr.SYS, True, None),
            "patched": ("patched", gr.SYS, True, None), "before-init": ("before_init", gr.SYS, False, None),
            "after-release": ("after_release", gr.SYS, True, None)}
gr.CASES, gr.SOURCE, gr.SECTIONS, gr.TYPE, gr.ID = GR_CASES, SOURCE, SECTIONS, b"OWN1", -7
NEIGHBOR, BEFORE, AFTER = gr.NEIGHBOR, 0x77f8, 0x77fc   # sp at the trap and after it; N = $77fc after the neighbor push
SPANS = [("trace", 0x9200, 256), ("probes", 0x9180, 12), ("guard", 0x91f0, 1), ("globals", 0xa50, 18),
         ("heap", ir.HEAP, gr.HEAP_SPAN)]


def release_row(error, master, record):
    return struct.pack(">IIhIII", BEFORE, AFTER, error, master, record, NEIGHBOR) + bytes(32 - 22)


def expected(name, raw, system, ref, block):
    """(transcript, heap cursors after, heap bytes) for the named case; block is the resource's first block."""
    rows, grown, err, heap, copied = gr.expected("present-sys", raw, system, ref, (block, gr.APP_FIRST))
    hit = struct.pack(">IIIIhIII", *rows[0]) + bytes(2)
    heap = bytearray(heap)
    second = block + gr.BLOCK            # the block a reload takes
    poke = lambda at, value: heap.__setitem__(slice(at - ir.HEAP, at - ir.HEAP + 4), struct.pack(">I", value))
    reload = lambda: (heap.__setitem__(slice(second - ir.HEAP + 4, second - ir.HEAP + 4 + gr.LENGTH), gr.PAYLOAD),
                      poke(second, second + 4), poke(system + 4 + 46, second))
    again = struct.pack(">IIIIhIII", rows[0][0], rows[0][1], second, NEIGHBOR, 0, second + 4, second, system) + bytes(2)
    if name == "detach":
        # slot 3 is the reload; slot 4 releases the old (detached) handle; slot 5 releases the new one.
        poke(system + 4 + 46, 0)
        reload()
        poke(second, 0)                  # the new handle is released at the end
        trace = (hit + release_row(0, block + 4, 0) + release_row(gr.NOT_FOUND, block + 4, 0) + again +
                 release_row(gr.NOT_FOUND, block + 4, second) + release_row(0, 0, second))
        cursors = (second + gr.BLOCK, gr.APP_FIRST)
    elif name == "after-release":
        poke(block, 0)
        poke(system + 4 + 46, 0)
        reload()
        trace = hit + release_row(0, 0, block) + release_row(0, 0, 0) + again
        cursors = (second + gr.BLOCK, gr.APP_FIRST)
    elif name == "not-resource":
        handle = gr.APP_FIRST
        trace = (release_row(gr.NOT_FOUND, 0, 0) + release_row(gr.NOT_FOUND, handle + 4, 0) + hit +
                 release_row(gr.NOT_FOUND, handle + 4, block))
        cursors = (block + gr.BLOCK, gr.APP_FIRST + 12)
    else:
        poke(system + 4 + 46, 0)
        trace = hit + release_row(0, block + 4, block) + release_row(0, block + 4, 0) + struct.pack(">H", 1) + bytes(30)
        cursors = (block + gr.BLOCK, gr.APP_FIRST)
    return trace + bytes(256 - len(trace)), cursors, bytes(heap)


def authored(exe, machine, runtime, floppy, layout, name, raw):
    pc = machine == "pc286"
    base = 0x30000 if pc else 0
    returns = name != "before-init"
    opts = ["--boot-drive", "hard-disk", "--hard-disk", runtime] if pc else ["--rom", runtime]
    opts += ["--floppy", floppy]
    opts += ["--until", f"{base + 0x91f0}:1:172"] if returns else (
        ["--until-post", "0xd2"] if pc else ["--until-pc", str(layout["startup_stop_pc"])])
    for _, at, size in SPANS:
        opts += ["--inspect", f"{base + at}:{size}"]
    row = boot.guest(exe, machine, opts, 550000000)
    fields = row["memory_ranges"]
    if len(fields) != len(SPANS) or any((r["address"], len(r["bytes"])) != (base + at, 2 * n) for r, (_, at, n) in zip(fields, SPANS)):
        raise ValueError("unexpected authored inspection range")
    seen = {k: bytes.fromhex(r["bytes"]) for r, (k, _, _) in zip(fields, SPANS)}
    if row["status"] != "condition_met" or seen["guard"] != (b"\xac" if returns else b"\x5a"):
        raise ValueError(f"{machine}/{name}: wrong terminal ({row['status']}) or guard {seen['guard']!r}")
    top, system, ref, current, load, error = ir.global_fields(seen["globals"])
    if not returns:
        # No InitResources, so no map: the refused call changes nothing but the caller's own pre-trap record.
        if (top, system, ref, current, load, error) != (0,) * 6:
            raise ValueError(f"{machine}/{name}: map globals changed without InitResources")
        heap = bytes(ir.DIRTY + bytes(gr.HEAP_SPAN - len(ir.DIRTY)))
        if (seen["trace"] != struct.pack(">I", BEFORE) + bytes(252) or seen["heap"] != heap or any(seen["probes"])):
            raise ValueError(f"{machine}/{name}: a refused DetachResource changed guest state")
        return dict(cycles=row["cycles"]), seen
    if not (top == system and 0 < ref <= 32767 and ref == current and load == 0xffff):
        raise ValueError(f"{machine}/{name}: InitResources state differs")
    # The block address is the first GetResource's result: slot 0x9100 for two cases, 0x9140 for not-resource.
    at = 64 if name == "not-resource" else 0
    block = struct.unpack_from(">I", seen["trace"], at + 8)[0]
    if block % 2 or block < system + 4 + len(raw):
        raise ValueError(f"{machine}/{name}: the resource block is out of place: {block:x}")
    trace, cursors, heap = expected(name, raw, system, ref, block)
    if seen["trace"] != trace:
        raise ValueError(f"{machine}/{name}: transcript differs:\n {seen['trace'].hex()}\n {trace.hex()}")
    if struct.unpack(">IIhh", seen["probes"]) != cursors + (0, 0):
        raise ValueError(f"{machine}/{name}: heap cursors differ: {seen['probes'].hex()} != {cursors}")
    if seen["heap"] != heap:
        raise ValueError(f"{machine}/{name}: system heap differs from the model")
    return dict(cycles=row["cycles"]), seen


def sequence(exe, machine, runtime, disk, layout):
    pc = machine == "pc286"
    args = ["--boot-drive", "hard-disk", "--hard-disk", runtime] if pc else ["--rom", runtime]
    args += ["--floppy", disk]
    names = (["sys_error_pc"] + ["startup_step_pc"] * 4 + ["new_ptr_pc"] + ["startup_step_pc"] * STEPS + ["new_ptr_pc"] +
             ["startup_step_pc"] * STEPS_AFTER + ["new_ptr_pc"] + ["startup_step_pc"] * STEPS_REL + ["get_resource_pc"] +
             ["startup_step_pc"] * STEPS_REL + ["get_resource_pc"] + ["startup_step_pc"] * STEPS_REL + ["get_resource_pc"]
             if pc else
             ["sys_error_pc", "sys_error_return_pc", "line_a_pc", "open_pc", "close_pc", "new_handle_sys_clear_pc",
              "init_appl_zone_pc", "rdrvr_install_pc", "release_resource_pc", "get_resource_pc", "detach_resource_pc",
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


def as_detach_resource(layout):
    """Present the DetachResource checkpoints under the names the InitFonts observer helpers read: the gateway entry of
    the A992 trap itself, then its stub, so that the next gateway entry is the request that follows it."""
    return {**layout, "init_fonts_pc": layout["line_a_pc"], "init_fonts_return_pc": layout["detach_resource_pc"]}


def controls(service_exe, rom, layout, callers, tmp):
    """Authored disks that call DetachResource and then run a known trap word: the observation must read it."""
    checkpoint = ir.service_checkpoint(rom, layout)
    placeholder, seen = bytes.fromhex("a9a0 60fe"), {}
    code = bytes(callers["service"])[510:1024]
    if code.count(placeholder) != 1:
        raise ValueError("unexpected service control caller")
    for tail in ("a000", "a002", "a8fe", "a912", "a9a0", "a722", "60fe"):
        logical, _ = gr.fixture("present-sys", callers)       # the mounted System file, then this caller's code
        logical[510:1024] = code.replace(placeholder, bytes.fromhex(tail + " 60fe"))
        disk = tmp / "service-control.img"
        disk.write_bytes(bytes(logical))
        got = fonts.following_word(service_exe, rom, disk, as_detach_resource(layout), checkpoint)
        want = "none" if tail == "60fe" else tail.upper()
        if got != want:
            raise ValueError(f"published DetachResource service control failed: {tail}: {got}")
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
              (SOURCE, Path(__file__), Path(gr.__file__), Path(fonts.__file__), *(Path(m.__file__) for m in (ir, normal, maps, maps.labels, maps.media, cursor,
                                                                                         cursor.pair, build, boot, ir.service_observer)))}
    results, selected = {}, {}
    with TemporaryDirectory(dir=out) as directory:
        tmp = Path(directory)
        callers = normal.caller_disks(tools, tmp, SOURCE, SECTIONS)
        floppy, carrier = tmp / "fixture.raw", tmp / "carrier.img"
        rom, fixed = built / "a" / build.ROM, built / "installed.img"
        for name, case in CASES.items():
            logical, raw = gr.fixture(case, callers)
            floppy.write_bytes(logical)
            carrier.write_bytes(logical.ljust(1228800, b"\0"))
            digests, trial, views = (sha(floppy), sha(carrier)), {}, {}
            for machine, runtime, media, layout in (("mac128k", rom, floppy, record_["mac"]), ("pc286", fixed, carrier, record_["pc"])):
                trial[machine], views[machine] = authored(seq, machine, runtime, media, layout, name, raw)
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
            followed = [fonts.following_word(service_exe, rom, disk, as_detach_resource(record_["mac"]), checkpoint) for _ in range(3)]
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
