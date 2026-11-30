#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Read the live System file's resource map at a real InitResources request."""
import argparse
from importlib import import_module
from pathlib import Path
import struct
from tempfile import TemporaryDirectory

from m68k_windows_toolchain import sha

cursor = import_module("Test-DiskCursorBoundary")
boot, build, labels, media = cursor.boot, cursor.build, cursor.labels, cursor.media
FORK_LENGTH, MAP_OFFSET, MAP_LENGTH = 1600, 982, 578


def fixture(case):
    # The boot header names a different file. The 68k caller explicitly updates
    # SysResName, using BlockMove so both targets see the same guest operation.
    catalog_name = b"Separate System Map" if case == "long-name" else b"Desk"
    name = b"Lost" if case == "missing" else catalog_name.swapcase()
    if case == "bad-name":
        name = b"x"*20
    code = b"" if case == "unmounted" else labels.mount_request()
    code += bytes.fromhex("207c 000080c0 227c 00000ad8") + bytes((0x70, len(name)+1))
    code += bytes.fromhex("a02e a86e 60fe" if case == "unrelated" else "a02e a995 60fe")
    disk = labels.fixture(code, with_volume=True)
    disk[10:26] = b"\x05Start".ljust(16, b"\0")
    disk[192:193+len(name)] = bytes([len(name)]) + name
    entry = 5*512
    disk[entry+50:entry+51+len(catalog_name)] = bytes([len(catalog_name)]) + catalog_name
    # Resource allocation blocks 6 -> 8 -> end. Block 7 is a decoy gap.
    fat = 2*512 + 64
    disk[fat+6:fat+9] = b"\x00\x80\x00"
    disk[fat+9:fat+12] = b"\x00\x10\x00"
    struct.pack_into(">H", disk, 2*512+34, 10)
    struct.pack_into(">II", disk, entry+34, FORK_LENGTH, 2048)
    payload = bytearray(2048)
    struct.pack_into(">4I", payload, 0, 256, MAP_OFFSET, 7, MAP_LENGTH)
    raw_map = bytearray(MAP_LENGTH)
    struct.pack_into(">3H", raw_map, 24, 28, 30, 0xffff)
    for pos in range(30, MAP_LENGTH-1, 2):
        raw_map[pos:pos+2] = bytes((1, 65 + pos % 26))
    payload[MAP_OFFSET:MAP_OFFSET+MAP_LENGTH] = raw_map
    if case == "malformed":
        struct.pack_into(">I", payload, 4, FORK_LENGTH-2)
    for i, lba in enumerate((24, 28)):
        disk[lba*512:(lba+2)*512] = payload[1024*i:1024*(i+1)]
    return disk, bytes(raw_map)


def observe(exe, machine, runtime, floppy, layout, expected, *, authored_map=None, selected=False, read_error=False):
    pc = machine == "pc286"
    if pc:
        options = ["--boot-drive", "hard-disk", "--hard-disk", runtime, "--floppy", floppy]
        terminal = 0xd2 if expected is None else 0xb8 if expected == 0 else 0xb9
        options.extend(["--until-post", str(terminal)])
    else:
        options = ["--rom", runtime, "--floppy", floppy]
        terminal = layout["startup_stop_pc" if expected is None else "map_failure_pc" if expected else "map_success_pc"]
        checkpoints = [] if expected is None else [layout["map_entry_pc"]]
        if selected:
            checkpoints = [layout["open_not_found_pc"], layout["service_return_pc"], *checkpoints]
        options.extend(["--until-pc-sequence", ":".join(map(str, [*checkpoints, terminal]))]
                       if checkpoints else ["--until-pc", str(terminal)])
    if read_error:
        # LBA 28 is the second, noncontiguous allocation block of the map.
        options.extend(["--fail-floppy-read", "0:1:14"] if pc else ["--mac-floppy-bad-checksum", "2:4"])
    sizes = [(layout["map_report"], 16)]
    if authored_map is not None:
        for at in range(0, len(authored_map), 256):
            sizes.append((layout["map_buffer"] + at, min(256, len(authored_map)-at)))
    for address, length in sizes:
        options.extend(["--inspect", f"{address}:{length}"])
    row = boot.guest(exe, machine, options, 550000000)
    if row["status"] != "condition_met" or row["post" if pc else "pc"] != terminal:
        raise ValueError(f"{machine} did not reach expected map terminal ({row['status']})")
    if not pc and checkpoints and row["pc_sequence"]["count"] != len(checkpoints)+1:
        raise ValueError("incomplete Mac request sequence")
    if read_error:
        faults = row["floppy_read_failure"]["injected"] if pc else row["mac_floppy_checksum_fault"]["altered_nibbles"]
        if not faults:
            raise ValueError("map read did not encounter the authored media fault")
    records = row["memory_ranges"] if len(sizes) > 1 else [row["memory"]]
    if len(records) != len(sizes) or any(rec["address"] != addr or len(rec["bytes"]) != 2*n
                                         for rec, (addr,n) in zip(records, sizes)):
        raise ValueError("unexpected probe field extent")
    status, fork_bytes, map_bytes, reference = struct.unpack(("<" if pc else ">")+"4I", bytes.fromhex(records[0]["bytes"]))
    if (expected == 0 and not 0 < reference <= 32767) or (expected != 0 and reference != 0):
        raise ValueError(f"{machine} unexpected resource fork reference {reference}")
    if expected != 0:
        if (status, fork_bytes, map_bytes) != (expected or 0, 0, 0):
            raise ValueError(f"{machine} unexpected refusal fields {(status, fork_bytes, map_bytes)}")
    elif status or (fork_bytes, map_bytes) != ((127488, 1612) if selected else (FORK_LENGTH, MAP_LENGTH)):
        raise ValueError(f"{machine} unexpected map sizes {(status, fork_bytes, map_bytes)}")
    if authored_map is not None and b"".join(bytes.fromhex(r["bytes"]) for r in records[1:]) != authored_map:
        raise ValueError(f"{machine} did not load the complete authored map")
    return dict(outcome="unrelated-stop" if expected is None else "refusal" if expected else "map-read",
                status=status, fork_bytes=fork_bytes, map_bytes=map_bytes, reference=reference, cycles=row["cycles"])


def run(args):
    exe, seq = args.emulator.resolve(strict=True), args.sequence_emulator.resolve(strict=True)
    selected = args.disk.resolve(strict=True) if args.disk else None
    if sha(exe) != cursor.pair.EMULATOR or sha(seq) != cursor.pair.SEQUENCE_EMULATOR:
        raise ValueError("unexpected BootHush executable")
    if selected and (build.ROOT in selected.parents or sha(selected) != boot.SELECTED):
        raise ValueError("unexpected selected external disk")
    out = args.output.resolve()
    boot.fresh(out)
    twins = [build.build(args.m68k_bin, args.tool_root, args.assembler, out/twin, resource_probe=True)
             for twin in ("a", "b")]
    manifest = twins[0]
    if manifest != twins[1] or manifest["profile"] != "disk-startup-resource-map-probe":
        raise ValueError("resource diagnostic twins differ")
    for name, digest in {**manifest["artifacts"], "manifest.json": sha(out/"a"/"manifest.json")}.items():
        if any(sha(out/twin/name) != digest for twin in ("a", "b")):
            raise ValueError("diagnostic artifact hash differs")
    fixed = out/"installed.img"
    results = {}
    with TemporaryDirectory(dir=out) as directory:
        tmp = Path(directory)
        plain = out/"a"/build.ROM
        mac = tmp/"returning.rom"
        mac.write_bytes(cursor.screens.diagnostic(plain.read_bytes(), "preserve")[0])
        cursor.install_probe(exe, out/"a"/build.INSTALLER, fixed, manifest["pc"]["installed_disk_sha256"], tmp/"blank.img")
        profiles = [("mac128k", mac, manifest["mac"]), ("pc286", fixed, manifest["pc"])]
        identities = {path: sha(path) for _, path, _ in profiles}
        cases = [("fragmented", 0), ("long-name", 0), ("missing", 10), ("malformed", 3),
                 ("read-error", 8), ("bad-name", 2), ("unmounted", 7), ("unrelated", None)]
        if selected:
            cases.append(("selected", 0))
        for case, status in cases:
            original = case == "selected"
            raw, carrier = tmp/"authored.img", tmp/"transport.img"
            if original:
                logical, wanted = media.dc42_data(selected), None
            else:
                logical, authored = fixture(case)
                raw.write_bytes(logical)
                wanted = authored if status == 0 else bytes(MAP_LENGTH) if case == "read-error" else None
            carrier.write_bytes(logical.ljust(1228800, b"\0"))
            transport_hash = sha(carrier)
            for machine, runtime, layout in profiles:
                floppy = carrier if machine == "pc286" else selected if original else raw
                rows = [observe(seq, machine, runtime, floppy, layout, status, authored_map=wanted,
                                selected=original, read_error=case == "read-error")
                        for _ in range(3 if original else 1)]
                if any(r != rows[0] for r in rows):
                    raise ValueError("cold trials differed")
                results[case+"-"+machine] = rows
            if sha(carrier) != transport_hash:
                raise ValueError("floppy transport changed")
        if any(sha(path) != digest for path,digest in identities.items()):
            raise ValueError("runtime changed")
    if selected and sha(selected) != boot.SELECTED:
        raise ValueError("selected disk changed")
    labels.write_json(out/"report.json", dict(status="pass", profile=manifest["profile"], results=results,
        manifest_sha256=sha(out/"a"/"manifest.json"), installed_sha256=sha(fixed),
        mac_returning_sha256=identities[mac], runner_sha256=sha(Path(__file__)),
        observer_sha256=sha(seq), installer_observer_sha256=sha(exe), selected_sha256=sha(selected) if selected else None))
    print("Paired resource map trials passed")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("emulator", "sequence-emulator", "assembler", "tool-root", "m68k-bin", "output"):
        parser.add_argument("--"+name, type=Path, required=True)
    parser.add_argument("--disk", type=Path)
    run(parser.parse_args())
