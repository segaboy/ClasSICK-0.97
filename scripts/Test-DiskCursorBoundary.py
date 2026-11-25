#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Compare the normal products and a returning screen callback on the same disk."""
import argparse
from importlib import import_module
from pathlib import Path
from tempfile import TemporaryDirectory

from m68k_windows_toolchain import sha
from pc286_hard_disk_loader import DISK_BYTES

pair = import_module("Test-StartupServiceBoundary")
labels = import_module("Test-StartupServiceLabels")
screens = import_module("Test-MacScreenSizeCandidates")
media = import_module("Test-MfsVolumeMedia")
build, boot = pair.builder, pair.observer


def install_probe(exe, installer, fixed, expected, blank):
    blank.write_bytes(bytes(DISK_BYTES))
    keys = []
    for i, key in enumerate((0x43, 0x31, 0x1b, 0x2c, 0x1c, 0x4b, 0x4b, 0x5a)):
        for delay, value in ((0, key), (10000, 0xf0), (20000, key)):
            keys.extend(["--scancode", f"{10000000 + i*100000 + delay}:{value}"])
    row = boot.guest(exe, "pc286", ["--floppy", installer, "--hard-disk", blank, "--disk-out", fixed,
                                  "--until-post", "0xac", *keys], 600000000)
    if row["status"] != "condition_met" or sha(fixed) != expected:
        raise ValueError("screen-probe installer did not produce its expected fixed disk")


def observe(exe, machine, runtime, disk, symbols):
    pc = machine == "pc286"
    arguments = (["--boot-drive", "hard-disk", "--hard-disk", runtime] if pc else ["--rom", runtime])
    level = 0x308d0 if pc else 0x8d0
    pcs = [symbols["block_move_pc"], symbols["hide_cursor_level_pc"],
           symbols["startup_step_pc" if pc else "cursor_level_return_pc"]]
    row = boot.guest(exe, machine, [*arguments, "--floppy", disk, "--until-pc-sequence",
                     ":".join(map(str, pcs)), "--inspect", f"{level}:2"], 250000000 if pc else 16000000)
    trace, view = row["pc_sequence"], row["memory"]
    if (trace["addresses"] != pcs or trace["count"] != len(trace["cycles"]) or
            trace["count"] not in (1, 3) or view["address"] != level or
            row["status"] not in ("condition_met", "cycle_limit", "halted", "machine_fault") or
            (trace["count"] == 3) != (row["status"] == "condition_met")):
        raise ValueError("invalid or incomplete ordered cursor observation")
    if trace["count"] == 3 and row["pc"] != pcs[-1]:
        raise ValueError("unexpected end of the cursor return sequence")
    return dict(status=row["status"], checkpoints=trace["count"], cycles=trace["cycles"], level=view["bytes"].lower())


def pc_open_request(exe, fixed, original, temp):
    # The stack-resident native report belongs to this exact Watcom payload.
    # Read its status and compare its service word only to the published PBOpen.
    if sha(fixed) != "f6bf872ca15c4b94585ac915660a9fbe545918fde10a0c8febd41272637c1c93":
        raise ValueError("unqualified 286 report layout")
    carrier = temp / "open-transport.img"
    def at_stop():
        row = boot.guest(exe, "pc286", ["--boot-drive", "hard-disk", "--hard-disk", fixed,
                         "--floppy", carrier, "--until-post", "0xd2",
                         "--inspect", "0x1ffc2:1", "--inspect", "0x1ffc8:2"], 250000000)
        if row["status"] != "condition_met" or row["post"] != 0xd2 or row["cs"] != 0x1000:
            raise ValueError("native failure marker missing")
        status, service = row["memory_ranges"]
        if (status["address"], len(status["bytes"]), service["address"], len(service["bytes"])) != (0x1ffc2,2,0x1ffc8,4):
            raise ValueError("unexpected native report fields")
        return dict(pbopen=service["bytes"].lower() == "00a0", policy_refusal=status["bytes"] == "06",
                    unsupported_instruction=status["bytes"] == "04", cycles=row["cycles"])

    controls = {}
    for name, code, expected in (("PBOpen", "a000", (True, True, False)),
                                  ("PBClose", "a001", (False, True, False)),
                                  ("earlier-refusal", "4a48 a000", (False, False, True))):
        carrier.write_bytes(labels.fixture(bytes.fromhex(code)).ljust(1228800, b"\0"))
        row = at_stop()
        if (row["pbopen"], row["policy_refusal"], row["unsupported_instruction"]) != expected:
            raise ValueError("native PBOpen control failed: " + name)
        controls[name] = row
    carrier.write_bytes(media.dc42_data(original).ljust(1228800, b"\0"))
    identity = sha(carrier)
    trials = [at_stop() for _ in range(3)]
    if trials.count(trials[0]) != 3 or not (trials[0]["pbopen"] and trials[0]["policy_refusal"]) or sha(carrier) != identity:
        raise ValueError("native original-disk PBOpen refusal did not repeat")
    return dict(controls=controls, selected=trials, carrier_sha256=identity)


def run(args):
    exe, seq, disk, package = (p.resolve(strict=True) for p in
        (args.emulator, args.sequence_emulator, args.disk, args.qualification))
    normal = pair.check_inputs(exe, package, args.qualification_sha256, disk)
    if sha(seq) != pair.SEQUENCE_EMULATOR:
        raise ValueError("unqualified sequence observer")
    out = args.output.resolve()
    boot.fresh(out)
    twins = [build.build(args.m68k_bin, args.tool_root, args.assembler, out / twin, screen_probe=True)
             for twin in ("a", "b")]
    probe = twins[0]
    if (probe != twins[1] or probe["profile"] != "disk-startup-screen-probe" or
            probe["artifacts"][build.ROM] != normal["artifacts"][build.ROM] or
            probe["pc"]["installed_disk_sha256"] == normal["pc"]["installed_disk_sha256"]):
        raise ValueError("diagnostic twins or control product identities differ")
    normal_rom, fixed = package / "a" / build.ROM, package / "installed.img"
    with TemporaryDirectory(dir=out) as tmp:
        temp = Path(tmp)
        probe_rom, probe_fixed = temp / "returning.rom", temp / "installed.img"
        image, _ = screens.diagnostic(normal_rom.read_bytes(), "preserve")
        probe_rom.write_bytes(image)
        install_probe(exe, out / "a" / build.INSTALLER, probe_fixed, probe["pc"]["installed_disk_sha256"], temp / "blank.img")
        paths = {"mac128k": (normal_rom, probe_rom), "pc286": (fixed, probe_fixed)}
        identities = {p: sha(p) for runtimes in paths.values() for p in runtimes}
        generated, selected = {}, {}
        for name, trap in (("cursor", "a852"), ("no-cursor", "4e71"), ("selected", None)):
            logical = (media.dc42_data(disk) if trap is None else labels.fixture(
                bytes.fromhex("7000 a02e 20780810 2208 6704 4e90 " + trap + " 60fe")))
            raw, carrier = temp / "authored.raw", temp / "transport.img"
            if trap is not None:
                raw.write_bytes(logical)
            carrier.write_bytes(logical.ljust(1228800, b"\0"))
            transport_hash = sha(carrier)
            for machine, runtimes in paths.items():
                pc = machine == "pc286"
                floppy = carrier if pc else disk if trap is None else raw
                for i, runtime in enumerate(runtimes):
                    config = "screen-returns" if i else "normal"
                    symbols = (probe if pc and i else normal)["pc" if pc else "mac"]
                    rows = [observe(seq, machine, runtime, floppy, symbols) for _ in range(3 if trap is None else 1)]
                    if any(row != rows[0] for row in rows[1:]):
                        raise ValueError("original disk cold observations differed")
                    hit = bool(i and name != "no-cursor")
                    if rows[0]["checkpoints"] != (3 if hit else 1) or rows[0]["level"] != ("fffe" if hit else "ffff"):
                        raise ValueError(f"{name} {machine} {config}: {rows[0]}")
                    (selected if trap is None else generated)[f"{name}-{machine}-{config}"] = rows
            if sha(carrier) != transport_hash:
                raise ValueError("transport changed during observation")
        open_request = pc_open_request(exe, probe_fixed, disk, temp)
        if any(sha(path) != digest for path, digest in identities.items()):
            raise ValueError("runtime changed during observation")
        mac_hash = identities[probe_rom]
    pair.check_inputs(exe, package, args.qualification_sha256, disk)
    labels.write_json(out / "report.json", dict(status="bounded-observation", selected_sha256=sha(disk),
        observer_sha256=sha(seq), product_qualification_sha256=args.qualification_sha256,
        test_runner_sha256=sha(Path(__file__)), mac_screen_probe_sha256=mac_hash,
        pc_probe_manifest_sha256=sha(out/"a"/"manifest.json"), generated=generated, selected=selected,
        pc_open_request=open_request))
    print("Cursor trials passed on both targets")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for option in ("m68k-bin", "tool-root", "assembler", "emulator", "sequence-emulator", "qualification", "disk", "output"):
        parser.add_argument("--"+option, required=True, type=Path)
    parser.add_argument("--qualification-sha256", required=True)
    run(parser.parse_args())
