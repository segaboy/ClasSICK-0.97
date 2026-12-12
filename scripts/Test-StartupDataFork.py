#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Qualify the startup data-fork PBOpen/PBClose on authored MFS disks on both startup targets.

The callers mount the authored volume and open one of its files read-only. The suite checks what the
service must do (a data reference, an exact close, rfNumErr for any other reference, registers and
parameter fields preserved) and what it must not (admit a write or default permission, a second live
reference, or an access-path buffer outside guest RAM)."""
import argparse
from importlib import import_module
from pathlib import Path
import struct
from tempfile import TemporaryDirectory

from m68k_windows_toolchain import sha

fonts = import_module("Test-StartupInitFonts")
gr, ir, maps, normal, boot, build, cursor = fonts.gr, fonts.ir, fonts.maps, fonts.normal, fonts.boot, fonts.build, fonts.cursor
SOURCE = build.ROOT / "tests/startup-data-fork.S"
SECTIONS = ("openclose", "nobuffer", "twice", "badbuffer", "badperm", "closebad", "patchclose", "service")
REF = 32
D1, A1 = 0x2468ace0, 0x9b00
SPANS = [("trace", 0x9100, 240), ("pb1", 0x9300, 32), ("pb2", 0x9340, 32), ("guard", 0x91f0, 1)]
MOUNT = struct.pack(">Ihh", 0x43210000, 0, -1)
# name: (section, file name, expected steps, completes). A step is (status, ioRefNum afterwards).
CASES = {
    "open-close-reopen": ("openclose", b"Start", [(0, REF)] * 4, True),
    "no-buffer": ("nobuffer", b"Start", [(0, REF)] * 2, True),
    "empty-data-fork": ("nobuffer", b"dEsK", [(0, REF)] * 2, True),
    "second-reference": ("twice", b"Start", [(0, REF)], False),
    "buffer-outside-ram": ("badbuffer", b"Start", [], False),
    "write-permission": ("badperm", b"Start", [], False),
    "close-other-references": ("closebad", b"Start", [(-51, 32), (-51, 0), (-51, 99), (0, REF), (-51, 99), (0, 32), (-51, 32)], True),
    "patched-close": ("patchclose", b"Start", None, True),
}


def capture(status, refnum):
    return struct.pack(">HIhhHII", 0, 0x12340000 | (status & 0xffff), status, -1, refnum, D1, A1)


def expected(name, token):
    """The exact guest-visible transcript (saved SR words zeroed) and the status behind each SR word."""
    _, _, steps, completes = CASES[name]
    out, flags = MOUNT, []
    if name == "patched-close":
        out += capture(0, REF) + struct.pack(">I", token)
        out += struct.pack(">HIhhHII", 0, 0x12345522, 0x5522, -1, REF, D1, A1)
        out += capture(0, REF) + struct.pack(">H", 1)
        return out, [0, None, 0], True
    for status, refnum in steps:
        out += capture(status, refnum)
        flags.append(status)
    return out, flags, completes


def check_trace(machine, name, trace, token):
    want, flags, _ = expected(name, token)
    got = bytearray(trace[:len(want)])
    sr_words = []
    for i in range(len(flags)):
        off = len(MOUNT) + 20 * i + (4 if name == "patched-close" and i >= 1 else 0)
        sr_words.append(struct.unpack(">H", got[off:off + 2])[0])
        got[off:off + 2] = b"\0\0"
    if bytes(got) != want:
        raise ValueError(f"{machine}/{name}: transcript differs: {trace[:len(want)].hex()}")
    for sr, status in zip(sr_words, flags):
        if status is not None and (bool(sr & 4) != (status == 0) or bool(sr & 8) != (status < 0)):
            raise ValueError(f"{machine}/{name}: condition codes {sr:04x} do not describe status {status}")


def pb_untouched(pb, misc, perm):
    want = bytes(16) + struct.pack(">hIhhBB", 0x3456, 0x800a, -1, 0x7788, 0, perm) + struct.pack(">I", misc)
    return pb[:32] == want


def authored(exe, machine, runtime, floppy, layout, name):
    pc = machine == "pc286"
    _, _, steps, completes = CASES[name]
    base = 0x30000 if pc else 0
    opts = ["--boot-drive", "hard-disk", "--hard-disk", runtime] if pc else ["--rom", runtime]
    opts += ["--floppy", floppy]
    opts += ["--until", f"{base + 0x91f0}:1:172"] if completes else (
        ["--until-post", "0xd2"] if pc else ["--until-pc", str(layout["startup_stop_pc"])])
    for _, at, size in SPANS:
        opts += ["--inspect", f"{base + at}:{size}"]
    row = boot.guest(exe, machine, opts, 550000000)
    fields = row["memory_ranges"]
    if len(fields) != len(SPANS) or any((r["address"], len(r["bytes"])) != (base + at, 2 * n) for r, (_, at, n) in zip(fields, SPANS)):
        raise ValueError("unexpected authored inspection range")
    seen = {k: bytes.fromhex(r["bytes"]) for r, (k, _, _) in zip(fields, SPANS)}
    if row["status"] != "condition_met" or (not completes and pc and row["post"] != 0xd2):
        raise ValueError(f"{machine}/{name}: wrong terminal ({row['status']})")
    if seen["guard"] != (b"\xac" if completes else b"\x5a"):
        raise ValueError(f"{machine}/{name}: guard {seen['guard'].hex()}")
    token = 0x400020 if pc else layout["close_pc"]
    check_trace(machine, name, seen["trace"], token)
    refused = {"buffer-outside-ram": (0x13579bdf, 1), "write-permission": (0x11000, 2)}
    if name in refused and not pb_untouched(seen["pb1"], *refused[name]):
        raise ValueError(f"{machine}/{name}: a refused call changed its parameter block")
    if name == "second-reference" and not pb_untouched(seen["pb2"], 0x11000, 1):
        raise ValueError(f"{machine}/{name}: the refused second Open changed its parameter block")
    if name == "patched-close":
        seen = dict(seen, trace=seen["trace"][:len(MOUNT) + 20] + bytes(4) + seen["trace"][len(MOUNT) + 24:])
    return dict(cycles=row["cycles"]), seen


def sequence(exe, machine, runtime, disk, layout):
    pc = machine == "pc286"
    args = ["--boot-drive", "hard-disk", "--hard-disk", runtime] if pc else ["--rom", runtime]
    args += ["--floppy", disk]
    names = (["sys_error_pc", "startup_step_pc", "startup_step_pc", "startup_step_pc", "startup_step_pc"] if pc
             else ["sys_error_pc", "sys_error_return_pc", "line_a_pc", "open_pc", "close_pc", "startup_stop_pc"])
    pcs = [layout[n] for n in names]
    row = boot.guest(exe, machine, [*args, "--until-pc-sequence", ":".join(map(str, pcs))], 700000000)
    trace = row["pc_sequence"]
    n, cycles = trace["count"], trace["cycles"]
    if (trace["addresses"] != pcs or n != len(cycles) or not 0 <= n <= len(pcs) or any(b <= a for a, b in zip(cycles, cycles[1:])) or
            row["status"] not in ("condition_met", "cycle_limit", "halted", "machine_fault") or
            (row["status"] == "condition_met") != (n == len(pcs)) or (n == len(pcs) and row["pc"] != pcs[-1])):
        raise ValueError("unrecognized ordered observation")
    result = dict(checkpoints=names[:n], cycles=cycles, stop=row["status"])
    if pc:
        final = boot.guest(exe, machine, [*args, "--until-post", "0xd2"], 700000000)
        if final["status"] not in ("condition_met", "cycle_limit", "halted", "machine_fault"):
            raise ValueError("unrecognized 286 terminal")
        result.update(terminal=final["status"], terminal_cycles=final["cycles"])
    return result


def as_close(layout):
    """Present the Open and Close checkpoints under the names the InitFonts observer helpers read."""
    return {**layout, "init_fonts_pc": layout["open_pc"], "init_fonts_return_pc": layout["close_pc"]}


def controls(service_exe, rom, layout, original, callers, tmp):
    """Authored disks that open and close a file and then run a known trap word: the observation must read it."""
    checkpoint = ir.service_checkpoint(rom, layout)
    base, placeholder, seen = bytes(callers["service"]), bytes.fromhex("a9a0 60fe"), {}
    if base.count(placeholder) != 1:
        raise ValueError("unexpected service control caller")
    for tail in ("a000", "a002", "a8fe", "a912", "a9a0", "a722", "60fe"):
        image = base.replace(placeholder, bytes.fromhex(tail + " 60fe"))
        disk = tmp / "service-control.img"
        disk.write_bytes(media(original, image, b"Start"))
        got = fonts.following_word(service_exe, rom, disk, as_close(layout), checkpoint)
        want = "none" if tail == "60fe" else tail.upper()
        if got != want:
            raise ValueError(f"published data-fork service control failed: {tail}: {got}")
        seen[tail.upper()] = got
    return seen, checkpoint


def media(original, section_disk, file_name):
    raw = bytearray(original)
    raw[:1024] = section_disk[:1024]
    raw[10:26] = (bytes([len(file_name)]) + file_name).ljust(16, b"\0")
    return bytes(raw)


def run(args):
    exe, seq, built = (p.resolve(strict=True) for p in (args.emulator, args.sequence_emulator, args.build))
    disk = args.disk.resolve(strict=True) if args.disk else None
    service_exe = args.service_observer.resolve(strict=True) if args.service_observer else None
    if disk and (not service_exe or sha(service_exe) != ir.service_observer.WRITE_EMULATOR):
        raise ValueError("the System Disk trial needs the admitted service observer")
    if sha(seq) != cursor.pair.SEQUENCE_EMULATOR:
        raise ValueError("use the qualified sequence observer")
    record = cursor.pair.check_inputs(exe, built, args.qualification_sha256, disk)
    tools, identity = build.inspect(args.m68k_bin)
    if {k: v["sha256"] for k, v in identity["tools"].items()} != build.M68K_SHA:
        raise ValueError("unexpected guest caller assembler toolchain")
    out = args.output.resolve()
    boot.fresh(out)
    hashes = {p.relative_to(build.ROOT).as_posix(): sha(p) for p in
              (SOURCE, Path(__file__), Path(fonts.__file__), *(Path(m.__file__) for m in (ir, normal, maps, maps.labels, maps.media, cursor,
                                                                                         cursor.pair, build, boot)))}
    original, _ = import_module("Test-MfsVolumeMedia").original_media()
    results, selected = {}, {}
    with TemporaryDirectory(dir=out) as directory:
        tmp = Path(directory)
        callers = normal.caller_disks(tools, tmp, SOURCE, SECTIONS)
        floppy, carrier = tmp / "fixture.raw", tmp / "carrier.img"
        rom, fixed = built / "a" / build.ROM, built / "installed.img"
        for name, (section, file_name, _, _) in CASES.items():
            image = media(original, callers[section], file_name)
            floppy.write_bytes(image)
            carrier.write_bytes(image.ljust(1228800, b"\0"))
            digests, trial, views = (sha(floppy), sha(carrier)), {}, {}
            for machine, runtime, media_path, layout in (("mac128k", rom, floppy, record["mac"]), ("pc286", fixed, carrier, record["pc"])):
                trial[machine], views[machine] = authored(seq, machine, runtime, media_path, layout, name)
            if views["mac128k"] != views["pc286"]:
                raise ValueError(f"{name}: the two targets left different guest-visible state")
            if (sha(floppy), sha(carrier)) != digests:
                raise ValueError("authored media changed")
            results[name] = trial
        if disk:
            carrier.write_bytes(maps.media.dc42_data(disk).ljust(1228800, b"\0"))
            transport = sha(carrier)
            for key, machine, runtime, media_path, layout in (("mac", "mac128k", rom, disk, record["mac"]),
                                                              ("pc", "pc286", fixed, carrier, record["pc"])):
                rows = [sequence(seq, machine, runtime, media_path, layout) for _ in range(3)]
                if any(row != rows[0] for row in rows[1:]):
                    raise ValueError("cold selected trial did not repeat")
                selected[key] = rows
            sealed, checkpoint = controls(service_exe, rom, record["mac"], original, callers, tmp)
            followed = [fonts.following_word(service_exe, rom, disk, as_close(record["mac"]), checkpoint) for _ in range(3)]
            if any(f != followed[0] for f in followed) or sha(carrier) != transport:
                raise ValueError("selected observation did not repeat, or the original disk carrier changed")
            selected.update(following_trap_word=followed[0], controls=sealed)
    cursor.pair.check_inputs(exe, built, args.qualification_sha256, disk)
    if any(sha(build.ROOT / n) != v for n, v in hashes.items()) or sha(seq) != cursor.pair.SEQUENCE_EMULATOR:
        raise ValueError("runner or observer inputs changed")
    report = dict(status="generated-controls-pass", normal_qualification_sha256=args.qualification_sha256, inputs=hashes,
                  m68k_tools=build.M68K_SHA, emulator_sha256=sha(seq), authored=results)
    if disk:
        report.update(selected_sha256=sha(disk), transport_sha256=transport, selected=selected)
    maps.labels.write_json(out / "report.json", report)
    print(f"{2 * len(results)} authored cold boots passed; {sum(map(len, selected.values()))} selected observations recorded")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for n in ("build", "emulator", "sequence-emulator", "output", "m68k-bin"):
        parser.add_argument("--" + n, type=Path, required=True)
    parser.add_argument("--qualification-sha256", required=True, help="SHA-256 of normal twin-build report.json")
    parser.add_argument("--disk", type=Path, help="identified external System Disk (optional, read-only)")
    parser.add_argument("--service-observer", type=Path, help="admitted observer for the Mac service classification")
    run(parser.parse_args())
