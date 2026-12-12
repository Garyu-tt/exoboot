#!/usr/bin/env python3
"""Exoboot local-consent USB control; no automatic configuration or retries."""
import argparse, hashlib, struct, sys, zlib
from pathlib import Path
from usb_snapshot import select_interface
MAGIC=0x31434f45
VERSION=1
FRAME=struct.Struct("<8I")
COMMANDS={"ping":1,"status":2,"exit":3,"reload":4,"reboot":5,"poweroff":6,"probe":11}
MAX_STAGE=2*1024*1024
R227_WORDS=87
R227_EXPECTED=(
    (0,"done",0x534b523b),(4,"status",4),(8,"pc",0x004d0282),(9,"pc_hi",0),
    (10,"dispatches",384),(11,"generated",55040),(17,"stage",10),(18,"current_el_raw",12),
    (19,"exception",0),(30,"simd_enabled",1),(31,"cache_hits",75),(32,"translations",230),
    (39,"calls",15),(40,"returns",13),(49,"relocations",78),(50,"sections",7),
    (57,"pushes",28),(64,"opcode_bytes_word0",0x08628b44),(69,"pops",16),
    (72,"efi_calls",3),(73,"efi_last_status_lo",3),(74,"efi_last_status_hi",0x80000000),
    (75,"cpuid_calls",6),(76,"cpuid_leaf",0),(78,"cpuid_eax",7),
    (79,"cpuid_ebx",0x69726b53),(80,"cpuid_ecx",0x21555043),
    (81,"cpuid_edx",0x78656c6c),(82,"rdtsc_calls",3),
    (83,"stall_calls",1),(84,"virtual_ticks_lo",1000000),(85,"virtual_ticks_hi",0),
    (86,"divide_calls",1),
)

class DeviceRejected(RuntimeError):
    """A valid sequenced response reporting a deterministic device error."""
    def __init__(self,op,status,a,b):
        self.op=op;self.status=status;self.a=a;self.b=b
        super().__init__(
            f"device rejected op {op:#x}: status={status} a={a:#x} b={b:#x}; "
            "accepted sequence will not be retried")

def r227_mismatches(words):
    if len(words)!=R227_WORDS:
        raise ValueError(f"unexpected R227 mailbox geometry: {len(words)} words")
    if any(type(value) is not int or not 0<=value<=0xffffffff for value in words):
        raise ValueError("invalid R227 mailbox word")
    return [(index,name,words[index],expected)
            for index,name,expected in R227_EXPECTED if words[index]!=expected]

def verify_r227(probe_word0,words):
    mismatches=r227_mismatches(words)
    if probe_word0!=words[0]:
        raise ValueError(
            f"R227 probe/snapshot completion mismatch: {probe_word0:#x} != {words[0]:#x}")
    return mismatches

def frame(seq,op,a=0,b=0,status=0):
    raw=struct.pack("<7I",MAGIC,VERSION,seq,op,status,a,b)
    return raw+struct.pack("<I",zlib.crc32(raw))

def decode(raw,seq,op):
    if len(raw)!=FRAME.size:
        raise ValueError("short response")
    magic,ver,s,o,status,a,b,crc=FRAME.unpack(raw)
    if (magic,ver,s,o)!=(MAGIC,VERSION,seq,op) or crc!=zlib.crc32(raw[:28]):
        raise ValueError("bad response identity/CRC")
    if status:
        raise DeviceRejected(op,status,a,b)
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
        except DeviceRejected:
            # The valid response proves that firmware consumed this sequence.
            self.seq+=1
            raise
        except BaseException:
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

def execute_commands(s,commands):
    ended=False
    cleanup_attempted=False
    def end_foreground():
        nonlocal ended,cleanup_attempted
        if ended or cleanup_attempted or s.failed:
            return
        cleanup_attempted=True
        if s.seq>=0xffffffff:
            raise RuntimeError("cannot send EXO_EXIT: sequence exhausted")
        s.command(COMMANDS["exit"])
        ended=True
    try:
        for cmd in commands:
            if cmd in COMMANDS:
                # An explicit exit is itself the single cleanup attempt. Do not
                # resend it if the device deterministically rejects it.
                if cmd=="exit":cleanup_attempted=True
                v,w=s.command(COMMANDS[cmd])
                if cmd in ("exit","reload","reboot","poweroff"):ended=True
                print(f"{cmd}: ACK {v:#x} {w:#x}")
                if cmd=="probe":
                    if w!=R227_WORDS:raise ValueError("unexpected mailbox geometry")
                    words=[]
                    for i in range(0,w,2):words.extend(s.command(12,i))
                    words=words[:w]
                    print(f"R227 mailbox={words[0]:08x} status={words[4]:08x} pc={words[8]:08x} dispatches={words[10]} exception={words[19]:08x}")
                    print("mailbox:", " ".join(f"{x:08x}" for x in words))
                    mismatches=verify_r227(v,words)
                    if mismatches:
                        print("R227 strict verdict: DIFFERENT")
                        for index,name,actual,expected in mismatches:
                            print(f"word[{index}] {name}: actual={actual:08x} expected={expected:08x}")
                        raise RuntimeError(f"R227 strict telemetry verification failed ({len(mismatches)} fields)")
                    print("R227 strict verdict: PASS")
            else:
                kind,path=cmd.split(":",1)
                src=Path(path)
                if not 0<src.stat().st_size<=MAX_STAGE:raise ValueError("file too large/empty")
                digest=s.stage(1 if kind=="stage-nyx" else 2,src.read_bytes())
                print(f"{kind}: staged, verified SHA256 {digest}")
    except BaseException as exc:
        if isinstance(exc,DeviceRejected) and exc.op==COMMANDS["probe"] and exc.status==6:
            if hasattr(exc,"add_note"):exc.add_note("R227 classification: PRELAUNCH_INPUT_FAILURE")
        try:
            end_foreground()
        except BaseException as cleanup_exc:
            print(f"foreground EXO_EXIT cleanup failed: {cleanup_exc}",file=sys.stderr)
            if hasattr(exc,"add_note"):
                exc.add_note(f"foreground EXO_EXIT cleanup failed: {cleanup_exc}")
        raise
    else:
        end_foreground()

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
    dev=devices[0];claimed_interface=None
    try:
        intf=select_interface(dev.get_active_configuration())
        usb.util.claim_interface(dev,intf.bInterfaceNumber)
        claimed_interface=intf.bInterfaceNumber
        s=Session(lambda b:dev.write(1,b,timeout=15000),
                  lambda n:dev.read(0x81,n,timeout=15000))
        execute_commands(s,a.commands)
    finally:
        try:
            if claimed_interface is not None:
                usb.util.release_interface(dev,claimed_interface)
        finally:usb.util.dispose_resources(dev)

if __name__=="__main__":
    main()
