#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Observe PBOpen entry, fnfErr and resumption on an identified original disk."""
import argparse
from importlib import import_module
import json
from pathlib import Path
from tempfile import TemporaryDirectory

from m68k_windows_toolchain import sha

pair = import_module("Test-StartupServiceBoundary")
labels = import_module("Test-StartupServiceLabels")
screens = import_module("Test-MacScreenSizeCandidates")
media = import_module("Test-MfsVolumeMedia")
build, boot = pair.builder, pair.observer
PC_REPORT_IMAGES = {
    "4daf25555860785e2c0fe0a2ecc8937de7c79cbd9fbb485e8080bf57d9189bd3",
    "257776648c597ad55d40370f6cfc51e3c2c7943c55a4f97dc432fb2852848261",
}


def pc_terminal(exe, runtime, floppy):
    # Fields in the native dispatcher's report at POST D2 on the pinned image:
    # CPU status, service-called flag, service status, public service number
    # and Toolbox flag. The observation excludes the instruction and guest PB.
    fields = ((0x1ffc2, 1), (0x1ffca, 2), (0x1ffcc, 1), (0x1ffd0, 4))
    options = ["--boot-drive", "hard-disk", "--hard-disk", runtime, "--floppy", floppy, "--until-post", "0xd2"]
    for address, width in fields:
        options.extend(["--inspect", f"{address}:{width}"])
    row = boot.guest(exe, "pc286", options, 600000000)
    records = row.get("memory_ranges", [])
    if (row["status"] != "condition_met" or row["post"] != 0xd2 or row["cs"] != 0x1000 or
            len(records) != len(fields)):
        raise ValueError("286 dispatcher terminal was not observed")
    for record, (address, width) in zip(records, fields):
        if record["address"] != address or len(record["bytes"]) != 2*width:
            raise ValueError("286 report field extent differs")
    status, called, service, decoded = (bytes.fromhex(record["bytes"]) for record in records)
    name = "unmatched"
    if status == b"\x06" and called == b"\0\0" and service == b"\x06":
        number = int.from_bytes(decoded[:2], "little")
        toolbox = int.from_bytes(decoded[2:], "little")
        if toolbox == 1:
            name = {0x195: "InitResources", 0x06e: "InitGraf"}.get(number, "unmatched")
    elif status == b"\x04" and called == b"\0\0":
        name = "unsupported-instruction"
    elif status == b"\x06" and called == b"\x01\0" and service == b"\0" and decoded == bytes(4):
        name = "PBOpen-refusal"
    return {"category": name, "cycles": row["cycles"]}


def observe(exe, machine, runtime, floppy, symbols, expected):
    pc = machine == "pc286"
    args = ["--boot-drive", "hard-disk", "--hard-disk", runtime] if pc else ["--rom", runtime]
    keys = ("open_pc", "open_not_found_pc", "startup_step_pc" if pc else "service_return_pc")
    pcs = [symbols[k] for k in keys]
    if len(set(pcs)) != len(pcs):
        raise ValueError("open checkpoints overlap")
    row = boot.guest(exe, machine, [*args, "--floppy", floppy, "--until-pc-sequence",
                     ":".join(map(str, pcs))], 450000000 if pc else 96000000)
    trace = row["pc_sequence"]
    cycles = trace["cycles"]
    if (trace["addresses"] != pcs or trace["count"] != expected or len(cycles) != expected or
            any(a >= b for a, b in zip(cycles, cycles[1:])) or
            row["status"] not in ("cycle_limit", "machine_fault", "halted", "condition_met") or
            (row["status"] == "condition_met") != (expected == len(pcs)) or
            (expected == len(pcs) and row["pc"] != pcs[-1])):
        raise ValueError(f"{machine} expected {expected} open checkpoints, got {trace['count']} ({row['status']})")
    return {"checkpoints": expected, "cycles": cycles, "stop": row["status"]}


def run(args):
    exe, seq, disk, package, diag = (p.resolve(strict=True) for p in
        (args.emulator, args.sequence_emulator, args.disk, args.qualification, args.probe))
    normal = pair.check_inputs(exe, package, args.qualification_sha256, disk)
    manifest = diag / "a" / "manifest.json"
    probe = json.loads(manifest.read_bytes())
    pc_image = sha(diag/"installed.img")
    alternate = ["probes/pc286/screen-callback-globals.c" if p == "personality/system1/startup-globals.c"
                 else p for p in normal["pc_sources"]]
    if (sha(seq) != pair.SEQUENCE_EMULATOR or probe["profile"] != "disk-startup-screen-probe" or
            probe["pc_sources"] != alternate or probe["sources"] != build.source_hashes(alternate) or
            probe["mac_sources"] != normal["mac_sources"] or probe["mac"] != normal["mac"] or
            set(probe["artifacts"]) != {build.ROM, build.INSTALLER} or
            probe["artifacts"][build.ROM] != normal["artifacts"][build.ROM] or
            probe["pc"]["installed_disk_sha256"] == normal["pc"]["installed_disk_sha256"] or
            pc_image not in PC_REPORT_IMAGES or probe["pc"]["installed_disk_sha256"] != pc_image):
        raise ValueError("screen callback build, observer or installed diagnostic differs")
    for name, digest in {**probe["artifacts"], "manifest.json": sha(manifest)}.items():
        if any(sha(diag/twin/name) != digest for twin in ("a", "b")):
            raise ValueError("diagnostic build twins differ")
    out = args.output.resolve()
    boot.fresh(out)
    checks = {}
    with TemporaryDirectory(dir=out) as tmp:
        temp = Path(tmp)
        mac, returning = package/"a"/build.ROM, temp/"returning.rom"
        returning.write_bytes(screens.diagnostic(mac.read_bytes(), "preserve")[0])
        paths = {"mac128k": (mac, returning), "pc286": (package/"installed.img", diag/"installed.img")}
        identities = {p: sha(p) for runtimes in paths.values() for p in runtimes}
        fixed = paths["pc286"][1]
        carrier = temp/"transport.img"
        terminal_controls = {}
        for expected, code in (("InitResources", "a995"), ("InitGraf", "a86e"),
                               ("unsupported-instruction", "4a48 a995"), ("PBOpen-refusal", "207c00000001 a000")):
            carrier.write_bytes(labels.fixture(bytes.fromhex(code)).ljust(1228800, b"\0"))
            result = pc_terminal(exe, fixed, carrier)
            if result["category"] != expected:
                raise ValueError(f"286 terminal control failed for {expected}")
            terminal_controls[expected] = result
        # This 68k caller requires -43 in D0 and ioResult before its next trap.
        absent = labels.fixture(labels.missing_then_read(), with_volume=True)
        present = bytearray(absent)
        present[5*512+50:5*512+55] = b"\x03aBc\x00"
        for name, logical in (("present", present), ("absent", absent), ("selected", media.dc42_data(disk))):
            raw, carrier = temp/"control.raw", temp/"transport.img"
            floppy = disk if name == "selected" else raw
            if floppy == raw:
                raw.write_bytes(logical)
            carrier.write_bytes(logical.ljust(1228800, b"\0"))
            transport = sha(carrier)
            for machine, runtimes in paths.items():
                pc = machine == "pc286"
                for i, runtime in enumerate(runtimes):
                    config = "returning" if i else "normal"
                    expected = 1 if name == "present" else 0 if name == "selected" and not i else 3
                    symbols = (probe if i else normal)["pc" if pc else "mac"]
                    rows = [observe(seq, machine, runtime, carrier if pc else floppy, symbols, expected)
                            for _ in range(3 if name == "selected" else 1)]
                    if any(row != rows[0] for row in rows[1:]):
                        raise ValueError(f"{name} {machine} {config} failed to repeat")
                    checks[f"{name}-{machine}-{config}"] = rows
            if name == "selected":
                terminal_trials = [pc_terminal(exe, fixed, carrier) for _ in range(3)]
                resumed = checks["selected-pc286-returning"][0]["cycles"][-1]
                if (terminal_trials.count(terminal_trials[0]) != 3 or terminal_trials[0]["category"] != "InitResources" or
                        terminal_trials[0]["cycles"] <= resumed):
                    raise ValueError("286 next service after PBOpen did not repeat")
            if sha(carrier) != transport:
                raise ValueError("transport changed")
        if any(sha(p) != digest for p, digest in identities.items()):
            raise ValueError("runtime changed")
    pair.check_inputs(exe, package, args.qualification_sha256, disk)
    labels.write_json(out/"report.json", dict(status="bounded-observation", checks=checks,
        selected_sha256=sha(disk), sequence_observer_sha256=sha(seq), runner_sha256=sha(Path(__file__)),
        qualification_sha256=args.qualification_sha256, probe_manifest_sha256=sha(manifest),
        mac_probe_sha256=identities[returning], pc_probe_sha256=pc_image,
        pc_terminal_observer_sha256=sha(exe), pc_terminal_controls=terminal_controls, pc_terminal_trials=terminal_trials))
    print("Paired PBOpen controls and original-disk trials passed")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for option in ("emulator", "sequence-emulator", "qualification", "probe", "disk", "output"):
        parser.add_argument("--"+option, type=Path, required=True)
    parser.add_argument("--qualification-sha256", required=True)
    run(parser.parse_args())
