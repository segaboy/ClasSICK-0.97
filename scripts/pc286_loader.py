#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Dean Howell.
"""Original four-track diagnostic loader for an already linked 286 payload.

This builds test media only. It is not a production loader or installer.
"""
import struct

SECTOR=512
TRACKS=((14,0x0002,0x0000,0),(15,0x0001,0x0100,14*SECTOR),
        (15,0x0101,0x0000,29*SECTOR),(15,0x0101,0x0100,44*SECTOR))
MAX_PAYLOAD=59*SECTOR
# The installed prefix occupies up to six 17-sector tracks (4 heads), so it may
# cross into the next cylinder. Eight 15-sector floppy tracks hold its boot
# sector, up to 101 payload sectors, and the installer and floppy bootstrap.
# The near-segment budget (payload plus BSS below 0xf000) is checked separately
# by the media builder and is the tighter limit for the current payload.
INSTALLER_MAX_PAYLOAD=(6*17-1)*SECTOR
INSTALLER_MAX_STAGE=INSTALLER_MAX_PAYLOAD+5*SECTOR
FLOPPY_BYTES=1228800

def floppy(payload,entry,*,bss_end=None,poison_bss=False,poison_stack=None,verify_payload=False,installer_stage=False):
    if not isinstance(payload,bytes):raise TypeError('payload must be bytes')
    sectors=(len(payload)+SECTOR-1)//SECTOR
    limit=INSTALLER_MAX_STAGE if installer_stage else MAX_PAYLOAD
    if not 1<=len(payload)<=limit or not 0<=entry<len(payload):
        raise ValueError('payload or entry outside diagnostic loader bounds')
    if bss_end is not None and (not isinstance(bss_end,int) or not len(payload)<=bss_end<=0xf000):
        raise ValueError('BSS end outside diagnostic near-data bounds')
    if poison_bss and bss_end is None:raise ValueError('BSS poison requires a BSS range')
    if poison_stack is not None and (bss_end is None or not isinstance(poison_stack,int) or not 0<=poison_stack<=255):
        raise ValueError('stack poison requires a BSS range and a byte')
    # Read each bounded track into 1000:0000; on any failure emit EE.
    code=bytearray.fromhex('fa31c08ed0bc007c8ed8fbb800108ec0')
    if poison_bss and bss_end>len(payload):
        # Test-only: establish nonzero initial memory before the BIOS reads.
        code+=bytes.fromhex('fc bf')+struct.pack('<H',len(payload))+b'\xb9'+struct.pack('<H',bss_end-len(payload))
        code+=bytes.fromhex('b0a5 f3aa')
    remaining=sectors;branches=[];far_branches=[]
    # Stages of up to 89 sectors keep the original two-byte failure branches.
    # Larger stages place the failure code beyond their reach and branch
    # over a near jump instead.
    far=installer_stage and sectors>89
    tracks=TRACKS+((15,0x0201,0x0000,59*SECTOR),(15,0x0201,0x0100,74*SECTOR),
                   (15,0x0301,0x0000,89*SECTOR),(15,0x0301,0x0100,104*SECTOR)) if installer_stage else TRACKS
    for capacity,cx,dx,bx in tracks:
        count=min(remaining,capacity)
        if not count:break
        code+=b'\xbb'+struct.pack('<H',bx)+b'\xb8'+bytes((count,2))
        code+=b'\xb9'+struct.pack('<H',cx)+b'\xba'+struct.pack('<H',dx)
        if far:
            code+=bytes.fromhex('cd13 7303 e9');far_branches.append(len(code));code+=b'\0\0'
        else:
            code+=bytes.fromhex('cd1372');branches.append(len(code));code.append(0)
        remaining-=count
    checksum_branch=None
    if verify_payload:
        # Sum exactly the linked payload bytes, excluding last-sector padding.
        # This detects simple corruption; it is not an authenticity check.
        code+=bytes.fromhex('b80010 8ed8 31db 31f6 b9')+struct.pack('<H',len(payload))
        code+=bytes.fromhex('fc 31c0 ac 01c3 e2fb 81fb')+struct.pack('<H',sum(payload)&0xffff)
        code+=bytes.fromhex('75');checksum_branch=len(code);code.append(0)
    if bss_end is not None and bss_end>len(payload):
        # The last read may include sector padding. Clear all linked BSS and
        # alignment padding explicitly; never assume power-on RAM is zero.
        code+=bytes.fromhex('b80010 8ec0 fc bf')+struct.pack('<H',len(payload))
        code+=b'\xb9'+struct.pack('<H',bss_end-len(payload))+bytes.fromhex('30c0 f3aa')
    if poison_stack is not None:
        # Diagnostic instrumentation only; the bootstrap still uses SS=0.
        code+=bytes.fromhex('b80010 8ec0 fc bf')+struct.pack('<H',bss_end)
        code+=b'\xb9'+struct.pack('<H',0xfffe-bss_end)+b'\xb0'+bytes([poison_stack])+bytes.fromhex('f3aa')
    code+=bytes.fromhex('fab800108ed88ed0bcfefffbea')+struct.pack('<HH',entry,0x1000)
    failure=len(code);code+=bytes.fromhex('b0eee680ebfe')
    checksum_failure=len(code);code+=bytes.fromhex('b0ede680ebfe') if verify_payload else b''
    for at in branches:
        delta=failure-(at+1)
        if not -128<=delta<=127:raise ValueError('loader branch out of range')
        code[at]=delta&255
    for at in far_branches:
        code[at:at+2]=struct.pack('<h',failure-(at+2))
    if checksum_branch is not None:
        delta=checksum_failure-(checksum_branch+1)
        if not -128<=delta<=127:raise ValueError('checksum branch out of range')
        code[checksum_branch]=delta&255
    if len(code)>510:raise ValueError('loader exceeds boot sector')
    code+=bytes(510-len(code))+b'\x55\xaa'
    return bytes(code)+payload+bytes(FLOPPY_BYTES-SECTOR-len(payload))
