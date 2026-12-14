#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Classify the installed 286 interpreter's first refusal after InitResources returns."""
import argparse
from importlib import import_module
import json
from pathlib import Path
import struct
from tempfile import TemporaryDirectory

cursor = import_module("Test-DiskCursorBoundary")
boot, labels, sha = cursor.boot, cursor.labels, cursor.sha
OBSERVER = "20c4e0e49372554e43c1409704ff51b54aca7f285cb93685dc5bb6c808905569"
STATUS = {2:"address", 3:"mode", 4:"unsupported-instruction", 5:"service", 6:"policy"}
NATIVE = {"NewPtr","PBOpen","PBMountVol","PBOpenRF","PBGetEOF","BlockMove","GetTrapAddress",
          "SetTrapAddress","HideCursor","ShowCursor","InitResources","SetApplBase","GetResource","InitFonts","PBClose","InitApplZone"}


def fields(row, spans):
    if len(row["memory_ranges"]) != len(spans):
        raise ValueError("incomplete native diagnostic fields")
    values = []
    for (at, width), part in zip(spans, row["memory_ranges"]):
        if part["address"] != at or len(part["bytes"]) != 2*width:
            raise ValueError("native diagnostic extent differed")
        values.append(int.from_bytes(bytes.fromhex(part["bytes"]), "little"))
    return values


def terminal(exe, fixed, disk, catalog, cycles=600000000):
    # Native Watcom small-model start() owns this cs_m68k_bus_report. All
    # offsets are requalified on this exact build with original authored inputs.
    # Never inspect the instruction, PC, register frame or any guest RAM.
    options = ["--boot-drive","hard-disk","--hard-disk",fixed,"--floppy",disk,"--until-post","0xd2"]
    def read(spans):
        args = [x for at,size in spans for x in ("--inspect", f"{at}:{size}")]
        row = boot.guest(exe, "pc286", [*options,*args], cycles)
        if row["status"]!="condition_met" or row["post"]!=0xd2 or row["cs"]!=0x1000:
            raise ValueError("installed interpreter terminal absent")
        return row["cycles"], fields(row, spans)
    ticks,(status,called,service_status) = read(((0x1ffc2,1),(0x1ffca,2),(0x1ffcc,1)))
    if status not in STATUS or called not in (0,1):
        raise ValueError("invalid native interpreter status")
    category = STATUS[status]
    service = None
    if status==6 and not called and service_status==6:
        more,(number,namespace,a0,pop,reserved,flags) = read(tuple((at,2) for at in range(0x1ffd0,0x1ffdc,2)))
        if (more!=ticks or namespace not in (0,1) or number>(511 if namespace else 255) or
                a0>1 or pop>1 or reserved>1 or flags>3):
            raise ValueError("decoded service replay differed")
        category = "unhandled-trap"
        if not (pop or reserved or flags):
            service = catalog.get(number | (0x800 if namespace else 0))
    return dict(category=category, service=service, cycles=ticks)


def verify_controls(exe, fixed, tmp, catalog):
    checks = []
    def check(name, instruction, category, expected):
        disk = tmp/"authored.img"
        disk.write_bytes(labels.fixture(instruction).ljust(1228800,b"\0"))
        observed = terminal(exe, fixed, disk, catalog, 40000000)
        if (observed["category"],observed["service"]) != (category,expected):
            raise ValueError("authored terminal classifier failed for "+name)
        checks.append(name)
    for key,name in catalog.items():
        check(name, struct.pack(">H",0xa000|key), "unhandled-trap", name)
    check("unlisted", bytes.fromhex("a0ff"), "unhandled-trap", None)
    check("flagged", bytes.fromhex("a202"), "unhandled-trap", None)
    check("refused-before-trap", bytes.fromhex("4a48 a001"), "unsupported-instruction", None)
    check("entered-native-refusal", bytes.fromhex("a995"), "policy", None)
    return checks


def after_return(exe, fixed, disk, checkpoints, catalog):
    seq=boot.guest(exe,"pc286",["--boot-drive","hard-disk","--hard-disk",fixed,"--floppy",disk,
        "--until-pc-sequence",":".join(map(str,checkpoints))],600000000)
    witness=seq["pc_sequence"]
    if seq["status"]!="condition_met" or witness["addresses"]!=checkpoints or witness["count"]!=3:
        raise ValueError("native publication and subsequent guest dispatch did not occur")
    observed=terminal(exe,fixed,disk,catalog)
    if observed["cycles"]<=seq["cycles"]:
        raise ValueError("terminal must follow the proven return")
    return dict(publication_checkpoints=witness["cycles"],**observed)


def run(args):
    kit,exe,original,out = [getattr(args,n).resolve() for n in ("kit","emulator","disk","output")]
    manifest = kit/"a"/"manifest.json"
    rec = json.loads(manifest.read_bytes())
    fixed = kit/"installed.img"
    if (sha(exe)!=OBSERVER or rec["profile"] not in ("disk-startup-developer","disk-startup-screen-probe") or
        sha(fixed)!=rec["pc"]["installed_disk_sha256"] or sha(manifest)!=sha(kit/"b"/"manifest.json") or
        any(sha(kit/twin/name)!=digest for name,digest in rec["artifacts"].items() for twin in ("a","b"))):
        raise ValueError("unexpected installed runtime, build twins, or observer")
    if labels.ROOT in original.parents:
        raise ValueError("expect external runtime input")
    boot.fresh(out)
    layout=rec["pc"]
    checkpoints=[layout[k] for k in ("init_resources_pc","init_resources_publish_pc","startup_step_pc")]
    catalog={key:name for key,name in labels.catalog().items() if name not in NATIVE}
    # SPEC-0169. Qualify the Launch label with the other authored trap controls.
    catalog[0x9f2] = "Launch"
    with TemporaryDirectory(dir=out) as scratch:
        tmp=Path(scratch)
        controls=verify_controls(exe,fixed,tmp,catalog)
        authored,_=import_module("Test-StartupResourceMap").fixture("fragmented")
        tail=bytes.fromhex("a02e a995 60fe")
        if authored[510:1024].count(tail)!=1:
            raise ValueError("unexpected authored boot block")
        index=authored.index(tail,510,1024)
        # Make the zero-argument Pascal result slot explicit and consume it
        # before the independently known named call at the next boundary.
        def variant(code):
            image=bytearray(authored)
            image[index:index+len(code)]=code
            path=tmp/"return.img"
            path.write_bytes(bytes(image).ljust(1228800,b"\0"))
            return after_return(exe,fixed,path,checkpoints,catalog)
        control=variant(bytes.fromhex("a02e 558f a995 548f a912 60fe"))
        if control["service"]!="InitWindows" or control["category"]!="unhandled-trap":
            raise ValueError("post-return authored classification differed")
        # InitFonts is native: this authored map has no 'FONT' 12, so the call is a policy stop that the
        # named-service classifier must not report, never a fall-through to the next service.
        fonts=variant(bytes.fromhex("a02e 558f a995 548f a8fe a912 60fe"))
        if fonts["service"] is not None or fonts["category"]!="policy":
            raise ValueError("native InitFonts refusal differed")
        if sha(original)!=boot.SELECTED:
            raise ValueError("unrecognized original runtime input")
        disk=tmp/"readonly.img"
        disk.write_bytes(cursor.media.dc42_data(original).ljust(1228800,b"\0"))
        transport=sha(disk)
        samples=[]
        for _ in range(3):
            samples.append(after_return(exe,fixed,disk,checkpoints,catalog))
        if "launch_pc" in rec["mac"] and (samples[0]["category"], samples[0]["service"]) != ("unhandled-trap", "Launch"):
            raise ValueError("selected 286 startup stopped before the expected Launch boundary")
        if not (samples.count(samples[0])==3 and sha(original)==boot.SELECTED and sha(disk)==transport and
                sha(fixed)==rec["pc"]["installed_disk_sha256"] and sha(exe)==OBSERVER):
            raise ValueError("cold starts or input identity differed")
    labels.write_json(out/"report.json",dict(status="pass",profile=rec["profile"],controls=controls,
        authored_return=control,authored_init_fonts_refusal=fonts,original=samples,
        manifest_sha256=sha(manifest),installed_sha256=sha(fixed),selected_sha256=boot.SELECTED,
        transport_sha256=transport,emulator_sha256=OBSERVER,runner_sha256=sha(Path(__file__)),
        catalog_sha256=sha(labels.ROOT/labels.CATALOG)))
    print("Authored classifier controls and three cold starts passed")


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    for n in ("kit","emulator","disk","output"):
        parser.add_argument("--"+n,type=Path,required=True)
    run(parser.parse_args())
