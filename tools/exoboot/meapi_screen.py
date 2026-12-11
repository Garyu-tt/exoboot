#!/usr/bin/env python3
"""Receive a Nyx screenshot on an explicitly provisioned USB device."""
import argparse
import secrets
import struct
import time
import zlib
from pathlib import Path
from meapi_usb import encode,HELLO,REQUEST,REPLY,HEADER,SLOT
from usb_snapshot import select_interface
from frame_decode import ppm
from meapi_lz4 import unpack_frame
WIDTH,HEIGHT=1280,720
SIZE=WIDTH*HEIGHT*4
CHUNK=500

def reply(raw,generation,sequence):
    if len(raw)!=SLOT:raise ValueError("short reply")
    magic,ch,gen,seq,n,crc=HEADER.unpack_from(raw)
    if (magic,ch,gen,seq)!=(REPLY,0,generation,sequence) or not 12<=n<=512:
        raise ValueError("reply identity")
    p=raw[24:24+n]
    if any(raw[24+n:]) or zlib.crc32(raw[:20]+p)!=crc:raise ValueError("reply integrity")
    status,a,b=struct.unpack_from("<3I",p)
    if status>3 or (status and n!=12):raise ValueError("reply status")
    return status,a,b,p[12:]

def download(exchange,clock=time.monotonic,sleep=time.sleep,progress=lambda n:None,compressed=False,report=lambda n:None,between=lambda:None):
    st,a,b,data=exchange(struct.pack("<I",0x103 if compressed else 0x102))
    if st or not 0<a<=SIZE or (not compressed and a!=SIZE) or b!=(WIDTH<<16)|HEIGHT or data:
        raise ValueError("capture not available or snapshot busy")
    total=a
    pixels=read_pixels(exchange,total,clock,progress,report,between)
    if total!=SIZE:pixels=unpack_frame(pixels,SIZE)
    return ppm((WIDTH,HEIGHT,1,pixels))

def read_pixels(exchange,total,clock=time.monotonic,progress=lambda n:None,report=lambda n:None,between=lambda:None,batch=None):
    if not 0<total<=SIZE:raise ValueError("invalid screen size")
    report(total)
    deadline=clock()+300
    pixels=bytearray()
    while len(pixels)<total:
        if clock()>=deadline:raise TimeoutError("screenshot transfer deadline")
        between()
        start=len(pixels)
        offsets=list(range(start,min(total,start+4*CHUNK),CHUNK)) if batch else [start]
        results=list(batch(offsets)) if batch else [exchange(struct.pack("<2I",0x101,start))]
        if len(results)!=len(offsets):raise ValueError("incomplete read window")
        for offset,(st,a,b,data) in zip(offsets,results):
            if clock()>=deadline:raise TimeoutError("screenshot transfer deadline")
            if (st,a,b)!=(0,offset,total) or len(data)!=min(CHUNK,total-offset):
                raise ValueError("unexpected screenshot chunk; no retry")
            pixels.extend(data)
            if len(pixels)//262144!=offset//262144:progress(len(pixels))
    return pixels

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--vid",type=lambda s:int(s,0),required=True)
    p.add_argument("--pid",type=lambda s:int(s,0),required=True)
    p.add_argument("--lz4",action="store_true")
    p.add_argument("output",type=Path)
    a=p.parse_args()
    if not 0<a.vid<65535 or not 0<a.pid<65535:p.error("invalid USB identity")
    if a.output.exists():p.error("output exists")
    import usb.core,usb.util
    try:
        import libusb_package
        backend=libusb_package.get_libusb1_backend()
    except ImportError:backend=None
    devices=list(usb.core.find(find_all=True,idVendor=a.vid,idProduct=a.pid,backend=backend))
    if len(devices)!=1:raise RuntimeError("expected exactly one selected device")
    dev=devices[0]
    intf=select_interface(dev.get_active_configuration())
    usb.util.claim_interface(dev,intf.bInterfaceNumber)
    generation=secrets.randbelow(0xffffffff)+1
    seq=0
    def transfer(raw,expected):
        if dev.write(1,raw,timeout=5000)!=SLOT:raise IOError("short write")
        return reply(bytes(dev.read(0x81,SLOT,timeout=15000)),generation,expected)
    def exchange(payload):
        nonlocal seq
        seq+=1
        return transfer(encode(REQUEST,0,generation,seq,payload),seq)
    try:
        if transfer(encode(HELLO,0,generation,0),0)!=(0,512,4,b""):raise ValueError("unexpected hello")
        print("Connected. Requesting the current screen.",flush=True)
        image=download(exchange,compressed=a.lz4,report=lambda n:print(f"Wire bytes={n}; Raw bytes={SIZE}",flush=True),progress=lambda n:print(f"Received {n} bytes",flush=True))
        with a.output.open("xb") as f:f.write(image)
        print(f"Saved {a.output}",flush=True)
    finally:
        usb.util.release_interface(dev,intf.bInterfaceNumber)
        usb.util.dispose_resources(dev)
if __name__=="__main__":main()
