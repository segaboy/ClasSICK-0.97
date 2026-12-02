#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Check JScrnSize arguments, Pascal cleanup and ScreenRow on both startup targets."""
import argparse
from importlib import import_module
from pathlib import Path
import struct
from tempfile import TemporaryDirectory

from m68k_windows_toolchain import sha

pair = import_module("Test-StartupServiceBoundary")
caller = import_module("Test-ScreenSizeCaller")
media = import_module("Test-MfsVolumeMedia")
labels = caller.labels
ROW, SCRATCH = 0x106, 0x9fa
NATIVE = (342, 512)
# Match our own position-independent entry before changing its two constants.
LEAF = bytes.fromhex("2f08 206f0008 30bc0156 206f000c 30bc0200 205f 2f570008 508f 4e75")


def fixture(read_first=False):
    # Zero-length BlockMove, word local, pointers to local and Scratch8, mutable
    # JScrnSize call. Pop width, convert to bytes and store in ScreenRow.
    code = bytes.fromhex("7000 a02e 558f 2f0f 2f3c000009fa 26780810 4e93 301f e648 31c00106")
    if read_first:
        code += bytes.fromhex("363809fa")  # Independent positive check on the read observer.
    return labels.fixture(code + bytes.fromhex("a852 60fe"))


def sample(exe, rom, disk, sequence, origin=None, fields=()):
    opts = ["--rom", rom, "--floppy", disk, "--until-pc-sequence", ":".join(map(str,sequence)),
            "--mac-cpu-state", "1"]
    if origin is not None:
        opts += ["--mac-transfer-origin", str(origin), "--mac-transfer-writes", "1"]
    for address, length in fields:
        opts += ["--inspect", f"{address}:{length}"]
    row = pair.observer.guest(exe,"mac128k",opts,150000000)
    trace = row["pc_sequence"]
    if (row["status"] != "condition_met" or row["pc"] != sequence[-1] or trace["addresses"] != sequence
            or trace["count"] != len(sequence) or (origin is not None and trace["cycles"][-2] != origin)):
        raise ValueError("Mac did not repeat the requested owned boundaries")
    return row


def accesses(row, field, base, size):
    # Exclude the returning instruction and final exception/JSR. Retain only
    # relationships to the named global or the two arguments, never values.
    t = row["mac_transfer"]
    if t["dropped"] or t["writes_dropped"]:
        raise ValueError("truncated data-space observation")
    return [(v["step"], (v["address"] & 0x1ffff)-base, v["width"]) for v in t[field]
            if 1 < v["step"] < t["steps"] and v["address"] < 0x400000
            and base <= (v["address"] & 0x1ffff) < base+size]


def outputs(row, base, dimensions):
    values = row["memory_ranges"]
    height, width = dimensions
    if ([(v["address"],len(v["bytes"])) for v in values] != [(base+ROW,4),(base+SCRATCH,4)]
            or [int(v["bytes"],16) for v in values] != [width//8,height]):
        raise ValueError("ScreenRow or the first output differs")
    return dict(screen_row=width//8, first_output=height)


def mac(exe, rom, disk, layout, dimensions, read_first=False, follow=False):
    seq = [layout["block_move_return_pc"], layout["service_return_pc"]]
    start = sample(exe,rom,disk,seq)
    sp = start["cpu"]["a"][7]+6  # Exclude the OS exception frame.
    args = sp-10
    seq.append(layout["screen_size_pc"])
    entry = sample(exe,rom,disk,seq,start["cycles"],[(args,8)])
    record = entry["memory"]
    if (entry["mac_transfer"]["kind"] != "jsr_indirect" or entry["cpu"]["a"][7]+4 != args or
            record["address"] != args or struct.unpack(">II",bytes.fromhex(record["bytes"])) != (SCRATCH,args+8)):
        raise ValueError("expected distinct Scratch8 and stack-local pointers")
    stores = accesses(entry,"writes",args,10)
    if (len(stores) != 4 or stores[0][0] != stores[1][0] or stores[2][0] != stores[3][0] or
            stores[1][0] >= stores[2][0] or sorted(v[1:] for v in stores[:2]) != [(4,2),(6,2)] or
            sorted(v[1:] for v in stores[2:]) != [(0,2),(2,2)]):
        raise ValueError("expected two successive pointer pushes and an untouched word local")
    seq.append(layout["screen_size_pc"]+len(LEAF)-2)
    ret = sample(exe,rom,disk,seq)
    seq.append(layout["line_a_pc"])
    row = sample(exe,rom,disk,seq,ret["cycles"],[(ROW,2),(SCRATCH,2)])
    if (ret["cpu"]["a"][7]+4 != args+8 or row["cpu"]["a"][7]+6 != sp or
            [v[1:] for v in accesses(row,"reads",args,10)] != [(8,2)] or
            [v[1:] for v in accesses(row,"writes",ROW,2)] != [(0,2)] or
            [v[1:] for v in accesses(row,"reads",SCRATCH,8)] != ([(0,2)] if read_first else [])):
        raise ValueError("unexpected cleanup, local consumption or public field access")
    result = dict(**outputs(row,0,dimensions), pointer_push_offsets=[4,0], cleanup=8, local_pop=2,
                  scratch_reads=int(read_first))
    if follow:
        # Check each subsequent caller window separately to avoid losing events
        # during a long native operation. This intentionally excludes native code.
        for key in ("cursor_level_return_pc","service_return_pc","init_resources_return_pc"):
            seq.append(layout[key])
            ret = sample(exe,rom,disk,seq)
            seq.append(layout["line_a_pc"])
            later = sample(exe,rom,disk,seq,ret["cycles"])
            result[key] = dict(scratch_reads=len(accesses(later,"reads",SCRATCH,8)),
                               scratch_writes=len(accesses(later,"writes",SCRATCH,8)))
    return result


def pc(exe,fixed,floppy,layout):
    seq = [layout["block_move_pc"], layout["hide_cursor_level_pc"]]
    row = pair.observer.guest(exe,"pc286",["--boot-drive","hard-disk","--hard-disk",fixed,"--floppy",floppy,
          "--until-pc-sequence",":".join(map(str,seq)),"--inspect","0x30106:2","--inspect","0x309fa:2"],250000000)
    if row["status"] != "condition_met" or row["pc_sequence"]["addresses"] != seq or row["pc_sequence"]["count"] != 2:
        raise ValueError("installed 286 missed the ordered HideCursor boundary")
    return outputs(row,0x30000,NATIVE)


def run(args):
    built, exe, observer = (v.resolve(strict=True) for v in (args.build,args.emulator,args.observer))
    disk = args.disk.resolve(strict=True) if args.disk else None
    manifest = pair.check_inputs(exe,built,args.qualification_sha256,disk)
    if sha(observer) != caller.WRITE_EMULATOR:
        raise ValueError("unexpected data-access observer")
    rom, fixed = built/"a"/pair.builder.ROM, built/"installed.img"
    original = rom.read_bytes()
    offset = manifest["mac"]["screen_size_pc"] - 0x400000
    if original[offset:offset+len(LEAF)] != LEAF:
        raise ValueError("unexpected owned screen-size entry")
    out = args.output.resolve()
    pair.observer.fresh(out)
    report = dict(status="generated-controls-pass", runner_sha256=sha(Path(__file__)), observer_sha256=sha(observer),
                  qualification_sha256=args.qualification_sha256, rom_sha256=sha(rom), installed_sha256=sha(fixed))
    with TemporaryDirectory(dir=out) as temp:
        work = Path(temp)
        control, transport = work/"authored.img",work/"transport.img"
        for read in (False,True):
            control.write_bytes(fixture(read))
            transport.write_bytes(control.read_bytes().ljust(1228800,b"\0"))
            report["read-first" if read else "width-only"] = dict(
                mac=mac(observer,rom,control,manifest["mac"],NATIVE,read),
                pc=pc(observer,fixed,transport,manifest["pc"]), fixture_sha256=sha(control))
        if disk:
            transport.write_bytes(media.dc42_data(disk).ljust(1228800,b"\0"))
            reported = sha(transport)
            selected = [dict(mac=mac(observer,rom,disk,manifest["mac"],NATIVE,follow=True),
                             pc=pc(observer,fixed,transport,manifest["pc"])) for _ in range(3)]
            if selected.count(selected[0]) != 3 or sha(transport) != reported:
                raise ValueError("normal selected trials differed")
            report.update(selected_sha256=sha(disk),transport_sha256=reported,normal=selected,variants=[])
            # Perturb each constant alone, swap them and test a nonintegral byte count.
            control.write_bytes(fixture())
            for h,w in ((271,512),(342,64),(512,342),(342,511)):
                image = bytearray(original)
                struct.pack_into(">H",image,offset+8,h)
                struct.pack_into(">H",image,offset+16,w)
                diagnostic = work/"diagnostic.rom"
                diagnostic.write_bytes(image)
                authored = mac(observer,diagnostic,control,manifest["mac"],(h,w))
                actual = mac(observer,diagnostic,disk,manifest["mac"],(h,w))
                report["variants"].append(dict(height=h,width=w,rom_sha256=sha(diagnostic),
                                               authored=authored,selected=actual))
    pair.check_inputs(exe,built,args.qualification_sha256,disk)
    if sha(observer) != report["observer_sha256"] or sha(Path(__file__)) != report["runner_sha256"]:
        raise ValueError("runner or observer changed")
    labels.write_json(out/"report.json",report)
    print("JScrnSize callers passed")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("build","emulator","observer","output"):
        parser.add_argument("--"+key,type=Path,required=True)
    parser.add_argument("--qualification-sha256",required=True)
    parser.add_argument("--disk",type=Path)
    run(parser.parse_args())
