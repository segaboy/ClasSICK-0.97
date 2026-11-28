#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Observe stack and public graphics-global use between JScrnSize's RTS and HideCursor."""
import argparse
from importlib import import_module
import json
from pathlib import Path
import struct
from tempfile import TemporaryDirectory

from m68k_windows_toolchain import sha

screens = import_module("Test-MacScreenSizeCandidates")
labels = import_module("Test-StartupServiceLabels")
ROM = "29945ea0c66ca0895718f19f0689fe8f49438db99495dae7e5e416dbd94a9b67"
MANIFEST = "b6fbead9e8c5250933b9d8429d82b098a03e3143be617123e2435e9027df689c"
WORDS = {"base": 0x2700, "extend": 0x2710, "ipl": 0x2600}
WRITE_EMULATOR = "ae8d7e3e86938e7d932ff1a00e704f2b7276594571d958d18d6808e7c6b5fd75"
GLOBALS = {
    "MemTop": (0x108, 4), "JHideCursor": (0x800, 4), "JShowCursor": (0x804, 4),
    "JScrnSize": (0x810, 4), "ScrnBase": (0x824, 4), "CrsrState": (0x8d0, 2),
}


def offsets(reads, base, low, high):
    # Width in bytes. Original addresses and read values are never published.
    return [[r["address"]-base, r["width"]] for r in reads if low <= r["address"]-base < high]


def globals_at(row):
    view = row["memory_ranges"]
    if len(view) != len(GLOBALS):
        raise ValueError("incomplete public-global observation")
    result = {}
    for (key,(address,width)), value in zip(GLOBALS.items(), view):
        if value["address"] != address or len(value["bytes"]) != width*2:
            raise ValueError("incorrect public-global observation extent")
        result[key] = value["bytes"]
    return result


def pointer_windows(entry_bytes, caller_sp, reads, writes):
    pointers = struct.unpack(">II", entry_bytes)
    targets = []
    for pointer in pointers:
        phys = pointer & 0x1ffff
        ram = 0 < pointer < 0x400000 and phys <= 0x20000-8
        def matches(events):
            # A bus cycle may straddle the edge of this eight-byte interval.
            return [[offset, r["width"]] for r in events if r["address"] < 0x400000
                    and (offset := (r["address"] & 0x1ffff)-phys) < 8 and offset+r["width"] > 0]
        targets.append(dict(region=("direct-ram" if pointer < 0x20000 else "mirrored-ram") if ram else "outside",
                            even=not bool(pointer & 1), near_caller_sp=ram and abs(phys-caller_sp) <= 64,
                            reads=matches(reads) if ram else None, writes=matches(writes) if ram else None))
    return dict(distinct=pointers[0] != pointers[1], targets=targets)


def observe(exe, rom, disk, prefix, layout, writes=False, sample_state=False, pointer_slots=False):
    inspect = [item for address,width in GLOBALS.values() for item in ("--inspect", f"{address}:{width}")]
    options = ["--mac-cpu-state", "1", "--mac-exception-vector", "1", *inspect]
    before = screens.stop(exe, rom, disk, prefix, options)
    if before is None:
        raise ValueError("callback RTS not reached")
    end = [*prefix, layout["line_a_pc"]]
    enable_writes = ["--mac-transfer-writes", "1"] if writes else []
    after = screens.stop(exe, rom, disk, end,
                         [*options, "--mac-transfer-origin", str(before["cycles"]), *enable_writes])
    level = screens.stop(exe, rom, disk, [*end, layout["hide_cursor_level_pc"]], ["--mac-exception-vector", "1"])
    if not after or not level:
        raise ValueError("expected Line A and native HideCursor body")
    exception = after["mac_exception"]
    if (exception["entry_vector"] != 10 or exception["count"] != before["mac_exception"]["count"]+1 or
            level["mac_exception"]["count"] != exception["count"] or
            level["pc_sequence"]["cycles"][:-1] != after["pc_sequence"]["cycles"] or
            after["pc_sequence"]["cycles"][:-1] != before["pc_sequence"]["cycles"]):
        raise ValueError("could not establish the immediately following service")
    trace = after["mac_transfer"]
    if trace["dropped"] or trace["kind"] != "exception" or trace["steps"] < 2:
        raise ValueError("incomplete data-space window")
    reads = trace["reads"]
    sp = before["cpu"]["a"][7]
    caller_sp = sp+4
    if not 8 <= sp <= 0x20000-20:
        raise ValueError("callback stack outside profile")
    # Step 1 is the diagnostic's RTS. The final step stacks the six-byte
    # 68000 exception frame and fetches vector 10. Exclude both from the
    # caller window. Check the exact bus addresses for these two boundaries.
    if ([(r["address"],r["width"]) for r in reads if r["step"] == 1] != [(sp,2),(sp+2,2)] or
            [(r["address"],r["width"]) for r in reads if r["step"] == trace["steps"]] != [(40,2),(42,2)]):
        raise ValueError("unexpected return or exception reads")
    caller_reads = [r for r in reads if 1 < r["step"] < trace["steps"]]
    slots = {key: matched for key,(address,width) in GLOBALS.items()
             if (matched := offsets(caller_reads, address, 0, width))}
    # The compared A0 comes from the preserving callback or from a diagnostic
    # which changes only D0. Match bus events, without dereferencing A0.
    a0 = before["cpu"]["a"][0]
    a0_ram = 0 < a0 < 0x400000 and (a0 & 0x1ffff) <= 0x20000-16
    a0_offsets = None
    if a0_ram:
        a0_offsets = [[(r["address"] & 0x1ffff)-(a0 & 0x1ffff), r["width"]] for r in caller_reads
                      if r["address"] < 0x400000 and 0 <= (r["address"] & 0x1ffff)-(a0 & 0x1ffff) < 16]
    earlier, later = globals_at(before), globals_at(after)
    result = dict(service="HideCursor", caller_steps=trace["steps"]-2,
                elapsed_rts_to_vector_cycles=after["cycles"]-before["cycles"],
                caller_data_reads=len(caller_reads),
                stack_delta_after_rts=after["cpu"]["a"][7]+6-caller_sp,
                caller_stack_reads=offsets(caller_reads, caller_sp, -8, 16),
                a0_ram_window=a0_ram, a0_window_reads=a0_offsets,
                public_global_reads=slots, changed_public_globals=[k for k in GLOBALS if earlier[k] != later[k]])
    if writes:
        block_rte = prefix[:2]
        start = screens.stop(exe, rom, disk, block_rte)
        if not start:
            raise ValueError("pre-call BlockMove RTE not reached")
        # Stop before any diagnostic instructions, including our own stack
        # substitution. The return-address write belongs to the caller's JSR.
        fields = ["--mac-cpu-state", "1", "--inspect", f"{caller_sp}:8"] if pointer_slots else []
        call = screens.stop(exe, rom, disk, [*block_rte, screens.CALLBACK],
                            ["--mac-transfer-origin", str(start["cycles"]), *enable_writes, *fields])
        if not call:
            raise ValueError("callback entry not reached")
        prior = call["mac_transfer"]
        if (prior["kind"] != "jsr_indirect" or prior["writes_dropped"] or
                trace["writes_dropped"] or start["pc_sequence"]["cycles"] != before["pc_sequence"]["cycles"][:2]):
            raise ValueError("incomplete pre-call writes")
        pushed_return = [r for r in prior["writes"] if r["step"] == prior["steps"]]
        if sorted((r["address"],r["width"]) for r in pushed_return) != [(sp,2),(sp+2,2)]:
            raise ValueError("unexpected JSR return-slot writes")
        prior_writes = [r for r in prior["writes"] if r["step"] < prior["steps"]]
        after_writes = [r for r in trace["writes"] if 1 < r["step"] < trace["steps"]]
        if pointer_slots:
            span = call["memory"]
            covered = offsets(prior_writes, caller_sp, 0, 8)
            if (call["cpu"]["a"][7] != sp or span["address"] != caller_sp or
                    len(span["bytes"]) != 16 or sorted(covered) != [[0,2],[2,2],[4,2],[6,2]]):
                raise ValueError("could not establish both prewritten slots at callback entry")
            result["entry_slot_windows"] = pointer_windows(bytes.fromhex(span["bytes"]), caller_sp,
                                                           caller_reads, after_writes)
        result["writes"] = dict(before_call_stack=offsets(prior_writes, caller_sp, -8, 16),
                                after_return_stack=offsets(after_writes, caller_sp, -8, 16),
                                after_return_count=len(after_writes),
                                public_global_writes={k:m for k,(a,n) in GLOBALS.items()
                                                      if (m := offsets(after_writes, a, 0, n))})
        if a0_ram:
            result["writes"]["a0_window_writes"] = [
                [(r["address"] & 0x1ffff)-(a0 & 0x1ffff), r["width"]] for r in after_writes
                if r["address"] < 0x400000 and 0 <= (r["address"] & 0x1ffff)-(a0 & 0x1ffff) < 16]
    snapshot = None
    if sample_state:
        # This word is the documented 68000 SR field of the just-delivered
        # exception frame. Keep its value and stopped registers transient.
        frame = after["cpu"]["a"][7]
        if not 0 < frame <= 0x20000-6 or frame % 2:
            raise ValueError("invalid exception-frame span")
        checked = screens.stop(exe, rom, disk, end, ["--inspect", f"{frame}:2"])
        if (checked["pc_sequence"] != after["pc_sequence"] or checked["memory"]["address"] != frame or
                len(checked["memory"]["bytes"]) != 4):
            raise ValueError("status-word replay disagrees")
        entry = screens.stop(exe, rom, disk, [*prefix[:-1], screens.CALLBACK], ["--mac-cpu-state", "1"])
        if any(entry["cpu"][key] != before["cpu"][key] for key in ("d", "a", "sr")):
            raise ValueError("diagnostic stack substitution changed register state")
        snapshot = ({f"{bank.upper()}{i}":value for bank in ("d", "a")
                     for i,value in enumerate(after["cpu"][bank])}, int(checked["memory"]["bytes"], 16))
    return result, snapshot


def fixture(prep, consumer):
    # Zero-length BlockMove supplies an owned pre-call measurement boundary.
    return labels.fixture(bytes.fromhex("7000 a02e "+prep+" 207c00009400 20bc55667788 26780810 4e93 "+
                                        consumer+" a852 60fe"))


def prefix(layout, endpoint):
    return [layout["block_move_return_pc"], layout["service_return_pc"], endpoint]


def check_controls(exe, rom, disk, endpoint, layout, writes):
    # Reserve two stack longwords, supply a separate RAM argument in A0, and
    # make a genuine JSR through $0810. All consumers here are disk-owned.
    init = "2f3c 11223344 2f3c 41524353"
    cases = [
        ("discard", "4fef0008", 8, [], [], {}, []),
        ("stack", "241f 362f0002", 4, [[0,2],[2,2],[6,2]], [], {}, []),
        ("a0-scrnbase", "34280002 26380824 4fef0008", 8, [], [[2,2]],
         {"ScrnBase": [[0,2],[2,2]]}, []),
        ("global-write", "33fcffa3000008d0 4fef0008", 8, [], [], {}, ["CrsrState"]),
    ]
    checks = {}
    for case, consumer, delta, stack, pointer, slots, changed in cases:
        reserve_only = case == "discard"
        disk.write_bytes(fixture("4fef fff8" if reserve_only else init, consumer))
        result,_ = observe(exe, rom, disk, prefix(layout, endpoint), layout, writes)
        if (not result["a0_ram_window"] or result["stack_delta_after_rts"] != delta or
                result["caller_stack_reads"] != stack or result["a0_window_reads"] != pointer or
                result["public_global_reads"] != slots or result["changed_public_globals"] != changed):
            raise ValueError("authored control did not match "+case)
        if writes:
            w = result["writes"]
            expected = [] if reserve_only else [[0,2],[2,2],[4,2],[6,2]]
            if (sorted(w["before_call_stack"]) != expected or w["after_return_stack"] or
                    w["public_global_writes"] != ({"CrsrState": [[0,2]]} if changed else {})):
                raise ValueError("authored write control did not match "+case)
        checks[case] = dict(fixture_sha256=sha(disk), observation=result)
    if writes:
        # PEA places a near-stack target in slot two. Both targets remain
        # separate from the physical slots themselves and from the JSR frame.
        args = "486f0010 2f3c00009940"
        for case, displacements in (("inside", (2,4,6,0)), ("outside", (8,10,12,14))):
            x,y,z,t = displacements
            access = f"2457 286f0004 3a2a{x:04x} 3545{y:04x} 3a2c{z:04x} 3945{t:04x} 4fef0008"
            disk.write_bytes(fixture(args, access))
            result,_ = observe(exe, rom, disk, prefix(layout, endpoint), layout, True, pointer_slots=True)
            observation = result["entry_slot_windows"]
            wanted = [dict(region="direct-ram", even=True, near_caller_sp=near,
                           reads=[[r,2]] if case == "inside" else [], writes=[[w,2]] if case == "inside" else [])
                      for near,r,w in ((False,x,y), (True,z,t))]
            if observation != dict(distinct=True, targets=wanted):
                raise ValueError("authored pointer window did not match "+case)
            checks["pointer-"+case] = dict(fixture_sha256=sha(disk), observation=observation)
    return checks


def substitute(image, word):
    # Save SR, write ONLY the first caller word (now SP+6), then restore CCR.
    # All probes keep S set, trace clear and the modeled VIA/SCC interrupts masked.
    data, address = screens.diagnostic(image, "preserve")
    body = bytes.fromhex("40e7 3f7c") + struct.pack(">H", word) + bytes.fromhex("0006 44df 4e75")
    offset = address-screens.BASE
    data[offset:offset+len(body)] = body
    return data, address+len(body)-2


def dependence(states):
    regs, base_sr = states["base"]
    return {name:dict(
        changed_registers=[key for key in regs if values[key] != regs[key]],
        changed_status_bits=[bit for bit,mask in (("X",16),("N",8),("Z",4),("V",2),("C",1),
                                                   ("IPL",0x700),("S",0x2000),("T",0x8000))
                             if (sr ^ base_sr) & mask],
        register_low_word_tracks=[key for key in regs if values[key] != regs[key] and
                                  (values[key] & 0xffff) == WORDS[name] and (regs[key] & 0xffff) == WORDS["base"]])
            for name,(values,sr) in states.items() if name != "base"}


def run(args):
    package, exe, media, out = [p.resolve() for p in (args.package, args.emulator, args.disk, args.output)]
    original, manifest = package/"disk-startup-mac128k.rom", package/"manifest.json"
    emulator_sha = sha(exe)
    writes = args.writes
    if (sha(original), sha(manifest), emulator_sha) != (ROM, MANIFEST, WRITE_EMULATOR if writes else screens.EMU):
        raise ValueError("unexpected normal product or observer")
    screens.handoff.fresh(out)
    layout = json.loads(manifest.read_bytes())["mac"]
    checks, selected, roms = {}, {}, {}
    with TemporaryDirectory(dir=out) as tmp:
        work = Path(tmp)
        variants = {}
        for mode in ("preserve", "d0-point", *WORDS):
            original_bytes = original.read_bytes()
            image, endpoint = (substitute(original_bytes, WORDS[mode]) if mode in WORDS else
                               screens.diagnostic(original_bytes, mode))
            rom = work/(mode+".rom")
            rom.write_bytes(image)
            variants[mode] = rom, endpoint
            if mode not in WORDS:
                checks[mode] = check_controls(exe, rom, work/"authored.img", endpoint, layout, writes)
            roms[mode] = sha(rom)
        for consumer, code in (("register", "3a1f"), ("status", "46df"), ("discard", "4fef0002")):
            states = {}
            authored = work/"authored.img"
            authored.write_bytes(fixture("3f3c2700", code))
            for mode in WORDS:
                rom,endpoint = variants[mode]
                row,states[mode] = observe(exe, rom, authored, prefix(layout, endpoint), layout, writes, True)
                if (row["stack_delta_after_rts"] != 2 or
                        row["caller_stack_reads"] != ([] if consumer == "discard" else [[0,2]])):
                    raise ValueError("unexpected stack consumption in "+consumer)
            changes = dependence(states)
            for mode,bits in (("extend", ["X"]), ("ipl", ["IPL"])):
                if (changes[mode]["changed_status_bits"] != (bits if consumer == "status" else []) or
                        changes[mode]["changed_registers"] != (["D5"] if consumer == "register" else []) or
                        changes[mode]["register_low_word_tracks"] != (["D5"] if consumer == "register" else [])):
                    raise ValueError("stack substitution control differs for "+consumer)
            checks["stack-"+consumer] = dict(fixture_sha256=sha(authored), comparisons=changes)
        if labels.ROOT in media.parents or sha(media) != screens.handoff.SELECTED:
            raise ValueError("unrecognized external disk")
        states = {}
        for mode,(rom, endpoint) in variants.items():
            samples = [observe(exe, rom, media, prefix(layout, endpoint), layout, writes, mode in WORDS,
                               pointer_slots=writes)
                       for _ in range(3)]
            if any(row != samples[0] for row in samples) or sha(rom) != roms[mode]:
                raise ValueError("cold observations or disposable image differed")
            selected[mode] = [row for row,_ in samples]
            if mode in WORDS:
                states[mode] = samples[0][1]
        selected["stack_word_comparisons"] = dependence(states)
    if (sha(original), sha(manifest), sha(exe), sha(media)) != (ROM, MANIFEST, emulator_sha, screens.handoff.SELECTED):
        raise ValueError("input changed during observation")
    labels.write_json(out/"report.json", dict(status="bounded-screen-caller-observation",
        normal_rom_sha256=ROM, manifest_sha256=MANIFEST, emulator_sha256=emulator_sha, writes_enabled=writes,
        selected_sha256=screens.handoff.SELECTED, runner_sha256=sha(Path(__file__)),
        diagnostics=roms, controls=checks, original=selected))
    print("Generated controls and selected cold starts passed")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("package", "emulator", "disk", "output"):
        parser.add_argument("--"+name, type=Path, required=True)
    parser.add_argument("--writes", action="store_true", help="use the qualified Mac write observer")
    run(parser.parse_args())
