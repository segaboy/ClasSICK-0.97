#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Qualify the startup GetFileInfo (by name) on authored MFS disks on both startup targets.

The callers mount the authored volume and ask for the information of its files by name. The suite checks what the
service must do (return exactly the directory entry's lock bit, Finder information, file number, fork block and
length fields and dates in the file parameter block's output fields, and ioResult; leave every other field and every
register but D0 alone; show the flags of a word test of D0; give fnfErr, bdNamErr and nsvErr where the contract does;
answer for another file while a fork is open; let a RAM routine own the slot) and what it must not (write anything
when the call is refused: a pathname, a nonzero version number, a positive directory index, or a file that has an
open fork)."""
import argparse
from importlib import import_module
from pathlib import Path
import struct
from tempfile import TemporaryDirectory

from m68k_windows_toolchain import sha

fonts = import_module("Test-StartupInitFonts")
gr, ir, maps, normal, boot, build, cursor = fonts.gr, fonts.ir, fonts.maps, fonts.normal, fonts.boot, fonts.build, fonts.cursor
SOURCE = build.ROOT / "tests/startup-get-file-info.S"
SECTIONS = ("byname", "errors", "typed", "openother", "openself", "path", "version", "index", "patch", "service")
REF = 32
STEPS = 1  # startup_step_pc visits between consecutive callbacks (calibrated on the selected disk)
D1, D2, A0, A1 = 0x2468ace0, 0x13572468, 0x9300, 0x9b00
TRACE, PB, GUARD = 0x9100, 0x9300, 0x92f0
SPANS = [("trace", TRACE, 0x1f0), ("pb1", PB, 80), ("guard", GUARD, 1)]
MOUNT = struct.pack(">Ihh", 0x43210000, 0, -1)
RECORD = 22 + 80
# name: (section, media variant, calls, completes). A call is (file name, volume reference, result code), or
# ("hook",) for the call a RAM routine owns, or ("refused", file name, vref, version, index) for a refused call.
CASES = {
    "by-name": ("byname", None, [(b"Start", -1, 0), (b"start", 0, 0), (b"Desk", 1, 0), (b"dEsK", -1, 0)], True),
    "errors": ("errors", None, [(b"Nope", 0, -43), (b"", 0, -37), (b"Start", 5, -35), (b"Start", 0, 0)], True),
    "locked-and-typed": ("typed", "typed", [(b"Start", -1, 0), (b"Desk", 0, 0)], True),
    "open-other-file": ("openother", None, [(b"Desk", -1, 0), (b"Start", -1, 0)], True),
    "open-same-file": ("openself", None, [("refused", b"Start", -1, 0, 0)], False),
    "pathname": ("path", None, [("refused", b"A:B", -1, 0, 0)], False),
    "version-number": ("version", None, [("refused", b"Start", -1, 1, 0)], False),
    "positive-index": ("index", None, [("refused", b"Start", -1, 0, 1)], False),
    "patched": ("patch", None, [("hook",), (b"Start", -1, 0)], True),
}


def directory(raw):
    """Every used directory entry as (offset, name): an independent walk of the authored volume."""
    _, _, _, _, count, first, blocks = struct.unpack(">HIIHHHH", raw[1024:1042])
    found = []
    for block in range(first, first + blocks):
        at = block * 512
        off = 0
        while off + 51 <= 512 and raw[at + off]:
            n = raw[at + off + 50]
            found.append((at + off, bytes(raw[at + off + 51:at + off + 51 + n])))
            off += (51 + n + 1) & ~1
    if len(found) != count:
        raise ValueError("unexpected authored directory")
    return found


def entry_info(raw, name):
    """The fifty output bytes the contract returns for `name`: the directory entry's first fifty bytes with the
    flag byte reduced to its lock bit and the unused version byte zero."""
    for at, entry_name in directory(raw):
        if entry_name.lower() == name.lower():
            e = bytes(raw[at:at + 50])
            return bytes([e[0] & 1, 0]) + e[2:]
    raise ValueError(f"no authored file {name!r}")


def typed(raw):
    """A copy of the authored volume whose \"Start\" entry is locked and carries Finder information and dates."""
    raw = bytearray(raw)
    at = next(at for at, name in directory(raw) if name == b"Start")
    raw[at] |= 1
    raw[at + 2:at + 18] = b"FNDRMACS" + bytes(range(0x40, 0x48))
    raw[at + 42:at + 46] = struct.pack(">I", 0x9a8b7c6d)
    raw[at + 46:at + 50] = struct.pack(">I", 0x0badf00d)
    return bytes(raw)


def fresh_block(pointer, vref, version=0, index=0):
    """The parameter block as the callers prepare it: sentinel fill, version and index cleared, name and volume set."""
    pb = bytearray(b"\xa5" * 80)
    pb[18:22] = struct.pack(">I", pointer)
    pb[22:24] = struct.pack(">h", vref)
    pb[26], pb[28:30] = version, struct.pack(">H", index)
    return pb


def expected(name, raw, trace):
    """The transcript the callers must leave (saved SR words and name pointers read from `trace`, which is
    checked for consistency), the status behind each SR word, and the refused call's block if any."""
    section, variant, calls, completes = CASES[name]
    out, flags, at = bytearray(MOUNT), [], len(MOUNT)
    if name == "patched":
        out += trace[at:at + 4]
        at += 4
    refused = None
    for call in calls:
        if call[0] == "refused":
            _, file_name, vref, version, index = call
            refused = (vref, version, index)
            continue
        if call[0] == "hook":
            file_name, vref, code = b"Start", -1, 0x5522
        else:
            file_name, vref, code = call
        pointer = struct.unpack(">I", trace[at + 22 + 18:at + 22 + 22])[0]
        pb = fresh_block(pointer, vref)
        if call[0] == "hook":
            pb[16:18] = struct.pack(">H", 0x5522)
            word = 0x12345522
            flags.append(None)
        else:
            word = 0x12340000 | (code & 0xffff)
            pb[16:18] = struct.pack(">h", code)
            if code == 0:
                pb[30:80] = entry_info(raw, file_name)
            flags.append(code)
        out += struct.pack(">HIIIII", 0, word, D1, D2, A0, A1) + pb
        at += RECORD
    if name == "patched":
        out += struct.pack(">H", 1)
    return bytes(out), flags, completes, refused


def check_trace(machine, name, raw, trace):
    want, flags, _, _ = expected(name, raw, trace)
    got = bytearray(trace[:len(want)])
    sr_words, at = [], len(MOUNT) + (4 if name == "patched" else 0)
    for status in flags:
        sr_words.append(struct.unpack(">H", got[at:at + 2])[0])
        got[at:at + 2] = b"\0\0"
        at += RECORD
    if bytes(got) != want:
        raise ValueError(f"{machine}/{name}: transcript differs: {trace[:len(want)].hex()}")
    if any(trace[len(want):]):
        raise ValueError(f"{machine}/{name}: unexpected transcript beyond the expected records")
    for sr, status in zip(sr_words, flags):
        if status is not None and (sr & 3 or bool(sr & 4) != (status == 0) or bool(sr & 8) != (status < 0)):
            raise ValueError(f"{machine}/{name}: condition codes {sr:04x} do not describe status {status}")


def authored(exe, machine, runtime, floppy, layout, name, raw):
    pc = machine == "pc286"
    _, _, calls, completes = CASES[name]
    base = 0x30000 if pc else 0
    opts = ["--boot-drive", "hard-disk", "--hard-disk", runtime] if pc else ["--rom", runtime]
    opts += ["--floppy", floppy]
    opts += ["--until", f"{base + GUARD}:1:172"] if completes else (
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
    if name == "patched":
        token = 0x400044 if pc else layout["get_file_info_pc"]
        if struct.unpack(">I", seen["trace"][len(MOUNT):len(MOUNT) + 4])[0] != token:
            raise ValueError(f"{machine}/{name}: the saved native entry is not the published token")
    check_trace(machine, name, raw, seen["trace"])
    if not completes:
        # A refused call changes nothing: the block is exactly what the caller prepared (its name pointer is
        # whatever address the caller's own string has, equal across targets).
        vref, version, index = expected(name, raw, seen["trace"])[3]
        pointer = struct.unpack(">I", seen["pb1"][18:22])[0]
        if not 0x8000 <= pointer < 0x8400 or bytes(seen["pb1"]) != bytes(fresh_block(pointer, vref, version, index)):
            raise ValueError(f"{machine}/{name}: a refused call changed its parameter block: {seen['pb1'].hex()}")
    if name == "patched":
        # The saved native entry is a ROM address on the Mac and a token on the 286: compare everything else.
        seen = dict(seen, trace=seen["trace"][:len(MOUNT)] + bytes(4) + seen["trace"][len(MOUNT) + 4:])
    return dict(cycles=row["cycles"]), seen


def sequence(exe, machine, runtime, disk, layout):
    pc = machine == "pc286"
    args = ["--boot-drive", "hard-disk", "--hard-disk", runtime] if pc else ["--rom", runtime]
    args += ["--floppy", disk]
    names = (["sys_error_pc"] + ["startup_step_pc"] * 4 + ["new_ptr_pc"] + ["startup_step_pc"] * STEPS + ["new_ptr_pc"] +
             ["startup_step_pc"] * STEPS + ["new_ptr_pc"] + ["startup_step_pc"] * STEPS + ["get_resource_pc"] +
             ["startup_step_pc"] * STEPS + ["get_resource_pc"] + ["startup_step_pc"] * STEPS + ["get_resource_pc"] +
             ["startup_step_pc"] * STEPS + ["new_ptr_pc", "block_move_pc", "block_move_pc", "open_pc"] if pc
             else ["sys_error_pc", "sys_error_return_pc", "line_a_pc", "open_pc", "close_pc", "new_handle_sys_clear_pc",
                   "init_appl_zone_pc", "rdrvr_install_pc", "release_resource_pc", "get_resource_pc", "detach_resource_pc",
                   "compact_mem_sys_pc", "block_move_pc", "block_move_pc", "get_file_info_pc", "startup_stop_pc"])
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


def as_get_file_info(layout):
    """Present the GetFileInfo checkpoints under the names the InitFonts observer helpers read: the gateway entry of
    the trap itself, then its stub, so that the next gateway entry is the request that follows it."""
    return {**layout, "init_fonts_pc": layout["line_a_pc"], "init_fonts_return_pc": layout["get_file_info_pc"]}


def controls(service_exe, rom, layout, original, callers, tmp):
    """Authored disks that call GetFileInfo and then run a known trap word: the observation must read it."""
    checkpoint = ir.service_checkpoint(rom, layout)
    base, placeholder, seen = bytes(callers["service"]), bytes.fromhex("a9a0 60fe"), {}
    if base.count(placeholder) != 1:
        raise ValueError("unexpected service control caller")
    for tail in ("a000", "a002", "a8fe", "a912", "a9a0", "a722", "60fe"):
        image = base.replace(placeholder, bytes.fromhex(tail + " 60fe"))
        disk = tmp / "service-control.img"
        disk.write_bytes(media(original, image, b"Start"))
        got = fonts.following_word(service_exe, rom, disk, as_get_file_info(layout), checkpoint)
        want = "none" if tail == "60fe" else tail.upper()
        if got != want:
            raise ValueError(f"published GetFileInfo service control failed: {tail}: {got}")
        seen[tail.upper()] = got
    return seen, checkpoint


def media(original, section_disk, file_name, variant=None):
    raw = bytearray(typed(original) if variant == "typed" else original)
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
        for name, (section, variant, _, _) in CASES.items():
            image = media(original, callers[section], b"Start", variant)
            floppy.write_bytes(image)
            carrier.write_bytes(image.ljust(1228800, b"\0"))
            digests, trial, views = (sha(floppy), sha(carrier)), {}, {}
            for machine, runtime, media_path, layout in (("mac128k", rom, floppy, record["mac"]), ("pc286", fixed, carrier, record["pc"])):
                trial[machine], views[machine] = authored(seq, machine, runtime, media_path, layout, name, image)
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
            followed = [fonts.following_word(service_exe, rom, disk, as_get_file_info(record["mac"]), checkpoint) for _ in range(3)]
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
