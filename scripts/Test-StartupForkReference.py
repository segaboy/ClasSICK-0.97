#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Cold-boot authored PBOpenRF/PBGetEOF callers on both normal disk-startup targets."""
import argparse
from importlib import import_module
import json
from pathlib import Path
import struct
from tempfile import TemporaryDirectory

from m68k_windows_toolchain import sha

pair = import_module("Test-StartupServiceBoundary")
normal = import_module("Test-DiskStartupBuild")
media = import_module("Test-MfsVolumeMedia")
builder, boot = pair.builder, pair.observer
SOURCE = builder.ROOT / "tests/startup-fork-reference.S"
NAME = b"Ledger Forms"
EOF = 0x12037
REF_SEED = 0x6574
OPEN_PB, EOF_PB = 0x9300, 0x9400
CAPTURE = struct.Struct(">HIhHIII")  # SR, D0, ioResult, ioRefNum, ioMisc, A0, SP
SECTIONS = ("reference", "openonly", "duplicate", "callerbuffer", "badpb", "patches")
CASES = {"wide": "reference", "empty": "reference", "missing": "openonly",
         "wrong-version-only": "openonly", "broken-chain": "openonly", "duplicate": "duplicate",
         "caller-buffer": "callerbuffer", "odd-pb": "badpb", "patch-restore": "patches"}


def floppy(program, case):
    disk = bytearray(media.original_media()[0])
    disk[:1024] = program[:1024]
    wanted = b"Other Ledger" if case == "missing" else NAME.swapcase()
    disk[160:161+len(wanted)] = bytes([len(wanted)]) + wanted
    # The earlier same-name file has version seven and a 17-byte resource fork.
    # The version-zero target has an empty data fork and an independently sized resource fork.
    for sector, version in ((4, 7), (5, 4 if case == "wrong-version-only" else 0)):
        at = sector*512
        disk[at+1] = version
        disk[at+50:at+51+len(NAME)] = bytes([len(NAME)]) + NAME
    physical = (EOF+1023)//1024
    chain = [6, 8, 7, *range(9, 6+physical)] if case != "empty" else []
    links = [5, 1, 1, 3] + [0]*92
    for block, successor in zip(chain, chain[1:]+[chain[0] if case == "broken-chain" else 1]):
        links[block-2] = successor
    mdb = 1024
    struct.pack_into(">H", disk, mdb+18, len(links))
    struct.pack_into(">H", disk, mdb+34, links.count(0))
    for i in range(0, len(links), 2):
        disk[mdb+64+3*i//2:mdb+67+3*i//2] = ((links[i]<<12)|links[i+1]).to_bytes(3, "big")
    struct.pack_into(">HII", disk, 5*512+32, 6 if chain else 0, EOF if chain else 0, len(chain)*1024)
    return disk


def expected_call(error, ref, misc, pb):
    sr = 0x2718 if error < 0 else 0x2710 if error else 0x2714
    return (sr, 0x13570000 | (error & 0xffff), error, ref, misc, pb, 0x7800)


def verify_case(case, guard, transcript, pb):
    rows = list(CAPTURE.iter_unpack(transcript))
    refusal = case in ("duplicate", "caller-buffer", "odd-pb")
    expected = []
    if case in ("wide", "empty", "duplicate", "patch-restore"):
        # Require a real new reference, then use the observed one throughout. The
        # guest itself copies the returned word between separate PBs for GetEOF.
        ref = rows[2 if case == "patch-restore" else 0][3]
        if not 0 < ref < 0x8000 or ref == REF_SEED:
            raise ValueError(f"{case}: open did not publish a positive file reference")
        opened = expected_call(0, ref, 0, OPEN_PB)
        if case == "patch-restore":
            expected += [expected_call(0x3355, 0x1177, 0, OPEN_PB),
                         expected_call(0x2244, 0x1177, 0x53544745, OPEN_PB), opened,
                         expected_call(0, ref, EOF, OPEN_PB)]
        else:
            expected.append(opened)
        if case in ("wide", "empty"):
            eof = EOF if case == "wide" else 0
            expected += [expected_call(-51, ref ^ 0x4000, 0xcafed00d, EOF_PB),
                         expected_call(0, ref, eof, EOF_PB), expected_call(0, ref, eof, EOF_PB)]
    if case in ("missing", "wrong-version-only", "broken-chain"):
        error = -60 if case == "broken-chain" else -43
        expected.append(expected_call(error, REF_SEED, 0, OPEN_PB))
    if guard != (0x5a if refusal else 0xac) or rows[:len(expected)] != expected or any(transcript[len(expected)*CAPTURE.size:]):
        raise ValueError(f"{case}: guest transcript differs: {guard=:#x}, {rows=}")
    if refusal:
        expected_pb = bytearray(32)
        struct.pack_into(">HIhHBBI", expected_pb, 16, 0x4567, 0x80a0, -1, REF_SEED,
                         0, 1, 0x9700 if case == "caller-buffer" else 0)
        if pb != expected_pb:
            raise ValueError(f"{case}: refusing the authored PB changed it")
    return [dict(sr=x[0], d0=x[1], io_result=x[2], ref=x[3], misc=x[4], a0=x[5], sp=x[6]) for x in expected]


def observe(exe, machine, runtime, floppy_image, stop, case):
    pc = machine == "pc286"
    runtime_args = ["--boot-drive", "hard-disk", "--hard-disk", runtime] if pc else ["--rom", runtime]
    base = 0x30000 if pc else 0
    spans = [(base+0x9100, 4*CAPTURE.size), (base+0x91f0, 1), (base+OPEN_PB, 32)]
    refusal = case in ("duplicate", "caller-buffer", "odd-pb")
    cond = (["--until-post", "0xd2"] if pc else ["--until-pc", str(stop)]) if refusal else ["--until", f"{spans[1][0]}:1:172"]
    opts = [*runtime_args, "--floppy", floppy_image, *cond]
    for address, size in spans:
        opts += ["--inspect", f"{address}:{size}"]
    row = boot.guest(exe, machine, opts, 350000000 if pc else 80000000)
    if row["status"] != "condition_met" or (refusal and (row["post"] != 0xd2 if pc else row["pc"] != stop)):
        raise ValueError(f"{machine}/{case}: missed authored {'refusal' if refusal else 'return'} ({row['status']})")
    fields = row["memory_ranges"]
    if len(fields) != len(spans) or any((r["address"],len(r["bytes"])) != (a,2*n) for r,(a,n) in zip(fields,spans)):
        raise ValueError("authored memory result bounds differ")
    transcript, guard, pb = (bytes.fromhex(r["bytes"]) for r in fields)
    return dict(cycles=row["cycles"], terminal="refusal" if refusal else "guest-complete",
                returned=verify_case(case, guard[0], transcript, pb))


def run(args):
    exe, built = (p.resolve(strict=True) for p in (args.emulator, args.build))
    manifest = pair.check_inputs(exe, built, args.qualification_sha256, None)
    tools, identity = builder.inspect(args.m68k_bin)
    if {k: v["sha256"] for k,v in identity["tools"].items()} != builder.M68K_SHA:
        raise ValueError("unexpected guest caller assembler toolchain")
    out = args.output.resolve()
    boot.fresh(out)
    sources = [SOURCE, Path(__file__), *(Path(m.__file__) for m in (normal, media, pair, boot, builder))]
    hashes = {p.relative_to(builder.ROOT).as_posix(): sha(p) for p in sources}
    results = {}
    with TemporaryDirectory(dir=out) as directory:
        tmp = Path(directory)
        callers = normal.caller_disks(tools, tmp, SOURCE, SECTIONS)
        for case, section in CASES.items():
            disk = floppy(callers[section], case)
            raw, transport = tmp/"caller.raw", tmp/"transport.img"
            raw.write_bytes(disk)
            transport.write_bytes(disk.ljust(1228800, b"\0"))
            trial = {"logical_sha256": sha(raw), "transport_sha256": sha(transport)}
            for machine, runtime, image in (("mac128k", built/"a"/builder.ROM, raw),
                                            ("pc286", built/"installed.img", transport)):
                trial[machine] = observe(exe, machine, runtime, image, manifest["mac"]["startup_stop_pc"], case)
            if trial["logical_sha256"] != sha(raw) or trial["transport_sha256"] != sha(transport):
                raise ValueError("authored media changed during boot")
            results[case] = trial
    pair.check_inputs(exe, built, args.qualification_sha256, None)
    if any(sha(builder.ROOT/name) != identity for name,identity in hashes.items()):
        raise ValueError("fixture or runner inputs changed")
    report = dict(status="generated-controls-pass", normal_qualification_sha256=args.qualification_sha256,
                  manifest_sha256=sha(built/"a/manifest.json"), rom_sha256=manifest["artifacts"][builder.ROM],
                  installed_sha256=manifest["pc"]["installed_disk_sha256"], emulator_sha256=sha(exe),
                  sources=hashes, m68k_tools=builder.M68K_SHA, results=results)
    (out/"report.json").write_text(json.dumps(report, indent=2, sort_keys=True)+"\n", encoding="utf-8")
    print(f"{2*len(results)} paired cold boots passed")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("build", "emulator", "output", "m68k-bin"):
        parser.add_argument("--"+name, type=Path, required=True)
    parser.add_argument("--qualification-sha256", required=True, help="SHA-256 of the normal twin build's report.json")
    run(parser.parse_args())
