#!/usr/bin/env python3
"""MEAPI EMX1 read-only pilot codec and USB diagnostic client."""
import argparse
import secrets
import struct
import zlib
from usb_snapshot import select_interface
HEADER=struct.Struct("<6I")
SLOT=536
HELLO=0x31484d45
REQUEST=0x31584d45
REPLY=0x31524d45

def encode(magic,channel,generation,sequence,payload=b""):
    if not 0<generation<=0xffffffff or not 0<=channel<4 or not 0<=sequence<0xffffffff or len(payload)>512:
        raise ValueError("invalid frame")
    if magic==HELLO:
        if channel or sequence or payload:raise ValueError("invalid hello")
    elif magic==REQUEST:
        if not sequence or not payload:raise ValueError("invalid request")
    else:raise ValueError("invalid magic")
    head=struct.pack("<5I",magic,channel,generation,sequence,len(payload))
    return (head+struct.pack("<I",zlib.crc32(head+payload))+payload).ljust(SLOT,b"\0")

def decode(raw,generation):
    if len(raw)!=SLOT:raise ValueError("short slot")
    magic,ch,gen,seq,length,crc=HEADER.unpack_from(raw)
    if magic!=REPLY or ch>=4 or gen!=generation or length!=12 or seq==0xffffffff:
        raise ValueError("bad reply identity")
    payload=raw[24:36]
    if any(raw[36:]) or zlib.crc32(raw[:20]+payload)!=crc:
        raise ValueError("bad reply CRC or padding")
    status,a,b=struct.unpack("<3I",payload)
    if status>3:raise ValueError("unknown status")
    return ch,seq,status,a,b

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--vid",type=lambda s:int(s,0),required=True)
    p.add_argument("--pid",type=lambda s:int(s,0),required=True)
    args=p.parse_args()
    if not 0<args.vid<65535 or not 0<args.pid<65535:p.error("invalid USB identity")
    import usb.core,usb.util
    try:
        import libusb_package
        backend=libusb_package.get_libusb1_backend()
    except ImportError:backend=None
    devices=list(usb.core.find(find_all=True,idVendor=args.vid,idProduct=args.pid,backend=backend))
    if len(devices)!=1:raise RuntimeError("expected exactly one selected device")
    dev=devices[0]
    intf=select_interface(dev.get_active_configuration())
    usb.util.claim_interface(dev,intf.bInterfaceNumber)
    gen=secrets.randbelow(0xffffffff)+1
    def send(raw):
        if dev.write(1,raw,timeout=5000)!=SLOT:raise IOError("short write")
    def receive():
        return decode(bytes(dev.read(0x81,SLOT,timeout=5000)),gen)
    try:
        send(encode(HELLO,0,gen,0))
        if receive()!=(0,0,0,512,4):raise RuntimeError("unexpected hello")
        # Two read-only commands may be outstanding together.
        send(encode(REQUEST,0,gen,1,struct.pack("<I",1)))
        send(encode(REQUEST,0,gen,2,struct.pack("<I",2)))
        replies=[receive(),receive()]
        if {(c,s,st) for c,s,st,a,b in replies}!={(0,1,0),(0,2,0)}:
            raise RuntimeError("unexpected response")
        for reply in replies:print("MEAPI ACK",reply)
    finally:
        usb.util.release_interface(dev,intf.bInterfaceNumber)
        usb.util.dispose_resources(dev)

if __name__=="__main__":main()
