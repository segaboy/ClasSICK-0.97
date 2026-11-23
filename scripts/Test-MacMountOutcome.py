#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Identify the first completed native PBMountVol request using named ROM terminals."""
import argparse
from importlib import import_module
import json
from pathlib import Path
import struct
from tempfile import TemporaryDirectory

from m68k_windows_toolchain import sha

labels = import_module("Test-StartupServiceLabels")
ROOT = labels.ROOT
EMU_SHA = "20c4e0e49372554e43c1409704ff51b54aca7f285cb93685dc5bb6c808905569"
ASM = "probes/mac128k/startup-mount-outcome.S"
ROM = "mount-outcomes.rom"
NAMES = ("noErr", "ioErr", "paramErr", "volOnLinErr", "nsDrvErr", "noMacDskErr",
         "badMDBErr", "memFullErr", "contractFault", "unknown")
ABSENT = "no-qualified-mount-return"


def inputs():
    return {**labels.inputs(ASM), Path(__file__).relative_to(ROOT).as_posix(): sha(Path(__file__))}


def build(tools, out):
    image, symbols = labels.link_diagnostic(tools, out, ASM, ["-Wl,--wrap=cs_mac_mount_request"])
    base = 0x400000
    start, end = symbols["cs_mac_mount_vol"], symbols["cs_mac_mount_vol_success"]
    jsr = struct.pack(">HI", 0x4eb9, symbols["__wrap_cs_mac_mount_request"])
    sites = [addr for addr in range(start, end, 2) if image[addr-base:addr-base+6] == jsr]
    if len(sites) != 1:
        raise ValueError("expected one mount helper call site in the normal ROM routine")
    trace = [start, sites[0], symbols["__wrap_cs_mac_mount_request"],
             symbols["cs_mac_mount_request"], symbols["cs_diag_mount_return"]]
    terminals = {n: symbols["cs_diag_mount_"+n] for n in NAMES}
    pcs = trace + list(terminals.values())
    if (len(image) != symbols["__rom_end"]-base or len(image) > 65536 or len(set(pcs)) != len(pcs) or
            any(pc & 1 or not base+0x104 <= pc < symbols["__rom_code_end"] for pc in pcs) or
            any(image[pc-base:pc-base+2] != b"\x60\xfe" for pc in terminals.values()) or
            struct.unpack_from(">I", image, 40)[0] != symbols["cs_mac_startup_line_a"]):
        raise ValueError("unexpected diagnostic vectors or terminal layout")
    (out/ROM).write_bytes(image.ljust(65536, b"\xff"))
    return dict(trace=trace, terminals=terminals, rom_sha256=sha(out/ROM))


def observe(exe, rom, disk, layout, fault=(), trace=None):
    path = layout["trace"] if trace is None else trace
    status, pc = labels.bounded(exe, rom, disk, [*fault, "--until-pc-sequence", ":".join(map(str, path))], True)
    if status != "condition_met" or pc != path[-1]:
        return ABSENT
    status, pc = labels.bounded(exe, rom, disk, fault)
    for name, entry in layout["terminals"].items():
        if status == "cycle_limit" and entry == pc:
            return name
    raise ValueError("qualified return did not reach an allowlisted terminal")


def controls(layout):
    def mount(drive=1, pb=0x9300):
        return struct.pack(">HIHHHHH", 0x207c, pb, 0x317c, drive, 22, 0xa00f, 0x60fe)
    def jump(address):
        return struct.pack(">HI", 0x4ef9, address)
    yield "mounted", labels.fixture(mount(), True), "noErr", (), False
    yield "unformatted", labels.fixture(mount()), "noMacDskErr", (), False
    damaged = labels.fixture(mount(), True)
    struct.pack_into(">I", damaged, 1024+20, 0)
    yield "damaged-mdb", damaged, "badMDBErr", (), False
    yield "unreadable", labels.fixture(mount(), True), "ioErr", ("--mac-floppy-bad-checksum", "0:2"), False
    yield "zero-drive", labels.fixture(mount(0)), "paramErr", (), False
    yield "other-drive", labels.fixture(mount(2)), "nsDrvErr", (), False
    yield "odd-pb", labels.fixture(bytes.fromhex("207c00009301 a00f 60fe")), "contractFault", (), False
    allocate = bytes.fromhex("203c00005f80 a51e")
    yield "full-system-heap", labels.fixture(allocate+mount(), True), "memFullErr", (), False
    # Pre-mount with a direct call to the real C helper, then use the normal
    # trap. The observer must pick up only the second, genuine register call.
    pre = bytes.fromhex("207c00009300 317c00010016 2f3c00007800 2f3c00007700 2f08")
    pre += struct.pack(">HI", 0x4eb9, layout["trace"][3]) + bytes.fromhex("4fef000c")
    yield "already-online", labels.fixture(pre+mount(), True), "volOnLinErr", (), False
    yield "no-call", labels.fixture(bytes.fromhex("70ce 60fe")), ABSENT, (), False
    yield "direct-terminal", labels.fixture(jump(layout["terminals"]["paramErr"])), ABSENT, (), False
    # Unknown full D0 deliberately shares a low word with noMacDskErr. Only
    # this generated control enters the comparator outside the real service.
    forced = bytes.fromhex("203c0000ffc7") + jump(layout["trace"][-1])
    yield "forged-return", labels.fixture(forced), ABSENT, (), False
    yield "unknown-mapper", labels.fixture(forced), "unknown", (), True


def run(args):
    exe, out = args.emulator.resolve(strict=True), args.output.resolve()
    if sha(exe) != EMU_SHA or out == ROOT or ROOT in out.parents or out.exists():
        raise ValueError("need the pinned ordered-PC emulator and a new external output directory")
    before = inputs()
    if args.mode == "qualify":
        out.mkdir(parents=True)
        twins = [build(args.m68k_bin.resolve(strict=True), out/name) for name in ("a", "b")]
        layout = twins[0]
        if layout != twins[1]:
            raise ValueError("diagnostic twins differ")
        checked = {}
        with TemporaryDirectory(dir=out) as temp:
            disk = Path(temp)/"generated.img"
            for name, image, expected, fault, mapper in controls(layout):
                disk.write_bytes(image)
                digest = sha(disk)
                seen = observe(exe, out/"a"/ROM, disk, layout, fault, [layout["trace"][-1]] if mapper else None)
                if seen != expected or sha(disk) != digest:
                    raise ValueError(f"authored {name} yielded {seen}, expected {expected}")
                checked[name] = dict(outcome=seen, fixture_sha256=digest)
        report = dict(status="generated-controls-pass", inputs=before, layout=layout, checks=checked, emulator_sha256=EMU_SHA)
    else:
        package = args.qualification.resolve(strict=True)
        receipt = package/"report.json"
        if sha(receipt) != args.qualification_sha256:
            raise ValueError("generated qualification identity differs")
        verified = json.loads(receipt.read_bytes())
        layout = verified["layout"]
        checks = {name: row["outcome"] for name, row in verified["checks"].items()}
        expected = {name: wanted for name, _, wanted, _, _ in controls(layout)}
        if (verified["status"] != "generated-controls-pass" or verified["inputs"] != before or
                verified["emulator_sha256"] != EMU_SHA or set(layout["terminals"]) != set(NAMES) or checks != expected or
                any(sha(package/name/ROM) != layout["rom_sha256"] for name in ("a", "b"))):
            raise ValueError("source, twins or generated qualification differs")
        disk = args.disk.resolve(strict=True)
        if ROOT in disk.parents or sha(disk) != labels.DISK_SHA:
            raise ValueError("admitted disk identity differs")
        outcomes = [observe(exe, package/"a"/ROM, disk, layout) for _ in range(3)]
        if len(set(outcomes)) != 1 or sha(disk) != labels.DISK_SHA:
            raise ValueError("read-only repetitions differ")
        out.mkdir(parents=True)
        report = dict(status="bounded-observation", selected_sha256=labels.DISK_SHA, outcomes=outcomes,
                      qualification_sha256=args.qualification_sha256, rom_sha256=layout["rom_sha256"], emulator_sha256=EMU_SHA)
    if inputs() != before or sha(exe) != EMU_SHA:
        raise ValueError("sources or emulator changed")
    (out/"report.json").write_text(json.dumps(report, indent=2)+"\n", encoding="utf-8")
    print(report["status"], report.get("outcomes", []))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    actions = parser.add_subparsers(dest="mode", required=True)
    q = actions.add_parser("qualify")
    q.add_argument("--m68k-bin", required=True, type=Path)
    t = actions.add_parser("selected")
    t.add_argument("--qualification", required=True, type=Path)
    t.add_argument("--qualification-sha256", required=True)
    t.add_argument("--disk", required=True, type=Path)
    for sub in (q,t):
        sub.add_argument("--emulator", required=True, type=Path)
        sub.add_argument("--output", required=True, type=Path)
    run(parser.parse_args())
