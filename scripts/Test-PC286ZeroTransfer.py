#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Observe the first six 286 dispatcher boundaries after BlockMove on the pinned installed build."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from importlib import import_module
import json
from pathlib import Path
from tempfile import TemporaryDirectory

stop = import_module("Test-PC286DiskStop")
handoff, cold, sha = stop.handoff, stop.cold, stop.sha
DISPATCH = 0x14e7f
BLOCK_MOVE = 0x15eed
FLAGS = stop.REPORT_STATUS + 0x2e
HANDLERS = {"jump":0x11843, "return":0x11f9c, "branch":0x11ffd, "counted-branch":0x11d18}
REGISTER_TARGET = 0x11de4  # control_address_ + $15, selecting the ordinary (An) target.
CEILING = 180000000


def run(exe, installed, media, options, ceiling=CEILING):
    return handoff.guest(exe, "pc286", ["--boot-drive","hard-disk","--hard-disk",installed,
        "--floppy",media,*options], ceiling)


def measure(exe, installed, media):
    block = run(exe,installed,media,["--until-pc",hex(BLOCK_MOVE)])
    if block["status"] != "condition_met" or block["pc"] != BLOCK_MOVE:
        raise ValueError("BlockMove entry was not reached")
    first = block["cycles"]
    visited = []
    for count in range(1,7):
        row = run(exe,installed,media,["--until-pc",hex(DISPATCH),"--until-pc-after",str(first),
            "--until-pc-visits",str(count),"--inspect",f"{stop.CPU_PC}:4","--inspect",f"{FLAGS}:4"])
        if (row["status"] != "condition_met" or row["pc"] != DISPATCH or
                row["pc_visits"]["count"] != count):
            raise ValueError("dispatcher boundary not reached")
        pc, flags = row["memory_ranges"]
        if (pc["address"],len(pc["bytes"]),flags["address"],len(flags["bytes"])) != (stop.CPU_PC,8,FLAGS,8):
            raise ValueError("incorrect dispatcher observation extent")
        value = int.from_bytes(bytes.fromhex(pc["bytes"]),"little")
        category = "zero" if value == 0 else "startup-sectors" if 0x8000 <= value < 0x8400 else "elsewhere"
        visited.append((category,row["cycles"]))
        if category != "zero":
            continue
        if count == 1 or visited[-2][0] != "startup-sectors":
            raise ValueError("no immediately preceding in-sector dispatch")
        begin,end = visited[-2][1],row["cycles"]
        def hit(item):
            name,address = item
            result = run(exe,installed,media,["--until-pc",hex(address),"--until-pc-after",str(begin)],end)
            if result["status"] == "condition_met" and result["pc"] == address and begin < result["cycles"] < end:
                return name
            if result["status"] != "cycle_limit":
                raise ValueError("unexpected operation-boundary stop")
        entries = [*HANDLERS.items(), ("register_target",REGISTER_TARGET)]
        with ThreadPoolExecutor(max_workers=len(entries)) as pool:
            names = [name for name in pool.map(hit,entries) if name]
        register_target = "register_target" in names
        if register_target:
            names.remove("register_target")
        marker = bytes.fromhex(flags["bytes"])
        taken,call = (int.from_bytes(marker[i:i+2],"little") for i in (0,2))
        if taken not in (0,1) or call not in (0,1) or len(names)>1:
            raise ValueError("ambiguous transfer category")
        # Compare only our native report's address/access/width fields against
        # one independently identified interface. No guest data is requested.
        metadata_address = stop.REPORT_STATUS + 0x24
        prior = run(exe,installed,media,["--until-pc",hex(DISPATCH),"--until-pc-after",str(begin),
                    "--inspect",f"{metadata_address}:10"],begin+1)
        if (prior["status"] != "condition_met" or prior["pc"] != DISPATCH or prior["cycles"] != begin or
                prior["memory"]["address"] != metadata_address or len(prior["memory"]["bytes"]) != 20):
            raise ValueError("preceding dispatch metadata unavailable")
        read_vector = prior["memory"]["bytes"].lower() == "10080000010000000400"
        return dict(zero=True,dispatch_after_blockmove=count,preceding_dispatch_cycle=begin,
                    zero_dispatch_cycle=end,block_move_cycle=first,handler=names[0] if names else "unmatched",
                    branch_taken=bool(taken),subroutine=bool(call),register_target=register_target,
                    prior_data_read_long_at_0810=read_vector)
    return dict(zero=False,dispatches_checked=len(visited),block_move_cycle=first)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("emulator","installed","disk","output"):
        parser.add_argument("--"+name,type=Path,required=True)
    args = parser.parse_args()
    if sha(args.installed) != stop.INSTALLED or sha(args.emulator) != cold.EMULATOR:
        raise ValueError("unsupported installed runtime or emulator")
    if handoff.ROOT in args.disk.resolve().parents or sha(args.disk) != handoff.SELECTED:
        raise ValueError("requires the identified external System Disk")
    out = args.output.resolve()
    handoff.fresh(out)
    controls = {}
    with TemporaryDirectory(dir=out) as directory:
        media = Path(directory)/"transport.img"
        for name,setup,transfer,handler,taken,call,indirect,read in (
                ("jump","","4ef900000000","jump",True,False,False,False),
                ("call","","4eb900000000","jump",True,True,False,False),
                ("indirect-call","227c00000000","4e91","jump",True,True,True,False),
                ("vector-call","","22780810 4e91","jump",True,True,True,True),
                ("return","2f3c00000000","4e75","return",False,False,False,False),
                ("loop","","60fe",None,False,False,False,False)):
            # Before the transfer, run a genuine zero-length BlockMove. This
            # anchors all observations after startup and the BSS initialization.
            disk = cold.program_disk(bytes.fromhex(setup+"7000 a02e "+transfer))
            media.write_bytes(disk.ljust(1228800,b"\0"))
            result = measure(args.emulator,args.installed,media)
            if handler:
                if not (result["zero"] and result["dispatch_after_blockmove"] == (3 if read else 2) and
                        result["handler"] == handler and result["branch_taken"] == taken and
                        result["subroutine"] == call and result["register_target"] == indirect and
                        result["prior_data_read_long_at_0810"] == read):
                    raise ValueError("unexpected authored transfer: "+name)
            elif result["zero"]:
                raise ValueError("zero reported for the in-sector loop")
            controls[name] = result
        logical = import_module("Test-MfsVolumeMedia").dc42_data(args.disk)
        media.write_bytes(logical.ljust(1228800,b"\0"))
        carrier = sha(media)
        trials = [measure(args.emulator,args.installed,media) for _ in range(3)]
        if trials.count(trials[0]) != 3 or sha(media) != carrier:
            raise ValueError("selected observations or transport identity changed")
    if sha(args.disk) != handoff.SELECTED or sha(args.installed) != stop.INSTALLED or sha(args.emulator) != cold.EMULATOR:
        raise ValueError("input identity changed")
    report = dict(generated=controls,selected=trials,selected_sha256=handoff.SELECTED,
                  installed_sha256=stop.INSTALLED,emulator_sha256=cold.EMULATOR,runner_sha256=sha(Path(__file__)))
    (out/"report.json").write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")
    print(json.dumps(trials[0]))


if __name__ == "__main__":
    main()
