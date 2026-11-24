#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Check the disk-supplied System filename before and after BlockMove on both targets."""
import argparse
from importlib import import_module
import json
from pathlib import Path
from tempfile import TemporaryDirectory

from m68k_windows_toolchain import sha

handoff = import_module("Test-BootHandoff")
labels = import_module("Test-StartupServiceLabels")
media = import_module("Test-MfsVolumeMedia")
pair = import_module("Test-StartupServiceBoundary")
MANIFEST = "597b0ccc0a21b806bce683015f9a07f95f65e708086cab174555e3c1c3c8049e"
SYSTEM_NAME = 0xAD8


def measure(exe, manifest, rom, fixed, floppy, carrier, expected):
    result = {}
    for machine in ("mac128k", "pc286"):
        native = machine == "pc286"
        image = ["--boot-drive", "hard-disk", "--hard-disk", fixed, "--floppy", carrier] if native else ["--rom", rom, "--floppy", floppy]
        layout = manifest["pc" if native else "mac"]
        # The native dispatcher can resume only after the service returned.
        sequence = [layout["block_move_pc"]]
        end = [layout["startup_step_pc"]] if native else [layout["block_move_return_pc"], layout["service_return_pc"]]
        address = (0x30000 if native else 0) + SYSTEM_NAME
        matched = []
        for pcs in (sequence, sequence + end):
            opts = image + ["--until-pc-sequence", ":".join(map(str, pcs)), "--inspect", f"{address}:16"]
            if not native and len(pcs) == 1:
                opts += ["--mac-cpu-state", "1"]
            row = handoff.guest(exe, machine, opts, 250000000 if native else 16000000)
            if row["status"] != "condition_met" or row["pc_sequence"]["count"] != len(pcs) or row["pc"] != pcs[-1]:
                raise ValueError("did not observe the requested service boundary")
            view = row["memory"]
            if view["address"] != address or len(view["bytes"]) != 32:
                raise ValueError("unexpected System filename observation")
            matched.append(bytes.fromhex(view["bytes"]) == expected)
            if not native and len(pcs) == 1:
                cpu = row["cpu"]
                result["mac_copied_boot_name_field"] = cpu["a"][:2] == [0x800A, SYSTEM_NAME] and cpu["d"][0] == 16
        result[machine] = dict(before=matched[0], after=matched[1])
    return result


def run(args):
    exe, package, fixed, disk = (p.resolve(strict=True) for p in (args.emulator, args.package, args.installed, args.disk))
    manifest = package / "manifest.json"
    if sha(exe) != pair.SEQUENCE_EMULATOR or sha(manifest) != MANIFEST:
        raise ValueError("unqualified emulator or manifest")
    layout = json.loads(manifest.read_bytes())
    rom = package / pair.builder.ROM
    identities = {exe: pair.SEQUENCE_EMULATOR, manifest: MANIFEST, rom: layout["artifacts"][rom.name],
                  fixed: layout["pc"]["installed_disk_sha256"], disk: handoff.SELECTED}
    if handoff.ROOT in disk.parents or any(sha(p) != h for p, h in identities.items()):
        raise ValueError("unexpected external media or product identity")
    out = args.output.resolve()
    handoff.fresh(out)
    with TemporaryDirectory(dir=out) as temp:
        fixture, carrier = (Path(temp) / name for name in ("authored.raw", "transport.img"))
        controls = {}
        for name, src, good in (("system-name", 0x800A, True), ("different-field", 0x801A, False)):
            # The independent names contain 15 characters so an incomplete
            # copy cannot pass merely by matching the count and a short prefix.
            code = bytes.fromhex("207c") + src.to_bytes(4, "big") + bytes.fromhex("227c00000ad8 7010 a02e 60fe")
            logical = labels.fixture(code)
            logical[10:26] = b"\x0fOneSystemFile01"
            logical[26:42] = b"\x0fOneSystemFile02"
            fixture.write_bytes(logical)
            carrier.write_bytes(logical.ljust(1228800, b"\0"))
            observed = measure(exe, layout, rom, fixed, fixture, carrier, logical[10:26])
            wanted = dict(before=False, after=good)
            if observed != dict(mac_copied_boot_name_field=good, mac128k=wanted, pc286=wanted):
                raise ValueError(f"authored {name} field check failed")
            controls[name] = observed
        logical = media.dc42_data(disk)
        expected = logical[10:26]
        if not 0 < expected[0] <= 15:
            raise ValueError("selected boot header does not name a System file")
        carrier.write_bytes(logical.ljust(1228800, b"\0"))
        carrier_hash = sha(carrier)
        selected = [measure(exe, layout, rom, fixed, disk, carrier, expected) for _ in range(3)]
        if any(trial != controls["system-name"] for trial in selected):
            raise ValueError("selected disk did not copy the boot-header System filename on both targets")
        if sha(carrier) != carrier_hash:
            raise ValueError("read-only transport changed during replay")
    if any(sha(p) != h for p, h in identities.items()):
        raise ValueError("inputs changed during the trial")
    labels.write_json(out / "report.json", dict(controls=controls, selected=selected, runner_sha256=sha(Path(__file__)),
                      emulator_sha256=identities[exe], manifest_sha256=MANIFEST, installed_sha256=identities[fixed],
                      rom_sha256=identities[rom], selected_sha256=identities[disk]))
    print(selected[0])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for option in ("emulator", "package", "installed", "disk", "output"):
        parser.add_argument("--" + option, type=Path, required=True)
    run(parser.parse_args())
