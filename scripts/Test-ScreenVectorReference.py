#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Qualify an authored boot-disk caller against preinstalled screen-vector callbacks."""
import argparse
from importlib import import_module
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

from m68k_windows_toolchain import inspect, sha

boot = import_module("Test-BootHandoff")
product = import_module("Build-DiskStartup")
media = import_module("Test-MfsVolumeMedia")
header = import_module("Test-MacBootHeader")
ROOT = boot.ROOT
CALLER = "probes/mac128k/screen-vector-reference.S"
FIXTURES = "probes/mac128k/screen-vector-reference-fixtures.S"
MAC = [*boot.MAC[:-1], FIXTURES]
DISK = "screen-vector-reference-400k.img"
DC42 = "screen-vector-reference.dc42"
EMU = "9615e7142b3e5e78a71090302dac8d8b09c638d21881f0d7c81677d2e27228a6"
SCREEN = 0x1A700
SIGNATURE = b"SVR1"
CATEGORIES = ("unchanged", "512", "342", "64", "21888", "0x01560200", "0x02000156",
              "main-framebuffer-address", "zero", "other-change", "rectangle", "bitmap")
STACK_DELTAS = ("unchanged", "plus-four", "plus-eight", "other")
REGISTERS = tuple(f"D{i}" for i in range(8)) + tuple(f"A{i}" for i in range(7))
SCRATCH = tuple(f"A{i}" for i in range(7))
EXPECTED = (
    dict(status="absent", registers={}, scratch={}, stack="unchanged", stack_delta="unchanged"),
    dict(status="returned", registers={"D0": "0x01560200", "D1": "64"}, scratch={},
         stack="unchanged", stack_delta="unchanged"),
    dict(status="returned", registers={"D2": "512"}, scratch={"A0": "rectangle", "A1": "other-change"},
         stack="0x02000156", stack_delta="unchanged"),
    dict(status="returned", registers={}, scratch={"A2": "bitmap"}, stack="other-change", stack_delta="plus-four"),
)


def source_hashes():
    files = {product.LINKER_SCRIPT, "scripts/Build-DiskStartup.py", "scripts/Build-PC286PreviewMedia.py",
             "scripts/Test-BootHandoff.py", "scripts/Test-BootBlockImage.py", "scripts/Test-MfsVolumeMedia.py",
             "scripts/Test-MacBootHeader.py",
             "scripts/m68k_windows_toolchain.py", "scripts/pc286_loader.py", "scripts/pc286_hard_disk_loader.py",
             Path(__file__).relative_to(ROOT).as_posix()}
    pending = [*MAC, CALLER]
    while pending:
        name = pending.pop()
        if name in files:
            continue
        files.add(name)
        path = ROOT/name
        for local in re.findall(r'^\s*#include\s+"([^"]+)"', path.read_text(), re.M):
            pending.append((path.parent/local).resolve(strict=True).relative_to(ROOT).as_posix())
    return {name: sha(ROOT/name) for name in sorted(files)}


def compile_fixtures(out, m68k_bin):
    tools, identity = inspect(m68k_bin)
    if {key: item["sha256"] for key, item in identity["tools"].items()} != product.M68K_SHA:
        raise ValueError("unexpected m68k tool identity")
    env = os.environ.copy()
    for key in ("GCC_EXEC_PREFIX", "COMPILER_PATH", "LIBRARY_PATH", "CPATH", "C_INCLUDE_PATH"):
        env.pop(key, None)
    env["PATH"] = str(tools["gcc"].parent) + os.pathsep + env["PATH"]
    with tempfile.TemporaryDirectory(dir=out) as scratch:
        work = Path(scratch)

        def run(*args):
            return subprocess.check_output(list(map(str, args)), cwd=work, env=env, timeout=45,
                                           text=True, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))

        caller = work/"caller.o"
        run(tools["gcc"], "-m68000", "-c", ROOT/CALLER, "-o", caller)
        if run(tools["nm"], "-u", caller).strip() or re.search(
                r"^\s*[0-9a-f]+\s+R_68K_", run(tools["objdump"], "-r", caller), re.M):
            raise ValueError("disk caller has an unresolved address or relocation")
        raw = work/"caller.bin"
        run(tools["objcopy"], "-j", ".text", "-O", "binary", caller, raw)
        blocks = raw.read_bytes()
        if not 138 <= len(blocks) <= 1024 or blocks[:2] != b"LK":
            raise ValueError("bad authored boot-block image")
        image, _ = media.original_media()
        if len(image) != 409600:
            raise ValueError("unexpected authored MFS volume size")
        image = blocks.ljust(1024, b"\0") + image[1024:]
        (out/DISK).write_bytes(image)
        container = bytearray(header.original_dc42(image))
        name = b"ScreenVectorTest"
        container[:64] = (bytes([len(name)]) + name).ljust(64, b"\0")
        (out/DC42).write_bytes(container)
        if media.dc42_data(out/DC42) != image:
            raise ValueError("DC42 logical sectors differ from raw disk")

        for fixture in range(4):
            elf = work/"fixture.elf"
            run(tools["gcc"], "-mcpu=68000", "-std=c99", "-Os", "-Wall", "-Wextra", "-Werror",
                "-ffreestanding", "-fno-builtin", "-nostdlib", "-Wl,--build-id=none",
                "-Wl,-T,"+str(ROOT/product.LINKER_SCRIPT), f"-DCS_REFERENCE_FIXTURE={fixture}",
                *(ROOT/name for name in MAC), "-o", elf)
            if run(tools["nm"], "-u", elf).strip():
                raise ValueError("unresolved diagnostic ROM import")
            raw = work/"fixture.bin"
            run(tools["objcopy"], "-O", "binary", elf, raw)
            rom = raw.read_bytes()
            if len(rom) > 65536 or len(rom) < 260 or int.from_bytes(rom[:4], "big") != 0x4000:
                raise ValueError("unexpected linked diagnostic ROM size or initial stack")
            (out/f"screen-vector-fixture-{fixture}.rom").write_bytes(rom.ljust(65536, b"\xff"))
    return sha(out/DISK), sha(out/DC42)


def observe(exe, rom, disk):
    # The authored guest publishes its signature only after it finishes all
    # classifications. Neither original registers nor callback pointers enter
    # this 30-byte report. Discard the entire emulator response on failure.
    row = boot.guest(exe, "mac128k", ["--rom", rom, "--floppy", disk,
        "--until", f"{SCREEN + 26}:4:{int.from_bytes(SIGNATURE, 'big')}", "--inspect", f"{SCREEN}:30"],
        cycles=80000000)
    if row.get("status") != "condition_met":
        return dict(status="caller-did-not-complete")
    record = row.get("memory", {})
    if record.get("address") != SCREEN or not re.fullmatch(r"[0-9a-fA-F]{60}", record.get("bytes", "")):
        raise ValueError("unexpected authored report range")
    data = bytes.fromhex(record["bytes"])
    if (data[0] != 0xac or data[1] not in (1, 2) or data[26:] != SIGNATURE or
            max(data[2:25]) >= len(CATEGORIES) or data[25] >= len(STACK_DELTAS) or
            (data[1] == 1 and any(data[2:26]))):
        raise ValueError("invalid authored screen report")
    return dict(status="absent" if data[1] == 1 else "returned",
                registers={reg: CATEGORIES[code] for reg, code in zip(REGISTERS, data[2:17]) if code},
                scratch={reg: CATEGORIES[code] for reg, code in zip(SCRATCH, data[17:24]) if code},
                stack=CATEGORIES[data[24]], stack_delta=STACK_DELTAS[data[25]])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--emulator", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--m68k-bin", type=Path, help="build the authored caller and fixture ROMs")
    parser.add_argument("--qualified", type=Path, help="existing authored qualification directory for an external trial")
    parser.add_argument("--reference-rom", type=Path, help="explicitly designated external 64 KiB reference")
    parser.add_argument("--reference-sha256", help="expected SHA-256 of the designated reference")
    args = parser.parse_args()
    exe = args.emulator.resolve(strict=True)
    if sha(exe) != EMU:
        parser.error("expected the qualified BootHush build")
    external = (args.qualified, args.reference_rom, args.reference_sha256)
    if (args.m68k_bin and any(external)) or (not args.m68k_bin and not all(external)):
        parser.error("choose --m68k-bin, or supply --qualified, --reference-rom and --reference-sha256 together")
    source_ids = source_hashes()
    out = args.output.resolve()
    boot.fresh(out)
    if args.m68k_bin:
        disk_hash, dc42_hash = compile_fixtures(out, args.m68k_bin.resolve(strict=True))
        disk, dc42 = out/DISK, out/DC42
        observations = {}
        for index, expected in enumerate(EXPECTED):
            rom = out/f"screen-vector-fixture-{index}.rom"
            identity = sha(rom)
            observation = observe(exe, rom, disk)
            if observation != expected or observe(exe, rom, dc42) != observation or sha(rom) != identity:
                raise ValueError(f"fixture {index} differs from its authored contract")
            observations[str(index)] = dict(rom_sha256=identity, cold_formats=["raw", "dc42"], observed=observation)
        result = dict(status="authored-controls-pass", source_sha256=source_ids, compiler_sha256=product.M68K_SHA,
                      emulator_sha256=EMU, disk_sha256=disk_hash, dc42_sha256=dc42_hash, controls=observations)
    else:
        qualified = args.qualified.resolve(strict=True)
        qualification = qualified/"report.json"
        prior = json.loads(qualification.read_bytes())
        disk, dc42 = qualified/DISK, qualified/DC42
        disk_hash, dc42_hash = sha(disk), sha(dc42)
        if (prior.get("status") != "authored-controls-pass" or prior.get("source_sha256") != source_ids
                or prior.get("emulator_sha256") != EMU or prior.get("disk_sha256") != disk_hash
                or prior.get("dc42_sha256") != dc42_hash or media.dc42_data(dc42) != disk.read_bytes()
                or {i: row["observed"] for i, row in prior["controls"].items()} !=
                   {str(i): expected for i, expected in enumerate(EXPECTED)}):
            raise ValueError("qualification or authored disk identity differs")
        rom = args.reference_rom.resolve(strict=True)
        identity = args.reference_sha256.lower()
        if (ROOT in rom.parents or not re.fullmatch(r"[0-9a-f]{64}", identity)
                or rom.stat().st_size != 65536 or sha(rom) != identity):
            raise ValueError("designated external ROM identity differs")
        observed = observe(exe, rom, disk)
        if observe(exe, rom, dc42) != observed or sha(rom) != identity:
            raise ValueError("external trial did not repeat")
        result = dict(status="bounded-reference-observation", reference_sha256=identity, disk_sha256=disk_hash,
                      dc42_sha256=dc42_hash,
                      qualification_sha256=sha(qualification), emulator_sha256=EMU, observed=observed)
    if source_hashes() != source_ids or sha(exe) != EMU or sha(disk) != disk_hash or sha(dc42) != dc42_hash:
        raise ValueError("inputs changed during qualification")
    (out/"report.json").write_text(json.dumps(result, indent=2)+"\n", encoding="utf-8")
    print(result["status"])


if __name__ == "__main__":
    main()
