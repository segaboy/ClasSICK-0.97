#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Observe the admitted disk passing bounded SetApplBase without guest-code inspection."""
import argparse
from importlib import import_module
import json
from pathlib import Path
from tempfile import TemporaryDirectory

controls = import_module('Test-StartupSetApplBase')
init = import_module('Test-StartupInitResources')
pair, sha = controls.pair, controls.sha


def run(a):
    built,exe,disk = (p.resolve(strict=True) for p in (a.build,a.emulator,a.disk))
    m = pair.check_inputs(a.qualification_emulator.resolve(),built,a.qualification_sha256,disk)
    qualified=json.loads(a.controls.read_bytes())
    if (sha(a.controls)!=a.controls_sha256 or qualified['status']!='pass' or
            len(qualified['observations'])!=20 or qualified['inputs'][str(exe)]!=sha(exe) or
            qualified['manifest_sha256']!=sha(built/'a/manifest.json')):
        raise ValueError('need exact paired SetApplBase control evidence')
    out=a.output.resolve()
    pair.observer.fresh(out)
    rom,fixed=built/'a'/controls.normal.builder.ROM,built/'installed.img'
    mac=m['mac']
    pcs=[mac[k] for k in ('init_resources_pc','init_resources_return_pc','set_appl_base_pc','service_return_pc','line_a_pc')]
    checkpoint=init.service_checkpoint(rom,mac)
    def observe(seq,extra=()):
        row=pair.observer.guest(exe,'mac128k',['--rom',rom,'--floppy',disk,'--until-pc-sequence',
            ':'.join(map(str,seq)),'--mac-cpu-state','1',*extra],550000000)
        if row['status']!='condition_met' or row['pc_sequence']['count']!=len(seq):
            raise ValueError('selected Mac missed ordered native boundaries')
        return row
    results=[]
    with TemporaryDirectory(dir=out) as tmp:
        carrier=Path(tmp)/'transport.img'
        carrier.write_bytes(init.maps.media.dc42_data(disk).ljust(1228800,b'\0'))
        transport=sha(carrier)
        for _ in range(3):
            entry=observe(pcs[:3])
            returned=observe(pcs[:4],['--mac-transfer-origin',str(entry['cycles']),
                '--mac-transfer-writes','1','--mac-transfer-memory','0x220:2','--inspect','0x220:2'])
            trace=returned['mac_transfer']
            if (entry['cpu']['a'][0]>=0x10000 or returned['cpu']['a'][0]!=entry['cpu']['a'][0] or
                returned['cpu']['d'][0]&0xffff or returned['memory']['bytes']!='0000' or
                trace['writes_dropped'] or len(trace['writes'])!=1 or
                (trace['writes'][0]['address'],trace['writes'][0]['width'])!=(0x220,2)):
                raise ValueError('selected SetApplBase did not preserve A0 and return noErr/MemErr')
            following=observe([*pcs,checkpoint])
            word=following['cpu']['d'][1]
            name=init.maps.labels.catalog().get(word & (0x9ff if word&0x800 else 0xff))
            if name!='GetResource':
                raise ValueError('unexpected following Mac service')
            native=[m['pc'][k] for k in ('init_resources_publish_pc','new_ptr_pc','startup_step_pc')]
            pc=pair.observer.guest(exe,'pc286',['--boot-drive','hard-disk','--hard-disk',fixed,
                '--floppy',carrier,'--until-pc-sequence',':'.join(map(str,native)),
                '--inspect','0x30220:2','--inspect','0x30118:4','--inspect','0x302aa:4'],550000000)
            if (pc['status']!='condition_met' or pc['pc_sequence']['count']!=3 or
                    [v['bytes'] for v in pc['memory_ranges']]!=['0000','00010000','00010000']):
                raise ValueError('installed 286 failed native heap callback return or zone preservation')
            results.append(dict(mac=dict(start=entry['cpu']['a'][0],result=0,memory_error=0,
                checkpoints=following['pc_sequence']['cycles'],next_service=name,
                memory_error_write_step=trace['writes'][0]['step']),
                pc=dict(checkpoints=pc['pc_sequence']['cycles'],memory_error=0,zone=0x10000,application_zone=0x10000)))
        if sha(carrier)!=transport:
            raise ValueError('transport changed')
    if results.count(results[0])!=3:
        raise ValueError('cold starts differed')
    pair.check_inputs(a.qualification_emulator.resolve(),built,a.qualification_sha256,disk)
    controls.labels.write_json(out/'report.json',dict(status='pass',observations=results,
        manifest_sha256=sha(built/'a/manifest.json'),qualification_sha256=a.qualification_sha256,
        controls_sha256=a.controls_sha256,emulator_sha256=sha(exe),runner_sha256=sha(Path(__file__)),
        selected_sha256=sha(disk),transport_sha256=transport))
    print('Three unassisted cold starts per target passed SetApplBase; Mac next service: GetResource')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for key in ('build','emulator','qualification-emulator','disk','controls','output'):
        p.add_argument('--'+key,type=Path,required=True)
    for key in ('qualification-sha256','controls-sha256'):
        p.add_argument('--'+key,required=True)
    run(p.parse_args())
