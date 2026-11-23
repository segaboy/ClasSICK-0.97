#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Observe only the guest PC and reported status at POST D2 on one pinned installed runtime."""
import argparse
from importlib import import_module
import json
from pathlib import Path
from tempfile import TemporaryDirectory

handoff = import_module("Test-BootHandoff")
cold = import_module("Test-DiskStartupBuild")
sha = handoff.sha
INSTALLED = "86b7f95f1b95090a1f773bdd9a055ea45be58e2cc21bd087cbb1e12f1a38caa8"
CPU_PC = 0x18090
REPORT_STATUS = 0x1ffc2
STATUS = {1:"argument", 2:"address", 3:"mode", 4:"unsupported-instruction", 5:"service", 6:"policy"}


def observe(exe, installed, source):
    row = handoff.guest(exe, "pc286", ["--boot-drive", "hard-disk", "--hard-disk", installed,
        "--floppy", source, "--until-post", "0xd2", "--inspect", f"{CPU_PC}:4",
        "--inspect", f"{REPORT_STATUS}:1"], 250000000)
    if row.get("status") != "condition_met" or row.get("post") != 0xd2 or row.get("cs") != 0x1000:
        raise ValueError("installed runtime did not reach POST D2")
    ranges = row.get("memory_ranges", [])
    if len(ranges) != 2:
        raise ValueError("invalid report ranges")
    values = []
    for record, address, width in zip(ranges, (CPU_PC, REPORT_STATUS), (4, 1)):
        if record["address"] != address or len(record["bytes"]) != 2*width:
            raise ValueError("incorrect observation width or address")
        values.append(int.from_bytes(bytes.fromhex(record["bytes"]), "little"))
    pc, status = values
    if pc > 0xffffff or pc & 1 or status not in STATUS:
        raise ValueError("invalid final instruction boundary")
    return dict(guest_pc=pc, interpreter_status=STATUS[status])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("emulator", "installed", "disk", "output"):
        parser.add_argument("--"+name, type=Path, required=True)
    args = parser.parse_args()
    out = args.output.resolve()
    if sha(args.installed) != INSTALLED or sha(args.emulator) != cold.EMULATOR:
        raise ValueError("unsupported installed runtime or emulator")
    if handoff.ROOT in args.disk.resolve().parents or sha(args.disk) != handoff.SELECTED:
        raise ValueError("requires the identified external System Disk")
    handoff.fresh(out)
    controls = []
    with TemporaryDirectory(dir=out) as temp:
        carrier = Path(temp)/"transport.img"
        # Each authored disk branches to $81FE and stores its marker before
        # the declared failure. A NOP in the mode case gives a distinct PC.
        for instruction, pc, status in (("4a48",0x8206,"unsupported-instruction"),
                ("a800",0x8206,"policy"), ("4e71 027c dfff",0x8208,"mode")):
            carrier.write_bytes(cold.refusal_disk(instruction).ljust(1228800,b"\0"))
            observed = observe(args.emulator, args.installed, carrier)
            if observed != dict(guest_pc=pc, interpreter_status=status):
                raise ValueError("generated terminal control differed")
            controls.append(observed)
        logical = import_module("Test-MfsVolumeMedia").dc42_data(args.disk)
        carrier.write_bytes(logical.ljust(1228800,b"\0"))
        carrier_sha = sha(carrier)
        trials = [observe(args.emulator,args.installed,carrier) for _ in range(3)]
        if trials.count(trials[0]) != 3 or sha(carrier) != carrier_sha:
            raise ValueError("selected results or transport identity changed")
    if sha(args.disk) != handoff.SELECTED or sha(args.installed) != INSTALLED or sha(args.emulator) != cold.EMULATOR:
        raise ValueError("one or more inputs changed")
    report = dict(generated=controls, selected=trials, selected_sha256=handoff.SELECTED,
                  installed_sha256=INSTALLED, emulator_sha256=cold.EMULATOR, runner_sha256=sha(Path(__file__)))
    (out/"report.json").write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")
    print(json.dumps(trials[0]))


if __name__ == "__main__":
    main()
