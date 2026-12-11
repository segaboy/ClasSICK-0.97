#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Check bounded SetApplBase, patch precedence and unchanged live allocations on both targets."""
import argparse
from importlib import import_module
import json
from pathlib import Path
import struct
from tempfile import TemporaryDirectory

pair = import_module('Test-StartupServiceBoundary')
normal = import_module('Test-DiskStartupBuild')
labels = import_module('Test-StartupServiceLabels')
sha = normal.sha
SOURCE = normal.builder.ROOT/'tests/startup-set-appl-base.S'


def run(args):
    built, exe = args.build.resolve(), args.emulator.resolve(strict=True)
    manifest = pair.check_inputs(args.qualification_emulator.resolve(), built, args.qualification_sha256, None)
    tools, _ = normal.builder.inspect(args.m68k_bin)
    out = args.output.resolve()
    pair.observer.fresh(out)
    identities = {str(p): sha(p) for p in (exe, SOURCE, Path(__file__))}
    results = []
    with TemporaryDirectory(dir=out) as temp:
        work = Path(temp)
        callers = normal.caller_disks(tools, work, SOURCE, ('ignored','patched','direct'))
        for lane in ('mac128k','pc286'):
            pc = lane == 'pc286'
            base = 0x30000 if pc else 0
            runtime = (['--boot-drive','hard-disk','--hard-disk',built/'installed.img'] if pc else
                       ['--rom',built/'a'/normal.builder.ROM])
            for section, start in ([('ignored',a) for a in (0,1,0xe300,0xfffe,0xffff,0x10000,0x1a700,0xffffffff)] +
                                   [('patched',0x10000),('direct',0xe300)]):
                image = bytearray(callers[section])
                needle = bytes.fromhex('207c0000e300')
                if image.count(needle) != 1:
                    raise ValueError('authored argument site changed')
                struct.pack_into('>I',image,image.index(needle)+2,start)
                floppy = work/'fixture.img'
                floppy.write_bytes(image.ljust(1228800,b'\0') if pc else image)
                before = sha(floppy)
                refused = section=='ignored' and start>=0x10000
                opts = ['--until-post','0xd2'] if pc and refused else (
                    ['--until-pc',str(manifest['mac']['startup_stop_pc'])] if refused else
                    ['--until',f'{base+0x9122}:1:172'])
                spans = [(0x9100,35),(0x220,2),(0x10080,4),(0xa080,4),(0x118,4),(0x2aa,4),(0x9124,2)]
                opts += [x for at,n in spans for x in ('--inspect',f'{base+at}:{n}')]
                row = pair.observer.guest(exe,lane,[*runtime,'--floppy',floppy,*opts],60000000)
                if row['status']!='condition_met':
                    raise ValueError(f'{lane}/{section}/{start:x}: missed terminal')
                fields = [bytes.fromhex(v['bytes']) for v in row['memory_ranges']]
                if len(fields)!=len(spans) or any(len(v)!=n for v,(_,n) in zip(fields,spans)):
                    raise ValueError('incomplete authored result')
                transcript,error,app,system,zone,appzone,early_error = fields
                if (app,system,zone,appzone) != tuple(bytes.fromhex(v) for v in
                        ('76543210','456789ab','00010000','00010000')):
                    raise ValueError('ignored request changed live heap data or zone identities')
                if refused:
                    if transcript!=bytes(35) or error!=bytes.fromhex('5a3c'):
                        raise ValueError('unsupported growth published effects')
                else:
                    code=0x4321 if section=='patched' else 0
                    expected=struct.pack('>6IHII',0x12340000|code,0x24681357,0x11223344,start,
                                         0x13579bdf,0x7800,0x2710|(0 if code else 4),0x10084,0xa084)+b'\xac'
                    if (transcript!=expected or error!=bytes(2) or
                            early_error!=bytes.fromhex('5a3c' if code else '0000')):
                        raise ValueError(f'{lane}/{section}: registers, CCR, stack, cursors or MemErr differ: {transcript.hex()}')
                if sha(floppy)!=before:
                    raise ValueError('input media changed')
                results.append(dict(lane=lane,section=section,start=start,refused=refused,cycles=row['cycles'],fixture_sha256=before))
    if identities!={str(p):sha(p) for p in (exe,SOURCE,Path(__file__))}:
        raise ValueError('test input changed')
    pair.check_inputs(args.qualification_emulator.resolve(),built,args.qualification_sha256,None)
    labels.write_json(out/'report.json',dict(status='pass',observations=results,inputs=identities,
        qualification_sha256=args.qualification_sha256,manifest_sha256=sha(built/'a/manifest.json')))
    print(f'{len(results)} paired SetApplBase cold boots passed')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for key in ('build','emulator','qualification-emulator','m68k-bin','output'):
        p.add_argument('--'+key,type=Path,required=True)
    p.add_argument('--qualification-sha256',required=True)
    run(p.parse_args())
