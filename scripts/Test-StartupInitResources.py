#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Qualify normal returning InitResources on authored disks, with an optional bounded System Disk trial."""
import argparse
from importlib import import_module
import json
from pathlib import Path
import struct
from tempfile import TemporaryDirectory

from m68k_windows_toolchain import sha

maps = import_module("Test-StartupResourceMap")
normal = import_module("Test-DiskStartupBuild")
service_observer = import_module("Test-ScreenSizeCaller")
cursor, build, boot = maps.cursor, maps.build, maps.boot
SOURCE = build.ROOT / "tests/startup-init-resources.S"
CASES = ("ordinary", "empty", "long-name", "patched", "missing", "malformed", "bad-references",
         "preload", "indirect", "read-error", "occupied", "unmounted")
SUCCESS = {"ordinary", "empty", "long-name", "patched"}
HEAP = 0xa69e
DIRTY = bytes.fromhex("6853a4fa") * 516
STACK = bytes.fromhex("6bb6 7643c0de")
HEADER = struct.pack(">4I", 256, maps.MAP_OFFSET, 7, maps.MAP_LENGTH)


def fixture(case, callers):
    disk, _ = maps.fixture(case)
    section = case if case in ("unmounted", "occupied", "patched") else "mounted"
    disk[510:1024] = callers[section][510:1024]
    # One type and one named ordinary resource. Its three-byte payload lies
    # outside the map. All handle and prefix sentinels belong to this fixture.
    raw = bytearray(maps.MAP_LENGTH)
    raw[:22] = bytes(range(1, 23))
    struct.pack_into(">HHHH", raw, 22, 0x20, 28, 30 if case == "empty" else 50,
                     0xffff if case == "empty" else 0)
    if case != "empty":
        struct.pack_into(">4sHH", raw, 30, b"OWN1", 0, 9 if case == "bad-references" else 10)
        attr = 4 if case == "preload" else 0x80 if case == "indirect" else 0
        struct.pack_into(">hHI", raw, 38, -7, 0, attr << 24)
        struct.pack_into(">I", raw, 46, 0x76351422)
        raw[50:55] = b"\x04Mine"
    raw[-4:] = b"\x03End"
    data = bytearray(2048)
    data[:16] = HEADER
    if case == "malformed":
        struct.pack_into(">I", data, 4, maps.FORK_LENGTH - 2)
    data[256:263] = b"\x00\x00\x00\x03ABC"
    data[maps.MAP_OFFSET:maps.MAP_OFFSET+len(raw)] = raw
    for i, lba in enumerate((24, 28)):
        disk[lba*512:(lba+2)*512] = data[1024*i:1024*(i+1)]
    return disk, raw


def global_fields(data):
    top, system, sys_ref, current_ref = struct.unpack_from(">IIHH", data)
    load, error = struct.unpack_from(">Hh", data, 14)
    return top, system, sys_ref, current_ref, load, error


def authored(exe, machine, runtime, floppy, layout, case, raw):
    pc = machine == "pc286"
    opts = ["--boot-drive", "hard-disk", "--hard-disk", runtime] if pc else ["--rom", runtime]
    opts += ["--floppy", floppy]
    base = 0x30000 if pc else 0
    ok = case in SUCCESS
    spans = [(0x9100, 36), (0x91f0, 1), (0xa50, 18), (0x77fa, 6), (HEAP, len(DIRTY))]
    if ok:
        spans.append((0x9400, len(raw)))
        opts += ["--until", f"{base+0x91f0}:1:172"]
    else:
        opts += ["--until-post", "0xd2"] if pc else ["--until-pc", str(layout["startup_stop_pc"])]
    if case == "read-error":
        opts += ["--fail-floppy-read", "0:1:14"] if pc else ["--mac-floppy-bad-checksum", "2:4"]
    if any(a+n > 0x10000 for a,n in spans):
        raise ValueError("test memory crossed its lower guest bank")
    for at, size in spans:
        opts += ["--inspect", f"{base+at}:{size}"]
    row = boot.guest(exe, machine, opts, 550000000)
    if row["status"] != "condition_met" or (not ok and (
            row["post"] != 0xd2 if pc else row["pc"] != layout["startup_stop_pc"])):
        raise ValueError(f"{machine}/{case} missed expected authored terminal ({row['status']})")
    fields = row["memory_ranges"]
    if len(fields) != len(spans) or any((r["address"],len(r["bytes"])) != (base+a,2*n)
                                        for r,(a,n) in zip(fields,spans)):
        raise ValueError("unexpected authored inspection range")
    transcript, guard, globals_, stack, heap, *copied = [bytes.fromhex(r["bytes"]) for r in fields]
    seen = global_fields(globals_)
    if ok:
        before, after, ref, neighbor, restored, handle, data, d0, io_result, eof, patch = struct.unpack(">IIHIIIIhhIH", transcript)
        if (not 0 < ref <= 32767 or before != after or before != 0x77fa or neighbor != 0x7643c0de
                or restored != 0x7800 or (d0, io_result, eof) != (0, 0, maps.FORK_LENGTH)
                or patch != (0x4321 if case == "patched" else 0)
                or guard != b"\xac" or seen != (handle, handle, ref, ref, 0xffff, 0)):
            raise ValueError(f"{machine}/{case} stack, globals or file access path differs: {seen} {transcript.hex()}")
        expected = bytearray(raw)
        expected[:16] = HEADER
        struct.pack_into(">IHH", expected, 16, 0, ref, 0xa0)
        if case != "empty":
            expected[46:50] = bytes(4)
        # Check both the caller's snapshot and the actual resident master and map.
        if (not HEAP <= handle <= HEAP+len(heap)-4 or not HEAP <= data <= HEAP+len(heap)-len(raw)
                or int.from_bytes(heap[handle-HEAP:handle-HEAP+4],"big") != data
                or heap[data-HEAP:data-HEAP+len(raw)] != expected or copied != [expected]):
            raise ValueError(f"{machine}/{case} indirect map contents differ")
    else:
        if (guard != b"\x5a" or transcript != struct.pack(">I", 0x77fa)+bytes(32) or stack != STACK
                or seen != (0x9680 if case == "occupied" else 0, 0, 0, 0, 0, 0) or heap != DIRTY):
            raise ValueError(f"{machine}/{case} modified authored state before refusal")
    count = 0
    if case == "read-error":
        count = row["floppy_read_failure"]["injected"] if pc else row["mac_floppy_checksum_fault"]["altered_nibbles"]
        if not count:
            raise ValueError(f"{machine} did not encounter the authored sector failure")
    return dict(outcome="returned" if ok else "refused", cycles=row["cycles"], injected_faults=count,
                returned_reference=ref if ok else None, fork_bytes=eof if ok else None)


def screen_manifest(directory, normal_record):
    path = directory/"a/manifest.json"
    record = json.loads(path.read_bytes())
    pc_sources = ["probes/pc286/screen-callback-globals.c" if p == "personality/system1/startup-globals.c" else p
                  for p in normal_record["pc_sources"]]
    if (record["profile"] != "disk-startup-screen-probe" or record["pc_sources"] != pc_sources or
            record["mac_sources"] != normal_record["mac_sources"] or record["mac"] != normal_record["mac"] or
            record["sources"] != build.source_hashes(pc_sources, normal_record["mac_sources"]) or
            record["artifacts"][build.ROM] != normal_record["artifacts"][build.ROM] or
            set(record["artifacts"]) != {build.ROM, build.INSTALLER} or
            sha(directory/"installed.img") != record["pc"]["installed_disk_sha256"] or
            record["pc"]["installed_disk_sha256"] == normal_record["pc"]["installed_disk_sha256"]):
        raise ValueError("unexpected returning-screen profile")
    for name, digest in {**record["artifacts"], "manifest.json": sha(path)}.items():
        if any(sha(directory/twin/name) != digest for twin in ("a", "b")):
            raise ValueError("returning-screen build twins differ")
    return record


def sequence(exe, machine, runtime, disk, layout):
    pc = machine == "pc286"
    args = ["--boot-drive", "hard-disk", "--hard-disk", runtime] if pc else ["--rom", runtime]
    args += ["--floppy", disk]
    names = (["init_resources_pc", "init_resources_publish_pc", "startup_step_pc", "startup_step_pc"]
             if pc else ["init_resources_pc", "init_resources_return_pc", "line_a_pc", "startup_stop_pc"])
    pcs = [layout[n] for n in names]
    limit = 550000000
    row = boot.guest(exe, machine, [*args, "--until-pc-sequence", ":".join(map(str,pcs))], limit)
    trace = row["pc_sequence"]
    n, cycles = trace["count"], trace["cycles"]
    if (trace["addresses"] != pcs or n != len(cycles) or not 0 <= n <= len(pcs) or
            any(b <= a for a,b in zip(cycles,cycles[1:])) or
            row["status"] not in ("condition_met", "cycle_limit", "halted", "machine_fault") or
            (row["status"] == "condition_met") != (n == len(pcs)) or (n == len(pcs) and row["pc"] != pcs[-1])):
        raise ValueError("unrecognized ordered observation")
    result = dict(checkpoints=names[:n], cycles=cycles, stop=row["status"])
    if pc:
        final = boot.guest(exe, machine, [*args, "--until-post", "0xd2"], limit)
        if final["status"] not in ("condition_met", "cycle_limit", "halted", "machine_fault"):
            raise ValueError("unrecognized 286 terminal")
        if final["status"] == "condition_met" and (final["post"] != 0xd2 or n and final["cycles"] <= cycles[-1]):
            raise ValueError("unexpected 286 terminal ordering")
        result.update(dispatcher_refusal=final["status"] == "condition_met", terminal=final["status"],
                      terminal_cycles=final["cycles"])
    return result


def service_checkpoint(rom, layout):
    # Locate the documented selector in our own linked gateway, after its
    # MOVEQ #0,D1 / MOVE.W (A0),D1. No addresses in the disk are examined.
    at = layout["line_a_pc"] - 0x400000
    window = rom.read_bytes()[at:at+96]
    sequence = bytes.fromhex("2041 7200 3210 54af0016 0801000b")
    if window.count(sequence) != 1:
        raise ValueError("unknown owned Line-A decoding sequence")
    return layout["line_a_pc"] + window.index(sequence) + 6


def following_service(exe, rom, disk, layout, checkpoint, catalog):
    pcs = [layout["init_resources_pc"], layout["init_resources_return_pc"], layout["line_a_pc"], checkpoint]
    row = boot.guest(exe, "mac128k", ["--rom", rom, "--floppy", disk, "--mac-cpu-state", "1",
                     "--until-pc-sequence", ":".join(map(str, pcs))], 550000000)
    trace = row["pc_sequence"]
    if (trace["addresses"] != pcs or trace["count"] != len(trace["cycles"]) or
            any(a >= b for a,b in zip(trace["cycles"],trace["cycles"][1:]))):
        raise ValueError("invalid service classification boundary")
    if row["status"] in ("halted", "machine_fault", "cycle_limit") and trace["count"] < 4:
        return "no-following-service-observed"
    if row["status"] != "condition_met" or trace["count"] != 4 or row["pc"] != checkpoint:
        raise ValueError("no qualified normal gateway snapshot")
    word = row["cpu"]["d"][1]
    if type(word) != int or not 0xa000 <= word <= 0xafff:
        raise ValueError("invalid decoded service field")
    if word & 0x800 and word & 0x200:
        return "unmatched"
    return catalog.get(word & (0x9ff if word & 0x800 else 0xff), "unmatched")


def service_trials(exe, rom, layout, disk, tmp, callers):
    checkpoint = service_checkpoint(rom, layout)
    catalog = maps.labels.catalog()
    # PBGetEOF predates these tests and is qualified by the normal fork-reference suite.
    catalog[0x11] = "PBGetEOF"
    fixtures = {}
    for name, tail in (("PBRead", "a002"), ("GetResource", "a9a0"), ("PBGetEOF", "a011"),
                       ("SetApplBase", "a057"), ("unmatched", "a9fc"), ("no-following-service-observed", "60fe")):
        logical, _ = fixture("ordinary", callers)
        code = maps.labels.mount_request() + bytes.fromhex("207c000080c0 227c00000ad8 7005 a02e"
                    " 558f a995 321f " + tail + " 60fe")
        logical[510:510+len(code)] = code
        control = tmp/"service-control.img"
        control.write_bytes(logical)
        if following_service(exe,rom,control,layout,checkpoint,catalog) != name:
            raise ValueError("published service control failed: "+name)
        fixtures[name] = sha(control)
    trials = [following_service(exe,rom,disk,layout,checkpoint,catalog) for _ in range(3)]
    if any(name != trials[0] for name in trials):
        raise ValueError("following published service did not repeat")
    return dict(controls=fixtures, selected=trials, observer_sha256=sha(exe))


def run(args):
    exe, seq, built = (p.resolve(strict=True) for p in (args.emulator, args.sequence_emulator, args.build))
    disk = args.disk.resolve(strict=True) if args.disk else None
    screen = args.screen_build.resolve(strict=True) if args.screen_build else None
    service_exe = args.service_observer.resolve(strict=True) if args.service_observer else None
    if service_exe and (not disk or sha(service_exe) != service_observer.WRITE_EMULATOR):
        raise ValueError("service classification requires the admitted observer and selected disk")
    if (screen and not disk) or sha(seq) != cursor.pair.SEQUENCE_EMULATOR:
        raise ValueError("the screen probe needs a disk; use the qualified sequence observer")
    record = cursor.pair.check_inputs(exe, built, args.qualification_sha256, disk)
    returning = screen_manifest(screen, record) if screen else None
    tools, identity = build.inspect(args.m68k_bin)
    if {k: v["sha256"] for k,v in identity["tools"].items()} != build.M68K_SHA:
        raise ValueError("unexpected guest caller assembler toolchain")
    out = args.output.resolve()
    boot.fresh(out)
    sources = [SOURCE, Path(__file__), build.ROOT/maps.labels.CATALOG, *(Path(m.__file__) for m in
               (normal, maps, maps.labels, maps.media, cursor, cursor.pair, cursor.screens, service_observer, build, boot))]
    hashes = {p.relative_to(build.ROOT).as_posix(): sha(p) for p in sources}
    results, selected, screen_controls = {}, {}, {}
    with TemporaryDirectory(dir=out) as directory:
        tmp = Path(directory)
        callers = normal.caller_disks(tools, tmp, SOURCE, ("mounted", "unmounted", "occupied", "patched"))
        raw, carrier = tmp/"fixture.raw", tmp/"carrier.img"
        rom, fixed = built/"a"/build.ROM, built/"installed.img"
        for case in CASES:
            logical, raw_map = fixture(case, callers)
            raw.write_bytes(logical)
            carrier.write_bytes(logical.ljust(1228800, b"\0"))
            trial = dict(mac_disk_sha256=sha(raw), pc_disk_sha256=sha(carrier))
            for machine, runtime, floppy, layout in (("mac128k", rom, raw, record["mac"]),
                                                    ("pc286", fixed, carrier, record["pc"])):
                trial[machine] = authored(seq, machine, runtime, floppy, layout, case, raw_map)
            if (sha(raw),sha(carrier)) != (trial["mac_disk_sha256"],trial["pc_disk_sha256"]):
                raise ValueError("authored media changed")
            results[case] = trial
        if screen:
            returning_mac = tmp/"returning.rom"
            returning_mac.write_bytes(cursor.screens.diagnostic(rom.read_bytes(), "preserve")[0])
            mac_hash = sha(returning_mac)
            # Establish what a real return and an early service refusal look
            # like at these exact native addresses before observing owner media.
            for case in ("ordinary", "preload"):
                logical, _ = fixture(case, callers)
                raw.write_bytes(logical)
                carrier.write_bytes(logical.ljust(1228800, b"\0"))
                for machine, runtime, floppy, layout, length in (
                        ("mac128k", returning_mac, raw, returning["mac"], 3),
                        ("pc286", screen/"installed.img", carrier, returning["pc"], 4)):
                    row = sequence(seq, machine, runtime, floppy, layout)
                    if len(row["checkpoints"]) != (length if case == "ordinary" else 1):
                        raise ValueError(f"{machine}/{case}: unqualified ordered InitResources observer")
                    screen_controls[f"{machine}-{case}"] = row
        if disk:
            carrier.write_bytes(maps.media.dc42_data(disk).ljust(1228800,b"\0"))
            transport = sha(carrier)
            targets = [("normal-mac", "mac128k", rom, disk, record["mac"]),
                       ("normal-pc", "pc286", fixed, carrier, record["pc"])]
            if screen:
                targets.extend([("screen-mac", "mac128k", returning_mac, disk, returning["mac"]),
                                ("screen-pc", "pc286", screen/"installed.img", carrier, returning["pc"])])
            for name, machine, runtime, floppy, layout in targets:
                rows = [sequence(seq,machine,runtime,floppy,layout) for _ in range(3)]
                if any(row != rows[0] for row in rows[1:]):
                    raise ValueError("cold selected trial did not repeat")
                selected[name] = rows
            if sha(carrier) != transport:
                raise ValueError("original disk carrier changed")
            if service_exe:
                classified = service_trials(service_exe, returning_mac if screen else rom,
                                            record["mac"], disk, tmp, callers)
            if screen and (sha(returning_mac) != mac_hash or returning != screen_manifest(screen, record)):
                raise ValueError("returning-screen input changed")
    cursor.pair.check_inputs(exe, built, args.qualification_sha256, disk)
    if any(sha(build.ROOT/name) != value for name,value in hashes.items()) or sha(seq) != cursor.pair.SEQUENCE_EMULATOR:
        raise ValueError("runner or observer inputs changed")
    report = dict(status="generated-controls-pass", normal_qualification_sha256=args.qualification_sha256,
                  normal_manifest_sha256=sha(built/"a/manifest.json"), rom_sha256=record["artifacts"][build.ROM],
                  installed_sha256=record["pc"]["installed_disk_sha256"], emulator_sha256=sha(seq),
                  m68k_tools=build.M68K_SHA, inputs=hashes, authored=results)
    if selected:
        report.update(selected_sha256=sha(disk), transport_sha256=transport, selected=selected)
        if screen:
            report.update(screen_mac_sha256=mac_hash, screen_installed_sha256=returning["pc"]["installed_disk_sha256"],
                          screen_manifest_sha256=sha(screen/"a/manifest.json"), screen_controls=screen_controls)
        if service_exe:
            if sha(service_exe) != service_observer.WRITE_EMULATOR:
                raise ValueError("service observer changed")
            report["following_service"] = dict(profile="screen-mac" if screen else "normal-mac", **classified)
    maps.labels.write_json(out/"report.json", report)
    print(f"{2*len(results)} authored cold boots passed; {sum(map(len,selected.values()))} selected trials recorded")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("build", "emulator", "sequence-emulator", "output", "m68k-bin"):
        parser.add_argument("--"+name, type=Path, required=True)
    parser.add_argument("--qualification-sha256", required=True, help="SHA-256 of normal twin-build report.json")
    parser.add_argument("--screen-build", type=Path, help="returning-screen twin-build directory with installed.img")
    parser.add_argument("--disk", type=Path, help="identified external System Disk (optional)")
    parser.add_argument("--service-observer", type=Path, help="classify the first Mac service after return (optional)")
    run(parser.parse_args())
