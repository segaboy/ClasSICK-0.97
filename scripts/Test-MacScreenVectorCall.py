#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Test whether changing the startup screen-size vector redirects the post-BlockMove call."""
import argparse
from importlib import import_module
import json
from pathlib import Path
import struct
from tempfile import TemporaryDirectory

from m68k_windows_toolchain import sha

boot = import_module("Test-BootHandoff")
labels = import_module("Test-StartupServiceLabels")
EMU = "9615e7142b3e5e78a71090302dac8d8b09c638d21881f0d7c81677d2e27228a6"
MANIFEST = "597b0ccc0a21b806bce683015f9a07f95f65e708086cab174555e3c1c3c8049e"
VECTOR = 0x810
ROM_BASE = 0x400000
PROLOGUE, FIRST, SECOND = 0xFD00, 0xFE00, 0xFE10


def make_test_rom(original, mac, slot, label):
    # Replace only our own reset routine's final JMP. Restore the entry SR
    # after seeding the one longword, then enter the disk at the normal PC.
    code = bytearray(original.read_bytes())
    tail = mac["line_a_pc"] - ROM_BASE - 6
    jump = struct.pack(">HI", 0x4EF9, 0x8002)
    if code[tail:tail + 6] != jump or mac["rom_used"] > PROLOGUE:
        raise ValueError("unexpected project ROM layout")
    setup = struct.pack(">HIHHH", 0x21FC, ROM_BASE + label, slot, 0x46FC, 0x2700) + jump
    code[tail:tail + 6] = struct.pack(">HI", 0x4EF9, ROM_BASE + PROLOGUE)
    code[PROLOGUE:PROLOGUE + len(setup)] = setup
    code[label:label + 6] = bytes.fromhex("4e72 2700 60fa")
    return code


def observe(exe, rom, disk, prefix, target):
    def stop(addresses, opts):
        row = boot.guest(exe, "mac128k", ["--rom", rom, "--floppy", disk, "--until-pc-sequence",
                         ":".join(map(str, addresses)), *opts])
        seq = row["pc_sequence"]
        if (row["status"] != "condition_met" or seq["addresses"] != addresses or
                seq["count"] != len(addresses) or row["pc"] != addresses[-1]):
            raise ValueError("expected ordered service return and call destination")
        return row

    before = stop(prefix, [])
    after = stop(prefix + [target], ["--mac-transfer-origin", str(before["cycles"])])
    origin = after["mac_transfer"]
    if (after["pc_sequence"]["cycles"][:-1] != before["pc_sequence"]["cycles"] or
            origin["from_cycle"] != before["cycles"] or origin["dropped"] or origin["kind"] != "jsr_indirect"):
        raise ValueError("missing or truncated indirect-call observation")
    # Only retain whether both halves of the public pointer were read in the
    # step immediately before the call. The RTE itself reads its stack frame.
    reads = [(r["address"], r["width"]) for r in origin["reads"] if r["step"] == origin["steps"] - 1]
    return dict(call=origin["kind"], steps=origin["steps"], preceding_screen_vector_read=reads == [(VECTOR, 2), (VECTOR + 2, 2)],
                target=target, return_cycle=before["cycles"], call_cycle=after["cycles"])


def run(args):
    exe, package, source = (p.resolve(strict=True) for p in (args.emulator, args.package, args.disk))
    manifest = package / "manifest.json"
    if sha(exe) != EMU or sha(manifest) != MANIFEST or boot.ROOT in source.parents or sha(source) != boot.SELECTED:
        raise ValueError("expected the qualified observer, package and external System Disk")
    build = json.loads(manifest.read_bytes())
    mac = build["mac"]
    rom = package / "disk-startup-mac128k.rom"
    rom_hash = build["artifacts"][rom.name]
    if sha(rom) != rom_hash:
        raise ValueError("unexpected normal Mac ROM")
    prefix = [mac[k] for k in ("block_move_pc", "block_move_return_pc", "service_return_pc")]
    out = args.output.resolve()
    boot.fresh(out)
    controls, selected, variants = {}, {}, {}
    with TemporaryDirectory(dir=out) as temp:
        temp = Path(temp)
        real, noise = temp / "uses-slot.raw", temp / "ignores-slot.raw"
        real.write_bytes(labels.fixture(bytes.fromhex("7000 a02e 2078 0810 4e90")))
        noise.write_bytes(labels.fixture(bytes.fromhex("7000 a02e 4ab8 0810 207c 00000000 4e90")))
        for name, slot, dest in (("normal", None, None), ("slot-A", VECTOR, FIRST),
                                 ("slot-B", VECTOR, SECOND), ("adjacent", VECTOR + 4, FIRST)):
            image = rom
            if slot is not None:
                image = temp / (name + ".rom")
                image.write_bytes(make_test_rom(rom, mac, slot, dest))
            target = ROM_BASE + dest if slot == VECTOR else 0
            variants[name] = sha(image)
            used = observe(exe, image, real, prefix, target)
            ignored = observe(exe, image, noise, prefix, 0)
            if not used["preceding_screen_vector_read"] or ignored["preceding_screen_vector_read"]:
                raise ValueError("authored control did not distinguish an unused read")
            controls[name] = dict(used=used, ignored=ignored)
            selected[name] = [observe(exe, image, source, prefix, target) for _ in range(3)]
            first = selected[name][0]
            if (not first["preceding_screen_vector_read"] or selected[name] != [first] * 3 or
                    sha(image) != variants[name] or sha(source) != boot.SELECTED):
                raise ValueError("original-disk cold runs or input identities differ")
    if sha(rom) != rom_hash or sha(manifest) != MANIFEST or sha(exe) != EMU:
        raise ValueError("runtime inputs changed during the trial")
    labels.write_json(out / "report.json", dict(controls=controls, selected=selected, variants=variants,
                      selected_sha256=boot.SELECTED, manifest_sha256=MANIFEST, emulator_sha256=EMU,
                      runner_sha256=sha(Path(__file__))))
    print("Original-disk calls matched all four ROM configurations")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("emulator", "package", "disk", "output"):
        parser.add_argument("--" + arg, type=Path, required=True)
    run(parser.parse_args())
