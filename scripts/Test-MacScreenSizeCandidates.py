#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Compare hypothetical screen-size results on diagnostic copies of our own Mac ROM."""
import argparse
from importlib import import_module
import json
from pathlib import Path
import struct
from tempfile import TemporaryDirectory

from m68k_windows_toolchain import sha

handoff = import_module("Test-BootHandoff")
labels = import_module("Test-StartupServiceLabels")
EMU = "9615e7142b3e5e78a71090302dac8d8b09c638d21881f0d7c81677d2e27228a6"
ROM = "de892365523c63d5f162b3f168db5104717d9dfccc59552eff9f28130d4a30f7"
MANIFEST = "597b0ccc0a21b806bce683015f9a07f95f65e708086cab174555e3c1c3c8049e"
BASE = 0x400000
INSTALL, CALLBACK, VALUES = BASE + 0xf000, BASE + 0xf040, BASE + 0xf080
RECORD = BASE + 0xf100
RECT = struct.pack(">4H", 0, 0, 342, 512)
BITMAP = struct.pack(">IH", 0x1a700, 64) + RECT
POINT = 342 << 16 | 512
INIT_D0, INIT_D1, INIT_A0 = 0x13579bdf, 0x2468ace0, 0x9100
CASES = {
    "preserve": (0, (), b""),
    "d0-point": (1, (POINT,), b""),
    "d0-frame-bytes": (1, (342 * 64,), b""),
    "d0-width-d1-height": (3, (512, 342), b""),
    "d0-rect-pointer": (1, (RECORD,), RECT),
    "a0-rect-pointer": (0x100, (RECORD,), RECT),
    "d0-bitmap-pointer": (1, (RECORD,), BITMAP),
    "a0-bitmap-pointer": (0x100, (RECORD,), BITMAP),
}


def diagnostic(image, name):
    jump = struct.pack(">HI", 0x4ef9, 0x8002)
    if image.count(jump) != 1 or image[INSTALL-BASE:] != b"\xff" * (len(image) - (INSTALL-BASE)):
        raise ValueError("unknown owned ROM handoff or padding")
    data = bytearray(image)
    offset = image.index(jump)
    data[offset:offset+6] = struct.pack(">HI", 0x4ef9, INSTALL)
    # This runs only in disposable diagnostics. The normal handoff ends with
    # SR=$2700. Restore it after placing a real callable address in the slot.
    setter = struct.pack(">HIH", 0x21fc, CALLBACK, 0x810) + bytes.fromhex("46fc2700") + jump
    data[INSTALL-BASE:INSTALL-BASE+len(setter)] = setter
    mask, values, record = CASES[name]
    # MOVEM from our constants preserves the original condition codes.
    body = struct.pack(">HHI", 0x4cf9, mask, VALUES) if mask else b""
    endpoint = CALLBACK + len(body)
    body += bytes.fromhex("4e75")
    data[CALLBACK-BASE:CALLBACK-BASE+len(body)] = body
    for i, value in enumerate(values):
        struct.pack_into(">I", data, VALUES-BASE + 4*i, value)
    data[RECORD-BASE:RECORD-BASE+len(record)] = record
    return data, endpoint


def stop(exe, rom, disk, sequence, extra=()):
    row = handoff.guest(exe, "mac128k", ["--rom", rom, "--floppy", disk,
                        "--until-pc-sequence", ":".join(map(str, sequence)), *extra])
    trace = row.get("pc_sequence", {})
    if trace.get("addresses") != sequence or len(trace["cycles"]) != trace["count"]:
        raise ValueError("invalid checkpoint sequence")
    if row["status"] == "cycle_limit" and trace["count"] < len(sequence):
        return None
    if row["status"] != "condition_met" or trace["count"] != len(sequence) or row["pc"] != sequence[-1]:
        raise ValueError("unexpected diagnostic stop")
    return row


def control(exe, rom, disk, name, endpoint):
    mask, values, record = CASES[name]
    # Distinct register sentinels and an actual JSR through the RAM slot.
    code = struct.pack(">HIHIHI", 0x203c, INIT_D0, 0x223c, INIT_D1, 0x207c, INIT_A0)
    code += bytes.fromhex("26780810 4e93")  # MOVEA.L $810,A3 / JSR (A3)
    if record:
        # Load the supplied result pointer into A1 and read its final width
        # word into a distinct D2. An A0 result never aliases the D0 test.
        code += bytes.fromhex("2248") if mask == 0x100 else bytes.fromhex("2240")
        code += struct.pack(">HH", 0x3429, len(record)-2)
    elif mask == 3:
        # Rebuild a Point in D2 from separate height and width words.
        code += bytes.fromhex("3401 4842 3400")
    elif mask == 1:
        code += bytes.fromhex("2400")  # Consume packed Point or byte count.
    done = 0x8000 + 510 + len(code)
    disk.write_bytes(labels.fixture(code + bytes.fromhex("60fe")))
    before = stop(exe, rom, disk, [CALLBACK], ["--mac-cpu-state", "1"])
    before_return = stop(exe, rom, disk, [endpoint])
    after = stop(exe, rom, disk, [endpoint, done], [
        "--mac-cpu-state", "1", "--mac-transfer-origin", str(before_return["cycles"])])
    state = after["cpu"]
    expected = dict(zip((i for i in range(16) if mask & (1 << i)), values))
    if ([state["d"][0], state["d"][1], state["a"][0], state["a"][7]] !=
        [expected.get(0, INIT_D0), expected.get(1, INIT_D1), expected.get(8, INIT_A0), before["cpu"]["a"][7]+4]):
        raise ValueError("authored result or RTS stack mismatch: "+name)
    reads = after["mac_transfer"]
    observed = [r["address"] - RECORD for r in reads["reads"] if RECORD <= r["address"] < RECORD+14]
    expected_d2 = 512 if record else POINT if mask == 3 else values[0] if mask else 0
    if (reads["dropped"] or observed != ([len(record)-2] if record else []) or state["d"][2] != expected_d2):
        raise ValueError("authored geometry read did not match its candidate: "+name)
    return dict(fixture_sha256=sha(disk), record_read_offsets=observed)


def selected(exe, rom, disk, endpoint, layout):
    prefix = [layout["block_move_return_pc"], layout["service_return_pc"], endpoint]
    ret = stop(exe, rom, disk, prefix)
    if not ret:
        raise ValueError("diagnostic did not reach its callback return after BlockMove")
    start = ret["pc_sequence"]["cycles"][-1]
    results = {}
    caller_state = None
    for key in ("line_a_pc", "startup_stop_pc"):
        extra = ["--mac-transfer-origin", str(start), "--mac-exception-vector", "1"]
        if key == "line_a_pc":
            extra += ["--mac-cpu-state", "1"]
        row = stop(exe, rom, disk, prefix + [layout[key]], extra)
        if row is None:
            results[key] = None
            continue
        trace = row["mac_transfer"]
        if key == "line_a_pc":
            # Keep values transient. Report register names that differ from
            # the transparent-callback case at this same project ROM boundary.
            caller_state = {f"{reg}{idx}": val for reg in ("d", "a") for idx, val in enumerate(row["cpu"][reg])}
        # Export reads of the self-authored diagnostic record only. A truncated
        # window can establish that a reported offset was read, not the converse.
        results[key] = dict(elapsed_cycles=row["cycles"] - start, steps=trace["steps"],
                            dropped=trace["dropped"], entry_vector=row["mac_exception"]["entry_vector"],
                            record_offsets=[r["address"]-RECORD for r in trace["reads"]
                                            if RECORD <= r["address"] < RECORD+len(BITMAP)])
    return results, caller_state


def run(args):
    package, exe = [p.resolve(strict=True) for p in (args.package, args.emulator)]
    original = package / "disk-startup-mac128k.rom"
    manifest = package / "manifest.json"
    if (sha(original), sha(manifest), sha(exe)) != (ROM, MANIFEST, EMU):
        raise ValueError("unexpected image, manifest or observer")
    disk = args.disk.resolve(strict=True) if args.disk else None
    if disk and (handoff.ROOT in disk.parents or sha(disk) != handoff.SELECTED):
        raise ValueError("unexpected external selected disk")
    out = args.output.resolve()
    handoff.fresh(out)
    layout = json.loads(manifest.read_bytes())["mac"]
    cases = {}
    with TemporaryDirectory(dir=out) as temp:
        work = Path(temp)
        # Qualify every result with an authored caller before using the disk.
        for name in CASES:
            data, endpoint = diagnostic(original.read_bytes(), name)
            path = work / (name + ".rom")
            path.write_bytes(data)
            checks = control(exe, path, work/"authored.raw", name, endpoint)
            cases[name] = dict(rom_sha256=sha(path), callback_return=endpoint, control=checks)
        if disk:
            baseline = None
            for name, case in cases.items():
                path = work / (name + ".rom")
                one = selected(exe, path, disk, case["callback_return"], layout)
                repeat = selected(exe, path, disk, case["callback_return"], layout)
                if one != repeat or sha(path) != case["rom_sha256"]:
                    raise ValueError("diagnostic cold starts disagree: "+name)
                rows, state = one
                if name == "preserve":
                    baseline = state
                if baseline is None or state is None:
                    raise ValueError("candidate did not reach the comparable Line-A entry")
                rows["changed_registers_at_next_line_a"] = [reg for reg in baseline if baseline[reg] != state[reg]]
                case["selected"] = rows
    if sha(original) != ROM or sha(manifest) != MANIFEST or sha(exe) != EMU or (disk and sha(disk) != handoff.SELECTED):
        raise ValueError("input changed during diagnostic run")
    labels.write_json(out/"report.json", dict(scope="diagnostic screen size candidates", cases=cases,
        emulator_sha256=EMU, baseline_rom_sha256=ROM, manifest_sha256=MANIFEST,
        selected_sha256=handoff.SELECTED if disk else None, runner_sha256=sha(Path(__file__))))
    print("passed",len(cases),"authored callers", "and selected cold replays" if disk else "")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("package","emulator","output"):
        parser.add_argument("--"+arg, type=Path, required=True)
    parser.add_argument("--disk", type=Path)
    run(parser.parse_args())
