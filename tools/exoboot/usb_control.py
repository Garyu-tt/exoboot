#!/usr/bin/env python3
"""Exoboot local-consent USB control; no automatic configuration or retries."""
import argparse, hashlib, struct, zlib
from pathlib import Path
from usb_snapshot import select_interface
MAGIC=0x31434f45
VERSION=1
FRAME=struct.Struct("<8I")
COMMANDS={"ping":1,"status":2,"exit":3,"reload":4,"reboot":5,"poweroff":6,"probe":11}
MAX_STAGE=2*1024*1024

def frame(seq,op,a=0,b=0):
    raw=struct.pack("<7I",MAGIC,VERSION,seq,op,0,a,b)
    return raw+struct.pack("<I",zlib.crc32(raw))

def decode(raw,seq,op):
    if len(raw)!=FRAME.size:
        raise ValueError("short response")
    magic,ver,s,o,status,a,b,crc=FRAME.unpack(raw)
    if (magic,ver,s,o)!=(MAGIC,VERSION,seq,op) or crc!=zlib.crc32(raw[:28]):
        raise ValueError("bad response identity/CRC")
    if status:
        raise RuntimeError(f"device status {status}; do not retry uncertain writes")
    return a,b

class Session:
    def __init__(self,write,read):
        self.write=write
        self.read=read
        self.seq=1
        self.failed=False
    def command(self,op,a=0,b=0,payload=None):
        if self.failed or self.seq>=0xffffffff:
            raise RuntimeError("session ended; reconnect locally")
        try:
            msg=frame(self.seq,op,a,b)
            if self.write(msg)!=len(msg):
                raise IOError("short request")
            if payload is not None and self.write(payload)!=len(payload):
                raise IOError("short payload")
            result=decode(bytes(self.read(FRAME.size)),self.seq,op)
            self.seq+=1
            return result
        except Exception:
            self.failed=True
            raise
    def stage(self,slot,blob):
        if slot not in (1,2) or not 0<len(blob)<=MAX_STAGE:
            raise ValueError("stage must be 1..2 MiB")
        chunk,total=self.command(7,slot,len(blob))
        if chunk!=4096 or total!=len(blob):
            raise ValueError("unexpected stage geometry")
        for pos in range(0,len(blob),chunk):
            block=blob[pos:pos+chunk]
            if self.command(8,pos,len(block),block)!=(pos+len(block),len(blob)):
                raise ValueError("stage position mismatch")
        if self.command(9,payload=hashlib.sha256(blob).digest())!=(len(blob),slot):
            raise ValueError("stage receipt mismatch")
        return hashlib.sha256(blob).hexdigest()

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--vid",required=True,type=lambda s:int(s,0))
    p.add_argument("--pid",required=True,type=lambda s:int(s,0))
    p.add_argument("--write-id-file",type=Path,help="create four-byte USB ID config only; no USB action")
    p.add_argument("commands",nargs="*",choices=None,help="ping status probe exit reload reboot poweroff; stage-nyx:FILE or stage-runtime:FILE")
    a=p.parse_args()
    if not 0<a.vid<65535 or not 0<a.pid<65535:
        p.error("invalid VID/PID")
    if a.write_id_file:
        if a.commands:p.error("cannot combine ID file and device commands")
        with a.write_id_file.open("xb") as f:f.write(struct.pack("<HH",a.vid,a.pid))
        return
    if not a.commands:p.error("provide one or more commands")
    for i,cmd in enumerate(a.commands):
        if cmd not in COMMANDS and not cmd.startswith(("stage-nyx:","stage-runtime:")):
            p.error(f"unsupported command: {cmd}")
        if cmd in ("exit","reload","reboot","poweroff") and i!=len(a.commands)-1:
            p.error("session-ending command must be last")
    import usb.core,usb.util
    try:
        import libusb_package
        backend=libusb_package.get_libusb1_backend()
    except ImportError:
        backend=None
    devices=list(usb.core.find(find_all=True,idVendor=a.vid,idProduct=a.pid,backend=backend))
    if len(devices)!=1:raise ValueError("expected exactly one selected USB device")
    dev=devices[0];claimed=False
    try:
        intf=select_interface(dev.get_active_configuration())
        usb.util.claim_interface(dev,intf.bInterfaceNumber)
        claimed=True
        s=Session(lambda b:dev.write(1,b,timeout=15000),
                  lambda n:dev.read(0x81,n,timeout=15000))
        for cmd in a.commands:
            if cmd in COMMANDS:
                v,w=s.command(COMMANDS[cmd])
                print(f"{cmd}: ACK {v:#x} {w:#x}")
                if cmd=="probe":
                    if w!=87:raise ValueError("unexpected mailbox geometry")
                    words=[]
                    for i in range(0,w,2):words.extend(s.command(12,i))
                    words=words[:w]
                    print(f"R227 mailbox={words[0]:08x} status={words[4]:08x} pc={words[8]:08x} dispatches={words[10]} exception={words[19]:08x}")
                    print("mailbox:", " ".join(f"{x:08x}" for x in words))
            else:
                kind,path=cmd.split(":",1)
                src=Path(path)
                if not 0<src.stat().st_size<=MAX_STAGE:raise ValueError("file too large/empty")
                digest=s.stage(1 if kind=="stage-nyx" else 2,src.read_bytes())
                print(f"{kind}: staged, verified SHA256 {digest}")
        if a.commands[-1] not in ("exit","reload","reboot","poweroff"):
            s.command(3)
    finally:
        try:
            if claimed:usb.util.release_interface(dev,0)
        finally:usb.util.dispose_resources(dev)

if __name__=="__main__":
    main()
