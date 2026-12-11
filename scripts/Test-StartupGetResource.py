#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Qualify GetResource on authored disks on both startup targets."""
import argparse
from importlib import import_module
from pathlib import Path
import struct
from tempfile import TemporaryDirectory

from m68k_windows_toolchain import sha

ir = import_module("Test-StartupInitResources")
maps, normal, boot, build, cursor = ir.maps, ir.normal, ir.boot, ir.build, ir.cursor
SOURCE = build.ROOT / "tests/startup-get-resource.S"
LENGTH, ID, TYPE = 700, -7, b"OWN1"            # LENGTH must equal PayloadLength in the caller
PAYLOAD = bytes((i * 7 + 3) & 255 for i in range(LENGTH))
# The shared fixture's map starts at fork byte 982, so InitResources already reads every sector of the fork. The
# late-read case alone moves the map to the second allocation block, which leaves fork bytes 512..1023 (LBA 25)
# for the payload pass: a read error there can only surface after InitResources has succeeded.
LATE_MAP_OFFSET, LATE_FORK_LENGTH, ENTRY_LENGTH_AT = 1100, 1700, 5 * 512 + 34


def header(name):
    return struct.pack(">4I", 256, LATE_MAP_OFFSET if name == "late-read-error" else maps.MAP_OFFSET, 4 + LENGTH, maps.MAP_LENGTH)


BEFORE, AFTER, NEIGHBOR, NOT_FOUND, MEM_FULL = 0x77f2, 0x77f8, 0x7643c0de, -192, -108
BLOCK, SYS, HEAP_SPAN, APP_FIRST = 4 + LENGTH, 0x40, 4096, 0x10080
# name: (caller section, resource attributes, returns to the caller, sector failed on the payload pass)
CASES = {"absent": ("absent", SYS, True, None), "present-sys": ("present", SYS, True, None),
         "present-app": ("present", 0, True, None), "no-memory": ("nomem", 0, True, None),
         "patched": ("patched", SYS, True, None), "late-read-error": ("present", SYS, False, 25),
         "malformed-length": ("present", SYS, False, None), "corrupt-handle": ("corrupt", SYS, False, None),
         "before-init": ("before_init", SYS, False, None)}
SECTIONS = ("present", "absent", "nomem", "corrupt", "before_init", "patched")
SPANS = [("trace", 0x9100, 128), ("probes", 0x9180, 12), ("guard", 0x91f0, 1), ("globals", 0xa50, 18),
         ("heap", ir.HEAP, HEAP_SPAN), ("payload", 0x9400, LENGTH)]


def fault(machine, lba):
    # 1.2 MB carrier: 15 sectors, two heads. Mac 400K: 12 sectors per track below track 16.
    if machine == "pc286":
        return ["--fail-floppy-read", f"{lba // 30}:{lba % 30 // 15}:{lba % 15 + 1}"]
    return ["--mac-floppy-bad-checksum", f"{lba // 12}:{lba % 12}"]


assert fault("pc286", 28) == ["--fail-floppy-read", "0:1:14"] and fault("mac128k", 28) == ["--mac-floppy-bad-checksum", "2:4"]


def fixture(name, callers):
    section, attr, _, _ = CASES[name]
    disk, _ = maps.fixture("ordinary")
    disk[510:1024] = callers[section][510:1024]
    raw = bytearray(maps.MAP_LENGTH)           # the InitResources suite's map, with this resource's attributes
    raw[:22] = bytes(range(1, 23))
    struct.pack_into(">HHHH", raw, 22, 0x20, 28, 50, 0)
    struct.pack_into(">4sHH", raw, 30, TYPE, 0, 10)
    struct.pack_into(">hHI", raw, 38, ID, 0, attr << 24)
    struct.pack_into(">I", raw, 46, 0x76351422)
    raw[50:55] = b"\x04Mine"
    raw[-4:] = b"\x03End"
    if 260 + LENGTH > maps.MAP_OFFSET:
        raise ValueError("payload no longer fits before the authored map")
    data = bytearray(2048)
    data[:16] = header(name)
    data[256:260] = struct.pack(">I", LENGTH + 1000 if name == "malformed-length" else LENGTH)
    data[260:260 + LENGTH] = PAYLOAD
    at = LATE_MAP_OFFSET if name == "late-read-error" else maps.MAP_OFFSET
    data[at:at + len(raw)] = raw
    if name == "late-read-error":              # the System file's logical length must now cover the moved map
        struct.pack_into(">I", disk, ENTRY_LENGTH_AT, LATE_FORK_LENGTH)
    for i, lba in enumerate((24, 28)):
        disk[lba * 512:(lba + 2) * 512] = data[1024 * i:1024 * (i + 1)]
    return disk, raw


def expected(name, raw, system, ref, cursors):
    """The caller's four transcript records, the probes, ResErr and the system heap after the named case."""
    section, attr, returns, _ = CASES[name]
    c0, a0 = cursors
    block = {"present-sys": c0, "present-app": a0, "patched": c0}.get(name)
    hit = (BEFORE, AFTER, block, NEIGHBOR, 0, (block or 0) + 4, block or 0, system)
    miss = lambda err, rec=0: (BEFORE, AFTER, 0, NEIGHBOR, err, 0, rec, system)
    rows = {"present-sys": [hit] * 2, "present-app": [hit] * 2, "absent": [miss(NOT_FOUND)] * 2,
            "no-memory": [miss(MEM_FULL)] * 2, "patched": [miss(0), hit]}.get(name)
    if rows is None:                                          # refusal: only the pre-trap sp was recorded
        rows = [(BEFORE, 0, 0, 0, 0, 0, 0, 0)] if returns is False else []
    err = rows[-1][4] if returns else 0
    grown = ((c0 + BLOCK) if block == c0 else c0, (a0 + BLOCK) if block == a0 else a0, 0, 0)
    heap = bytearray(ir.DIRTY + bytes(HEAP_SPAN - len(ir.DIRTY)))
    if section != "before_init":
        data = system + 4
        mapped = bytearray(raw)
        mapped[:16] = header(name)
        struct.pack_into(">IHH", mapped, 16, 0, ref, 0xa0)
        mapped[46:50] = struct.pack(">I", {"corrupt-handle": 0x00010001}.get(name, block or 0))
        heap[system - ir.HEAP:system - ir.HEAP + 4] = struct.pack(">I", data)
        heap[data - ir.HEAP:data - ir.HEAP + len(raw)] = mapped
        if block == c0:
            at = block - ir.HEAP
            heap[at:at + 4] = struct.pack(">I", block + 4)
            heap[at + 4:at + 4 + LENGTH] = PAYLOAD
    return rows + [(0,) * 8] * (4 - len(rows)), grown, err, bytes(heap), block is not None and name != "no-memory"


def verify(name, machine, row, seen, raw, layout, cursors):
    section, attr, returns, late = CASES[name]
    terminal = row["status"] == "condition_met" and (returns or (row["post"] == 0xd2 if machine == "pc286"
                                                                  else row["pc"] == layout["startup_stop_pc"]))
    if not terminal or seen["guard"] != (b"\xac" if returns else b"\x5a"):
        raise ValueError(f"{machine}/{name}: wrong terminal ({row['status']}) or guard {seen['guard']!r}")
    top, system, ref, current, load, error = ir.global_fields(seen["globals"])
    if section == "before_init":
        if (top, system, ref, current, load, error) != (0,) * 6:
            raise ValueError(f"{machine}/{name}: map globals changed without InitResources")
    elif not (top == system and 0 < ref <= 32767 and ref == current and load == 0xffff):
        raise ValueError(f"{machine}/{name}: InitResources state differs: {top:x} {system:x} {ref} {current} {load:x}")
    if name == "absent" and cursors is None:                  # the baseline cursors come from the run that allocates nothing
        c0, a0, e1, e2 = struct.unpack(">IIhh", seen["probes"])
        if not (c0 % 2 == 0 and c0 >= system + 4 + len(raw) and a0 == APP_FIRST and (e1, e2) == (0, 0)):
            raise ValueError(f"{machine}/{name}: unexpected baseline cursors {c0:x} {a0:x}")
        cursors = (c0, a0)
    rows, grown, err, heap, copied = expected(name, raw, system, ref, cursors)
    got = [struct.unpack_from(">IIIIhIII", seen["trace"], 32 * i) for i in range(4)]
    if got != rows or error != err:
        raise ValueError(f"{machine}/{name}: transcript or ResErr differs: {got} {error} != {rows} {err}")
    if returns and struct.unpack(">IIhh", seen["probes"]) != grown:
        raise ValueError(f"{machine}/{name}: heap cursors differ: {seen['probes'].hex()} != {grown}")
    if seen["heap"] != heap:                                  # includes a free block and map no failed call may touch
        raise ValueError(f"{machine}/{name}: system heap differs from the model")
    if copied and seen["payload"] != PAYLOAD or (not copied and any(seen["payload"])):
        raise ValueError(f"{machine}/{name}: payload read through the handle differs")
    return cursors


def reaches(exe, machine, runtime, floppy, pc, late):
    args = ["--boot-drive", "hard-disk", "--hard-disk", runtime] if machine == "pc286" else ["--rom", runtime]
    row = boot.guest(exe, machine, [*args, "--floppy", floppy, "--until-pc", str(pc), *(fault(machine, late) if late else [])],
                     550000000)
    return row["status"] == "condition_met"


def authored(exe, machine, runtime, floppy, layout, name, raw, cursors):
    pc = machine == "pc286"
    _, _, returns, late = CASES[name]
    base = 0x30000 if pc else 0
    opts = ["--boot-drive", "hard-disk", "--hard-disk", runtime] if pc else ["--rom", runtime]
    opts += ["--floppy", floppy]
    opts += ["--until", f"{base + 0x91f0}:1:172"] if returns else (
        ["--until-post", "0xd2"] if pc else ["--until-pc", str(layout["startup_stop_pc"])])
    opts += fault(machine, late) if late else []
    if any(at + size > 0x10000 for _, at, size in SPANS):
        raise ValueError("test memory crossed its lower guest bank")
    for _, at, size in SPANS:
        opts += ["--inspect", f"{base + at}:{size}"]
    row = boot.guest(exe, machine, opts, 550000000)
    fields = row["memory_ranges"]
    if len(fields) != len(SPANS) or any((r["address"], len(r["bytes"])) != (base + at, 2 * n) for r, (_, at, n) in zip(fields, SPANS)):
        raise ValueError("unexpected authored inspection range")
    seen = {k: bytes.fromhex(r["bytes"]) for r, (k, _, _) in zip(fields, SPANS)}
    cursors = verify(name, machine, row, seen, raw, layout, cursors)
    if late:
        count = row["floppy_read_failure"]["injected"] if pc else row["mac_floppy_checksum_fault"]["altered_nibbles"]
        if not count:
            raise ValueError(f"{machine}/{name}: the payload-pass sector was never read")
    # Publication is a separate step after every read: it must be unreachable when a read fails,
    # and reachable (a live symbol) when the lookup succeeds.
    if name in ("late-read-error", "present-sys") and reaches(exe, machine, runtime, floppy, layout["get_resource_publish_pc"],
                                                              late) != (name == "present-sys"):
        raise ValueError(f"{machine}/{name}: publish step reachability is wrong")
    return dict(cycles=row["cycles"]), seen, cursors


def remap(layout):
    """Present the GetResource checkpoints under the names the frozen InitResources helpers read."""
    names = {"init_resources_pc": "get_resource_pc", "init_resources_return_pc": "get_resource_return_pc",
             "init_resources_publish_pc": "get_resource_publish_pc"}
    return {**layout, **{old: layout[new] for old, new in names.items() if new in layout}}


def sequence(exe, machine, runtime, disk, layout):
    row = ir.sequence(exe, machine, runtime, disk, remap(layout))
    row["checkpoints"] = [n.replace("init_resources", "get_resource") for n in row["checkpoints"]]
    return row


def controls(service_exe, rom, layout, tmp):
    """Published controls: which service does the Mac request after a GetResource that returns?"""
    checkpoint, catalog = ir.service_checkpoint(rom, layout), maps.labels.catalog()
    catalog[0x11] = "PBGetEOF"
    call = "598f 2f3c4f574e31 3f3cfff9 a9a0 588f"        # Handle result, 'OWN1', -7, GetResource, pop the Handle
    seen = {}
    for name, tail in (("PBRead", "a002"), ("GetResource", "a9a0"), ("PBGetEOF", "a011"), ("SetApplBase", "a057"),
                       ("unmatched", "a9fc"), ("no-following-service-observed", "60fe")):
        logical, _ = ir.fixture("ordinary", {"mounted": bytes(1024)})
        code = maps.labels.mount_request() + bytes.fromhex("207c000080c0 227c00000ad8 7005 a02e 558f a995 321f "
                                                         + call + tail + " 60fe")
        logical[510:510 + len(code)] = code
        control = tmp / "service-control.img"
        control.write_bytes(logical)
        if ir.following_service(service_exe, rom, control, remap(layout), checkpoint, catalog) != name:
            raise ValueError("published GetResource service control failed: " + name)
        seen[name] = sha(control)
    return seen, checkpoint, catalog


def request(service_exe, seq, rom, disk, layout):
    """Read-only, Mac only: the (type, ID) on the stack at the first GetResource gateway.
    Frame at the stub entry: return PC (4), ID (2), type (4), Handle result (4)."""
    args = ["--rom", rom, "--floppy", disk, "--until-pc", str(layout["get_resource_pc"])]
    state = boot.guest(service_exe, "mac128k", [*args, "--mac-cpu-state", "1"], 550000000)
    if state["status"] != "condition_met":
        return dict(reached=False, status=state["status"])
    sp = state["cpu"]["a"][7]
    row = boot.guest(seq, "mac128k", [*args, "--inspect", f"{sp}:14"], 550000000)
    seen = row.get("memory_ranges") or [row["memory"]]       # one --inspect reports "memory", several "memory_ranges"
    frame = bytes.fromhex(seen[0]["bytes"])
    return dict(reached=True, type=frame[6:10].decode("latin-1"), id=struct.unpack(">h", frame[4:6])[0])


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
              (SOURCE, Path(__file__), *(Path(m.__file__) for m in (ir, normal, maps, maps.labels, maps.media, cursor,
                                                                    cursor.pair, build, boot, ir.service_observer)))}
    results, cursors, selected = {}, {}, {}
    with TemporaryDirectory(dir=out) as directory:
        tmp = Path(directory)
        callers = normal.caller_disks(tools, tmp, SOURCE, SECTIONS)
        floppy, carrier = tmp / "fixture.raw", tmp / "carrier.img"
        rom, fixed = built / "a" / build.ROM, built / "installed.img"
        for name in CASES:                                    # "absent" runs first and fixes the baseline cursors
            logical, raw = fixture(name, callers)
            floppy.write_bytes(logical)
            carrier.write_bytes(logical.ljust(1228800, b"\0"))
            digests, trial, views = (sha(floppy), sha(carrier)), {}, {}
            for machine, runtime, media, layout in (("mac128k", rom, floppy, record["mac"]), ("pc286", fixed, carrier, record["pc"])):
                trial[machine], views[machine], cursors[machine] = authored(
                    seq, machine, runtime, media, layout, name, raw, cursors.get(machine))
            if views["mac128k"] != views["pc286"]:
                raise ValueError(f"{name}: the two targets left different guest-visible state")
            if (sha(floppy), sha(carrier)) != digests:
                raise ValueError("authored media changed")
            results[name] = trial
        if disk:
            # The argument observation is first proved on an authored disk whose request is known.
            logical, _ = fixture("present-sys", callers)
            floppy.write_bytes(logical)
            if request(service_exe, seq, rom, floppy, record["mac"]) != dict(reached=True, type="OWN1", id=ID):
                raise ValueError("the argument observation failed on its authored control")
            carrier.write_bytes(maps.media.dc42_data(disk).ljust(1228800, b"\0"))
            transport = sha(carrier)
            for name, machine, runtime, media, layout in (("mac", "mac128k", rom, disk, record["mac"]),
                                                          ("pc", "pc286", fixed, carrier, record["pc"])):
                rows = [sequence(seq, machine, runtime, media, layout) for _ in range(3)]
                if any(row != rows[0] for row in rows[1:]):
                    raise ValueError("cold selected trial did not repeat")
                selected[name] = rows
            asked = [request(service_exe, seq, rom, disk, record["mac"]) for _ in range(3)]
            sealed, checkpoint, catalog = controls(service_exe, rom, record["mac"], tmp)
            followed = [ir.following_service(service_exe, rom, disk, remap(record["mac"]), checkpoint, catalog) for _ in range(3)]
            if any(r != asked[0] for r in asked) or any(f != followed[0] for f in followed) or sha(carrier) != transport:
                raise ValueError("selected observation did not repeat, or the original disk carrier changed")
            selected.update(request=asked[0], following_service=followed[0], controls=sealed)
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
