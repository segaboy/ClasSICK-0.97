#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Observe our linked ROM service entries and native dispatcher on the admitted System Disk."""
import argparse
from importlib import import_module
import json
from pathlib import Path
from tempfile import TemporaryDirectory

from m68k_windows_toolchain import sha

prior = import_module("Test-InstalledDiskStartup")
builder, observer = prior.builder, prior.observer
EMULATOR = "543767ae09f39d330803c05bd34311b3b3f485e53f00ec814c54c82d9c8a329f"
SEQUENCE_EMULATOR = "20c4e0e49372554e43c1409704ff51b54aca7f285cb93685dc5bb6c808905569"
MAC_ENTRIES = ("line_a_pc", "get_trap_address_pc", "set_trap_address_pc", "service_return_pc", "startup_stop_pc")


def mac_entries(manifest):
    entries = MAC_ENTRIES
    if "new_ptr_pc" in manifest["mac"]:
        entries += ("new_ptr_dispatch_pc", "new_ptr_success_pc", "new_ptr_failure_pc")
    if "mount_vol_pc" in manifest["mac"]:
        entries += ("mount_vol_pc", "mount_vol_success_pc", "mount_vol_failure_pc")
    if "block_move_pc" in manifest["mac"]:
        entries += ("block_move_pc", "block_move_return_pc", "block_move_error_pc")
    return entries


def check_inputs(exe, qualified, expected_report, source):
    receipt = qualified / "report.json"
    if sha(receipt) != expected_report:
        raise ValueError("generated qualification receipt differs")
    public = json.loads(receipt.read_text())
    bundle = qualified / "a"
    manifest = json.loads((bundle / "manifest.json").read_text())
    names = {builder.ROM, builder.INSTALLER}
    expected = dict(manifest["artifacts"])
    if (public["status"] != "generated-controls-pass" or sha(exe) != EMULATOR or public["emulator_sha256"] != EMULATOR or
            manifest["profile"] != "disk-startup-developer" or manifest["specification"] != "SPEC-0141" or
            set(expected) != names or manifest["sources"] != builder.source_hashes() or
            sha(qualified / "installed.img") != public["installed_sha256"] or
            public["installed_sha256"] != manifest["pc"]["installed_disk_sha256"]):
        raise ValueError("qualified runtime inputs differ")
    expected["manifest.json"] = public["manifest_sha256"]
    for name, digest in expected.items():
        if any(sha(qualified / twin / name) != digest for twin in ("a", "b")):
            raise ValueError("build twin or manifest identity differs")
    pcs = [manifest["mac"][name] for name in mac_entries(manifest)]
    if (len(set(pcs)) != len(pcs) or any(type(n) != int or n & 1 or not 0x400000 <= n < 0x410000 for n in pcs)
            or manifest["mac"]["line_a_pc"] != manifest["mac"]["exception_vectors"][8]):
        raise ValueError("expected distinct, linked Mac service boundaries")
    if source is not None and (builder.ROOT in source.parents or sha(source) != observer.SELECTED):
        raise ValueError("selected external media identity differs")
    return manifest


def mac_boundary(exe, manifest, rom, floppy):
    def run(*args):
        return observer.mac_summary(exe, rom, floppy, args)

    steps = 4096 if "new_ptr_pc" in manifest["mac"] else 128
    linked = {name: run("--until-pc", str(manifest["mac"][name])) for name in mac_entries(manifest)}
    result = dict(entry=run("--until-pc", "0x8002"), first=run("--until-mac-ram-steps", "0x8002:2:1"),
                  loaded_steps=run("--until-mac-ram-steps", f"0x8000:1024:{steps}"), linked_entries=linked)
    def after(name, event):
        return run("--until-pc", str(manifest["mac"][name]), "--until-pc-after", str(event["cycles"] + 1))

    # Only a return reached after the result can establish that this
    # particular call resumed the guest. Earlier services share the RTE.
    for station, return_key, next_key in (
            ("new_ptr_success_pc", "return_after_allocation", "next_line_a"),
            ("mount_vol_success_pc", "return_after_mount", "line_a_after_mount"),
            ("mount_vol_failure_pc", "return_after_mount_error", "line_a_after_mount_error"),
            ("block_move_return_pc", "return_after_block_move", "line_a_after_block_move")):
        event = linked.get(station)
        if not event or not event["condition_met"]:
            continue
        returned = after("service_return_pc", event)
        result[return_key] = returned
        if returned["condition_met"]:
            result[next_key] = after("line_a_pc", returned)
    return result


def native_boundary(exe, manifest, installed, carrier, target):
    pc = manifest["pc"]
    args = ["--boot-drive", "hard-disk", "--hard-disk", installed, "--floppy", carrier,
            "--until-pc", str(pc["startup_step_pc"]), "--until-pc-visits", str(target)]
    row = observer.guest(exe, "pc286", args, 250000000)
    stop = row.get("status")
    if stop not in ("condition_met", "halted", "cycle_limit", "machine_fault"):
        raise ValueError("unexpected native dispatcher stop")
    visits = row["pc_visits"]
    count = visits["count"]
    first, last = visits["first_cycle"], visits["last_cycle"]
    if (visits["address"] != pc["startup_step_pc"] or visits["target"] != target or type(count) != int or
            not 0 <= count <= target or (stop == "condition_met") != (count == target) or
            any(type(n) != int for n in (first, last)) or not 0 <= first <= last <= row["cycles"] or
            (count == 0 and (first or last))):
        raise ValueError("invalid dispatcher count")
    location, cycles = row["pc"], row["cycles"]
    if type(location) != int or not 0 <= location <= 0xffffff or type(cycles) != int or not 0 <= cycles <= 250000016:
        raise ValueError("invalid native observation")
    dispatch = dict(stop=stop, visits=count, pc=location, cycles=cycles, first_cycle=first, last_cycle=last)
    result = dict(entry=prior.pc_stop(exe, installed, carrier, ["--until-pc", str(pc["start_pc"])]),
                  dispatcher=dispatch, failure=prior.pc_stop(exe, installed, carrier, ["--until-post", "0xd2"]))
    for service in ("new_ptr", "mount_vol", "mount_vol_success", "mount_vol_failure", "block_move"):
        if service + "_pc" in pc:
            result[service] = prior.pc_stop(exe, installed, carrier, ["--until-pc", str(pc[service + "_pc"])])
    return result


def observe(exe, manifest, rom, installed, mac_disk, carrier, target):
    return dict(mac=mac_boundary(exe, manifest, rom, mac_disk),
                pc=native_boundary(exe, manifest, installed, carrier, target))


def service_sequence(exe, rom, disk, mac, separate, entry, success, returned, next_trap):
    # Use only addresses of public entry points in our own linked ROM.
    pcs = [mac[key] for key in (entry, success, "service_return_pc", "line_a_pc")]
    row = observer.guest(exe, "mac128k", ["--rom", rom, "--floppy", disk, "--until-pc-sequence",
                                         ":".join(map(str, pcs))])
    seq = row.get("pc_sequence", {})
    count, cycles = seq.get("count"), seq.get("cycles")
    if (seq.get("addresses") != pcs or type(count) != int or not 0 <= count <= len(pcs) or
            not isinstance(cycles, list) or len(cycles) != count or
            any(type(c) != int or not 0 <= c <= 16000000 for c in cycles) or
            any(a >= b for a, b in zip(cycles, cycles[1:])) or
            row.get("status") not in ("condition_met", "cycle_limit", "machine_fault", "halted") or
            (row["status"] == "condition_met") != (count == len(pcs))):
        raise ValueError("invalid ordered service observation")
    links = separate["linked_entries"]
    expected = []
    for event in (links[entry], links[success], separate.get(returned), separate.get(next_trap)):
        if not event or not event["condition_met"]:
            break
        expected.append(event["cycles"])
    if cycles != expected:
        raise ValueError("single cold run differs from independently replayed service sequence")
    return dict(matched=count, cycles=cycles, stop=row["status"])


def record_sequences(exe, rom, disk, mac, trial):
    for key, entry, success, returned, next_trap in (
            ("mount_sequence", "mount_vol_pc", "mount_vol_success_pc", "return_after_mount", "line_a_after_mount"),
            ("block_move_sequence", "block_move_pc", "block_move_return_pc", "return_after_block_move", "line_a_after_block_move")):
        if entry in mac:
            trial[key] = service_sequence(exe, rom, disk, mac, trial["mac"], entry, success, returned, next_trap)


def native_service_sequence(exe, installed, carrier, pc, separate):
    services = ("new_ptr", "mount_vol", "mount_vol_success", "block_move")
    addresses = [pc[name + "_pc"] for name in services] + [pc["startup_step_pc"]]
    row = observer.guest(exe, "pc286", ["--boot-drive", "hard-disk", "--hard-disk", installed,
                         "--floppy", carrier, "--until-pc-sequence", ":".join(map(str, addresses))], 250000000)
    trace = row["pc_sequence"]
    cycles = trace["cycles"]
    if (trace["addresses"] != addresses or type(trace["count"]) != int or not isinstance(cycles, list)
            or trace["count"] != len(cycles) or len(cycles) > len(addresses)
            or any(type(c) != int or not 0 <= c <= 250000016 for c in cycles)
            or any(a >= b for a, b in zip(cycles, cycles[1:]))
            or row["status"] not in ("condition_met", "cycle_limit", "halted", "machine_fault")
            or (row["status"] == "condition_met") != (len(cycles) == len(addresses))):
        raise ValueError("invalid native service sequence")
    for name, cycle in zip(services, cycles):
        if separate[name]["stop"] != "condition_met" or separate[name]["cycles"] != cycle:
            raise ValueError("native callback differs from the independent cold replay")
    return dict(matched=len(cycles), cycles=cycles, stop=row["status"])


def run(args):
    exe, qualified = [p.resolve(strict=True) for p in (args.emulator, args.qualification)]
    source = args.disk.resolve(strict=True) if args.disk else None
    manifest = check_inputs(exe, qualified, args.qualification_sha256, source)
    sequence_exe = args.sequence_emulator.resolve(strict=True) if args.sequence_emulator else None
    if not 1 <= args.selected_dispatch_limit <= 65535:
        raise ValueError("selected dispatcher visit limit must fit in the range 1 through 65535")
    if sequence_exe and (sha(sequence_exe) != SEQUENCE_EMULATOR or "mount_vol_pc" not in manifest["mac"]):
        raise ValueError("expected qualified sequence executable and mount-capable ROM")
    out = args.output.resolve()
    observer.fresh(out)
    bundle = qualified / "a"
    rom = bundle / builder.ROM
    expected = manifest["pc"]["installed_disk_sha256"]
    with TemporaryDirectory(dir=out) as temporary:
        work = Path(temporary)
        installed = prior.install(exe, bundle / builder.INSTALLER, expected, work)
        # The common fixture exercises GetTrapAddress before a deliberate
        # illegal instruction. On allocation-capable builds it also requires
        # noErr, a nonnull pointer, and a successful write and readback.
        fixture = observer.original.fixture(0)
        expect_visits = 4
        control = bytes.fromhex("7046 a146")
        allocator = "new_ptr_pc" in manifest["mac"]
        mount = "mount_vol_pc" in manifest["mac"]
        move = "block_move_pc" in manifest["mac"]
        if move != ("block_move_pc" in manifest["pc"]):
            raise ValueError("expected paired BlockMove entries")
        if allocator != ("new_ptr_pc" in manifest["pc"]):
            raise ValueError("expected paired allocation entries")
        if mount != ("mount_vol_pc" in manifest["pc"]) or (mount and not allocator):
            raise ValueError("expected paired mount entries after allocation")
        if allocator:
            control += bytes.fromhex("7010 a11e 6702 4afc 2208 6602 4afc "
                                     "20bc 4a613731 0c90 4a613731 6702 4afc")
            expect_visits = 12
        if mount:
            # Keep both boot sectors and supply the separate allocation map,
            # directory and file data of an independently authored MFS disk.
            media, _ = import_module("Test-MfsVolumeMedia").original_media()
            fixture[1024:] = media[1024:]
            # Use an explicit drive, then require success, ioResult = 0 and
            # a negative volume reference before the intentional final stop.
            control += bytes.fromhex("207c 00009800 317c 0001 0016 a00f 6702 4afc "
                                     "4a68 0010 6702 4afc 4a68 0016 6b02 4afc 7046 a146")
            expect_visits += 10
        if move:
            # Shift three bytes one place to the right. A forward-only copy
            # repeats the first byte and takes the deliberate failure branch.
            control += bytes.fromhex("207c 00009400 20bc 12345678 227c 00009401 "
                                     "7003 a02e 6702 4afc 0c90 12123456 6702 4afc 7046 a146")
            expect_visits += 10
        control += bytes.fromhex("4afc")
        fixture[510:510+len(control)] = control
        raw, carrier = work / "fixture.raw", work / "transport.img"
        raw.write_bytes(fixture)
        carrier.write_bytes(fixture.ljust(1228800, b"\0"))
        fixture_id, transport_id = sha(raw), sha(carrier)
        positive = observe(exe, manifest, rom, installed, raw, carrier, 128)
        linked = positive["mac"]["linked_entries"]
        native = positive["pc"]
        if (not positive["mac"]["entry"]["condition_met"] or positive["mac"]["first"]["pc"] != 0x81fe or
                any(not linked[key]["condition_met"] for key in ("line_a_pc", "get_trap_address_pc", "service_return_pc")) or
                linked["set_trap_address_pc"]["condition_met"] or
                native["entry"]["stop"] != "condition_met" or native["dispatcher"]["visits"] != expect_visits or
                native["dispatcher"]["stop"] != "halted" or native["failure"].get("startup_post") != 0xd2 or
                native["failure"]["stop"] != "condition_met" or sha(raw) != fixture_id or sha(carrier) != transport_id):
            raise ValueError("independent generated service or dispatcher control differs")
        if allocator:
            end_pc = 0x8000 + 510 + len(control) - 2
            if (not linked["new_ptr_dispatch_pc"]["condition_met"] or
                    not positive["mac"].get("return_after_allocation", {}).get("condition_met") or
                    linked["new_ptr_failure_pc"]["condition_met"] or
                    positive["mac"]["loaded_steps"]["last_pc"] != end_pc or
                    native["new_ptr"]["stop"] != "condition_met"):
                raise ValueError("allocation fixture failed to reach its checked continuation")
        if mount and (not linked["mount_vol_pc"]["condition_met"] or
                      not positive["mac"].get("line_a_after_mount", {}).get("condition_met") or
                      linked["mount_vol_failure_pc"]["condition_met"] or native["mount_vol"]["stop"] != "condition_met"):
            raise ValueError("mount fixture failed to return a mounted volume")
        if move and (not linked["block_move_pc"]["condition_met"] or
                     not positive["mac"].get("line_a_after_block_move", {}).get("condition_met") or
                     linked["block_move_error_pc"]["condition_met"] or native["block_move"]["stop"] != "condition_met"):
            raise ValueError("BlockMove fixture failed to reach its checked continuation")
        if sequence_exe:
            record_sequences(sequence_exe, rom, raw, manifest["mac"], positive)
            if move:
                positive["native_service_sequence"] = native_service_sequence(sequence_exe, installed, carrier, manifest["pc"], native)
                if positive["native_service_sequence"]["matched"] != 5 or native["mount_vol_failure"]["stop"] == "condition_met":
                    raise ValueError("authored caller did not resume after the native BlockMove")
        trials = []
        if source:
            carrier.write_bytes(prior.dc42_data(source).ljust(1228800, b"\0"))
            transport_id = sha(carrier)
            for _ in range(3):
                trial = observe(exe, manifest, rom, installed, source, carrier, args.selected_dispatch_limit)
                if sequence_exe:
                    record_sequences(sequence_exe, rom, source, manifest["mac"], trial)
                    if move:
                        trial["native_service_sequence"] = native_service_sequence(sequence_exe, installed, carrier, manifest["pc"], trial["pc"])
                trials.append(trial)
        if sequence_exe and sha(sequence_exe) != SEQUENCE_EMULATOR:
            raise ValueError("sequence executable identity changed")
        if any(trial != trials[0] for trial in trials[1:]) or sha(installed) != expected or sha(carrier) != transport_id:
            raise ValueError("selected repetitions or disk identities differ")
    check_inputs(exe, qualified, args.qualification_sha256, source)
    report = dict(status="bounded-observation" if source else "generated-controls-pass",
                  qualification_sha256=args.qualification_sha256, emulator_sha256=sha(exe), installed_sha256=expected,
                  artifacts=manifest["artifacts"], manifest_sha256=sha(bundle / "manifest.json"),
                  observation_scripts={Path(mod.__file__).name:sha(Path(mod.__file__)) for mod in (prior, observer)},
                  runner_sha256=sha(Path(__file__)), control_sha256=fixture_id, generated=positive, selected=trials)
    if sequence_exe:
        report["sequence_emulator_sha256"] = SEQUENCE_EMULATOR
    if source:
        report["selected_sha256"] = observer.SELECTED
        report["selected_dispatch_limit"] = args.selected_dispatch_limit
    if mount:
        report["observation_scripts"]["Test-MfsVolumeMedia.py"] = sha(Path(import_module("Test-MfsVolumeMedia").__file__))
    (out / "report.json").write_text(json.dumps(report, indent=2)+"\n", encoding="utf-8")
    print(report["status"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("emulator", "qualification", "output"):
        parser.add_argument("--"+name, type=Path, required=True)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--disk", type=Path)
    mode.add_argument("--generated-only", action="store_true", help="run just the authored control on both targets")
    parser.add_argument("--qualification-sha256", required=True)
    parser.add_argument("--sequence-emulator", type=Path)
    parser.add_argument("--selected-dispatch-limit", type=int, default=128,
                        help="stop counting at this many native dispatcher visits on the selected disk")
    run(parser.parse_args())
