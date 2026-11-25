#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Classify a counted PBOpen name on two qualified Macintosh diagnostic ROMs."""
import argparse
from importlib import import_module
import json
from pathlib import Path
import re
import struct
import subprocess
from tempfile import TemporaryDirectory

from m68k_windows_toolchain import inspect, sha

labels = import_module("Test-StartupServiceLabels")
screens = import_module("Test-MacScreenSizeCandidates")
SOURCE = labels.ROOT/"probes/mac128k/pbopen-name.S"
PACKAGES = {
    "preserve": "a64964922f67b1ba2f07bd60e52789bef1a6b58907cf765770da6fbff1de3ba9",
    "d0-point": "1a323b9f560579b9f8f4fc5a25e217c54dd1db17f35b6d2d246a1e04ab03d4a5",
}
KINDS = ("system", "finder", "sony", "sound", "print", "other_dot", "other", "empty", "null", "invalid")
FIELDS = ("bbSysName", "bbShellName", "bbDbg1Name", "bbDbg2Name", "bbScreenName", "bbHelloName", "bbScrapName")
AUTHORED = (b"System", b"Finder", b"TraceOne", b"TraceTwo", b"StartupScreen", b"Finder", b"Clipboard")
BASE = 0x400000


def assemble(tools, work):
    obj, raw = work/"name.o", work/"name.bin"
    subprocess.run([tools["gcc"], "-m68000", "-c", SOURCE, "-o", obj], check=True)
    subprocess.run([tools["objcopy"], "-j", ".text", "-O", "binary", obj, raw], check=True)
    listing = subprocess.check_output([tools["nm"], "-n", obj], text=True)
    symbols = {key: int(addr, 16) for addr, key in re.findall(r"^([0-9a-f]+) T name_(\w+)$", listing, re.M)}
    code = raw.read_bytes()
    if (set(symbols) != {*KINDS, "entry", "mode", "mask"} or symbols["entry"] != 0 or
            len(set(symbols.values())) != len(symbols) or
            code[symbols["mask"]:symbols["mask"]+256] != b"\x60\xfe"*128 or
            "R_68K_" in subprocess.check_output([tools["objdump"], "-r", obj], text=True) or
            any(code[symbols[k]:symbols[k]+2] != b"\x60\xfe" for k in KINDS)):
        raise ValueError("unexpected comparator layout")
    return code, symbols


def diagnostic(package, mode, code, offsets):
    receipt = package/"report.json"
    if sha(receipt) != PACKAGES[mode]:
        raise ValueError("service-label qualification differs")
    layout = json.loads(receipt.read_bytes())["layout"]
    twins = [package/k/labels.ROM for k in ("a", "b")]
    if layout.get("screen_callback") != mode or any(sha(p) != layout["rom_sha256"] for p in twins):
        raise ValueError("service-label ROM identity differs")
    image = bytearray(twins[0].read_bytes())
    start = layout["used_bytes"]
    terminal = layout["terminals"]["PBOpen"]
    # Match only our catalog's CMP.W #0,D0; BEQ.W PBOpen between its gateway
    # and its self-loop terminals. Redirect the branch in this diagnostic copy.
    operand = [n+6 for n in range(layout["gateway"]-BASE, terminal-BASE, 2)
               if image[n:n+6] == bytes.fromhex("0c4000006700") and
               BASE+n+6+struct.unpack_from(">h", image, n+6)[0] == terminal]
    if (len(operand) != 1 or start % 2 or image[start:start+len(code)] != b"\xff"*len(code)):
        raise ValueError("could not locate unique owned PBOpen branch and padding")
    struct.pack_into(">h", image, operand[0], start-operand[0])
    image[start:start+len(code)] = code
    return image, layout, {key: BASE+start+offset for key, offset in offsets.items()}


def observe(exe, rom, disk, layout, pcs, *, fields=False):
    status, pc = labels.bounded(exe, rom, disk)
    kind = next((k for k in KINDS if pcs[k] == pc), None)
    if fields and pcs["mask"] <= pc < pcs["mask"]+256 and (pc-pcs["mask"]) % 2 == 0:
        bits = (pc-pcs["mask"])//2
        kind = [key for i,key in enumerate(FIELDS) if bits & (1 << i)]
    if status != "cycle_limit":
        raise ValueError("unexpected terminal status")
    if kind is None:
        if pc == layout["terminals"]["PBRead"]:
            return "different-service"
        raise ValueError("unrecognized terminal")
    # A jump from the disk directly into a result loop cannot establish a match.
    expected = pc
    order = ":".join(str(p) for p in (layout["gateway"], pcs["entry"], expected))
    status, pc = labels.bounded(exe, rom, disk, ["--until-pc-sequence", order])
    if status != "condition_met" or pc != expected:
        raise ValueError("missing ordered observation")
    return kind


def fixture(name, *, trap=0xa000, pb=0x9400, pointer=0x9500, counted=None):
    # Neighboring columns and the volatile A1 hold a decoy 'Finder' parameter
    # block. The observed name must come through saved A0, then PB.ioNamePtr.
    code = bytearray()
    def write_long(address, value):
        code.extend(struct.pack(">HII", 0x23fc, value, address))
    def write_name(address, data):
        for i, value in enumerate(data):
            code.extend(struct.pack(">HHI", 0x13fc, value, address+i))
    write_long(0x9600+18, 0x9700)
    write_name(0x9700, b"\x06Finder")
    if pb == 0x9400:
        write_long(pb+14, 0x9700)
        write_long(pb+22, 0x9700)
        write_long(pb+18, pointer)
    if pointer == 0x9500:
        write_name(pointer, bytes([len(name) if counted is None else counted])+name)
    code.extend(struct.pack(">HIHIHH", 0x227c, 0x9600, 0x207c, pb, trap, 0x60fe))
    raw = labels.fixture(code)
    for i,text in enumerate(AUTHORED):
        offset = 10+16*i
        raw[offset:offset+1+len(text)] = bytes([len(text)])+text
    return raw


def header_names(disk):
    # SPEC-0119 Str15 fields. Read counted contents only, retaining them
    # in process solely to verify the loaded header used by the comparator.
    if disk.stat().st_size != 419284:
        raise ValueError("unexpected selected Disk Copy size")
    names = []
    with disk.open("rb") as source:
        for i in range(len(FIELDS)):
            source.seek(84+10+16*i)
            count = source.read(1)[0]
            if count > 15:
                raise ValueError("invalid selected boot header")
            names.append(source.read(count))
    if names[:2] != [b"System", b"Finder"]:
        raise ValueError("unexpected public System and Finder names")
    return names


def verify_loaded_header(exe, rom, disk, entry, expected):
    args = [exe, "--machine", "mac128k", "--rom", rom, "--floppy", disk, "--cycles", "12000000",
            "--timeout-ms", "15000", "--until-pc", str(entry)]
    for i,name in enumerate(expected):
        args += ["--inspect", f"{0x800a+16*i}:{len(name)+1}"]
    result = subprocess.run(args, capture_output=True, timeout=22,
                            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    row = json.loads(result.stdout)
    wanted = [dict(address=0x800a+16*i, bytes=(bytes([len(n)])+n).hex()) for i,n in enumerate(expected)]
    if result.returncode or row.get("status") != "condition_met" or row.get("memory_ranges") != wanted:
        raise ValueError("loaded counted boot metadata differs from its on-disk source")


def run(args):
    exe, disk, out = [p.resolve() for p in (args.emulator, args.disk, args.output)]
    if sha(exe) != screens.EMU or out == labels.ROOT or labels.ROOT in out.parents or out.exists():
        raise ValueError("need qualified observer and fresh external directory")
    tools, identity = inspect(args.m68k_bin)
    if {k: v["sha256"] for k,v in identity["tools"].items()} != labels.product.M68K_SHA:
        raise ValueError("unexpected assembler toolchain")
    out.mkdir(parents=True)
    checks = {}
    selected = {}
    rom_ids = {}
    with TemporaryDirectory(dir=out) as tmp:
        work = Path(tmp)
        code, offsets = assemble(tools, work)
        cases = [(k, fixture(text), k) for k,text in
                 (("system", b"System"), ("finder", b"Finder"), ("sony", b".Sony"), ("sound", b".Sound"),
                  ("print", b".Print"), ("other_dot", b".Something"), ("other", b"Systex"), ("empty", b""))]
        cases += [("short-count", fixture(b"System", counted=5), "other"),
                  ("long-count", fixture(b"SystemX"), "other"),
                  ("null-name", fixture(b"", pointer=0), "null"),
                  ("invalid-pb", fixture(b"", pb=0x1fffa), "invalid"),
                  ("different-service", fixture(b"System", trap=0xa002), "different-service")]
        field_cases = []
        for i,name in enumerate(AUTHORED):
            match = [key for key,other in zip(FIELDS, AUTHORED) if other.lower() == name.lower()]
            field_cases.append((FIELDS[i], fixture(name.swapcase()), match, match))
            field_cases.append(("path-"+FIELDS[i], fixture(b":Dir:"+name.swapcase()), [], match))
        field_cases += [("prefix", fixture(b"Finder:Else"), [], []),
                        ("trailing-colon", fixture(b"Finder:"), [], []),
                        ("punctuation", fixture(b"Vol;Finder"), [], []),
                        ("different-case-byte", fixture(b"F\xc9nder"), [], [])]
        observers = {}
        for mode, package in (("preserve", args.preserve), ("d0-point", args.d0_point)):
            image, layout, pcs = diagnostic(package, mode, code, offsets)
            checks[mode] = {}
            rom_ids[mode] = {}
            observers[mode] = {}
            authored = work/"authored.img"
            for switch, scope in enumerate(("literal", "whole", "basename")):
                rom = work/f"{mode}-{scope}.rom"
                image[pcs["mode"]-BASE] = switch
                rom.write_bytes(image)
                rom_ids[mode][scope] = sha(rom)
                observers[mode][scope] = rom, layout, pcs
                checks[mode][scope] = {}
                trials = cases if not switch else [(r[0], r[1], r[switch+1]) for r in field_cases]
                for label, data, expected in trials:
                    authored.write_bytes(data)
                    actual = observe(exe, rom, authored, layout, pcs, fields=bool(switch))
                    if actual != expected:
                        raise ValueError(f"authored {mode} {scope} {label}: {actual}")
                    checks[mode][scope][label] = actual
        if labels.ROOT in disk.parents or sha(disk) != labels.DISK_SHA:
            raise ValueError("unexpected selected disk")
        names = header_names(disk)
        for mode, probes in observers.items():
            selected[mode] = {}
            for scope,(rom,layout,pcs) in probes.items():
                verify_loaded_header(exe, rom, disk, pcs["entry"], names)
                rows = [observe(exe, rom, disk, layout, pcs, fields=scope != "literal") for _ in range(3)]
                if rows != [rows[0]]*3 or sha(rom) != rom_ids[mode][scope]:
                    raise ValueError("cold repeats or diagnostic identity differ")
                selected[mode][scope] = rows
    if sha(disk) != labels.DISK_SHA or sha(exe) != screens.EMU:
        raise ValueError("input changed during observation")
    labels.write_json(out/"report.json", dict(status="bounded-name-observation",
        selected_sha256=labels.DISK_SHA, emulator_sha256=screens.EMU, qualifications=PACKAGES,
        source_sha256=sha(SOURCE), runner_sha256=sha(Path(__file__)), diagnostics=rom_ids,
        verified_loaded_header_fields=FIELDS, ascii_case_fold=True, path_separator=":",
        checks=checks, selected=selected))
    print("PBOpen name classes", selected)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("m68k-bin", "emulator", "preserve", "d0-point", "disk", "output"):
        parser.add_argument("--"+key, type=Path, required=True)
    run(parser.parse_args())
