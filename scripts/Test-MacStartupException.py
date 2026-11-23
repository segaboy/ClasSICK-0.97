#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Identify the CPU exception at the November 23 Mac ROM's shared stop."""
import argparse
from importlib import import_module
import json
from pathlib import Path
import struct
from tempfile import TemporaryDirectory

from m68k_windows_toolchain import sha

observer = import_module("Test-BootHandoff")
labels = import_module("Test-StartupServiceLabels")
EMU_SHA = "03e611545c3ece7c98a66a6dd3a1014a93fde675f94a8f03523c6a2130bed6cb"
MANIFEST_SHA = "37a5f20faf9fa7f23e513ddbd4665c8e1f4f8d697756def9ec02b8dac5c6eac9"
BASELINE_SHA = "f46697f886ee54af1d0b2b86ea68bb2adc0ba14a82db63d4054e1ab9ab679b10"
ROM = "disk-startup-mac128k.rom"


def observe(exe, rom, disk, sequence):
    row = observer.guest(exe, "mac128k", ["--rom", rom, "--floppy", disk,
                         "--mac-exception-vector", "1", "--until-pc-sequence", ":".join(map(str, sequence))])
    trace = row["pc_sequence"]
    cycles = trace["cycles"]
    if (trace["addresses"] != sequence or type(trace["count"]) != int or trace["count"] != len(cycles)
            or len(cycles) > len(sequence) or any(type(c) != int or not 0 <= c <= 16000000 for c in cycles)
            or any(a >= b for a, b in zip(cycles, cycles[1:]))):
        raise ValueError("invalid ordered boundary result")
    if row["status"] == "cycle_limit" and len(cycles) < len(sequence):
        return None
    if row["status"] != "condition_met" or len(cycles) != len(sequence) or row["pc"] != sequence[-1]:
        raise ValueError("unexpected stop during exception trial")
    state = row["mac_exception"]
    count, last, entry = (state[key] for key in ("count", "last_vector", "entry_vector"))
    if (type(count) != int or not 0 <= count <= 16000000 or (count == 0) != (last is None)
            or any(v is not None and (type(v) != int or not 2 <= v <= 255) for v in (last, entry))
            or (entry is not None and entry != last)):
        raise ValueError("invalid synchronous vector observation")
    return dict(cycles=cycles, count=count, last_vector=last, entry_vector=entry)


def controls(exe, rom, work, prefix, stop):
    # Each authored caller invokes BlockMove with a zero count. The final
    # transfer varies even though each route reaches the same ROM address.
    jump = struct.pack(">HI", 0x4ef9, stop)
    cases = [("direct", jump, 0, 10, None), ("illegal", bytes.fromhex("4afc"), 1, 4, 4),
             ("line-f", bytes.fromhex("f000"), 1, 11, 11),
             ("trap-5", bytes.fromhex("4e45"), 1, 37, 37),
             ("second-line-a", bytes.fromhex("a002"), 1, 10, None)]
    results = {}
    for name, tail, delta, last, entry in cases:
        disk = work / "authored.img"
        disk.write_bytes(labels.fixture(bytes.fromhex("7000 a02e") + tail))
        digest = sha(disk)
        before = observe(exe, rom, disk, prefix)
        after = observe(exe, rom, disk, prefix + [stop])
        if (not before or not after or before["cycles"] != after["cycles"][:-1] or
                (before["count"], before["last_vector"], before["entry_vector"]) != (1, 10, None) or
                (after["count"] - before["count"], after["last_vector"], after["entry_vector"]) != (delta, last, entry)
                or observe(exe, rom, disk, prefix + [0, stop]) is not None or sha(disk) != digest):
            raise ValueError(f"authored {name} failed to distinguish its route to the common stop")
        results[name] = dict(fixture_sha256=digest, before=before, stop=after)
    # At boot the vector table begins at zero. Make execution there
    # deterministic in this control without replacing the Line-A/F vectors.
    disk.write_bytes(labels.fixture(bytes.fromhex("7000 a02e 207c00000000 30bcf000 4ed0")))
    digest = sha(disk)
    zero = observe(exe, rom, disk, prefix + [0, stop])
    if (not zero or (zero["count"], zero["entry_vector"]) != (2, 11) or sha(disk) != digest):
        raise ValueError("authored zero-address control missed vector 11 after PC zero")
    results["zero-then-line-f"] = dict(fixture_sha256=digest, stop=zero)
    return results


def run(args):
    exe, package, baseline = (p.resolve(strict=True) for p in (args.emulator, args.package, args.baseline))
    manifest = package / "manifest.json"
    rom = package / ROM
    if sha(exe) != EMU_SHA or sha(manifest) != MANIFEST_SHA or sha(baseline) != BASELINE_SHA:
        raise ValueError("observer, development package or prior trial differs")
    build = json.loads(manifest.read_bytes())
    expected_rom = build["artifacts"][ROM]
    if sha(rom) != expected_rom:
        raise ValueError("Mac ROM differs from the qualified package")
    mac = build["mac"]
    prefix = [mac[k] for k in ("block_move_pc", "block_move_return_pc", "service_return_pc")]
    stop = mac["startup_stop_pc"]
    out = args.output.resolve()
    observer.fresh(out)
    with TemporaryDirectory(dir=out) as temp:
        checked = controls(exe, rom, Path(temp), prefix, stop)
    report = dict(status="generated-controls-pass", controls=checked, emulator_sha256=EMU_SHA,
                  rom_sha256=expected_rom, manifest_sha256=MANIFEST_SHA, baseline_sha256=BASELINE_SHA,
                  runner_sha256=sha(Path(__file__)))
    if args.disk:
        disk = args.disk.resolve(strict=True)
        if observer.ROOT in disk.parents or sha(disk) != observer.SELECTED:
            raise ValueError("expected the external owner-selected System Disk")
        prior = json.loads(baseline.read_bytes())["selected"][0]
        expected_cycles = prior["block_move_sequence"]["cycles"] + [prior["mac"]["linked_entries"]["startup_stop_pc"]["cycles"]]
        trials = []
        for _ in range(3):
            before = observe(exe, rom, disk, prefix)
            after = observe(exe, rom, disk, prefix + [stop])
            via_zero = observe(exe, rom, disk, prefix + [0, stop])
            if (not before or not after or after["cycles"] != expected_cycles or
                    before["cycles"] != after["cycles"][:-1] or after["count"] < before["count"]):
                raise ValueError("ordered boundaries differ from the qualified original-disk run")
            if via_zero and (via_zero["cycles"][:-2] + via_zero["cycles"][-1:] != after["cycles"] or
                             any(via_zero[k] != after[k] for k in ("count", "last_vector", "entry_vector"))):
                raise ValueError("zero-address replay disagrees with the common-stop replay")
            trials.append(dict(return_from_block_move=before, stop=after, via_zero=via_zero))
        if any(trial != trials[0] for trial in trials[1:]) or sha(disk) != observer.SELECTED:
            raise ValueError("cold observations or selected media differ")
        report.update(status="bounded-observation", selected_sha256=observer.SELECTED, selected=trials)
    if sha(rom) != expected_rom or sha(exe) != EMU_SHA or sha(manifest) != MANIFEST_SHA or sha(baseline) != BASELINE_SHA:
        raise ValueError("inputs changed during observation")
    labels.write_json(out / "report.json", report)
    print(report["status"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("emulator", "package", "baseline", "output"):
        parser.add_argument("--" + key, required=True, type=Path)
    parser.add_argument("--disk", type=Path, help="also run three trials on the selected external disk")
    run(parser.parse_args())
