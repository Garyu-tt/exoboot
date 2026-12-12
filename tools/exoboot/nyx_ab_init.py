#!/usr/bin/env python3
"""Offline one-time provisioning of two Nyx slots. Never changes IPL or legacy Nyx."""
import argparse
import hashlib
import os
from pathlib import Path
import struct

MAGIC=0x3142584e

def record(good_digest, trial_digest=None):
    if len(good_digest)!=32 or not any(good_digest):raise ValueError("invalid A digest")
    if trial_digest is not None and (len(trial_digest)!=32 or not any(trial_digest)):
        raise ValueError("invalid B digest")
    raw=struct.pack("<5I",MAGIC,1,0,1 if trial_digest else 2,2 if trial_digest else 0)
    raw+=good_digest+(trial_digest or bytes(32))
    h=2166136261
    for v in raw:h=((h^v)*16777619)&0xffffffff
    return raw+struct.pack("<I",h)

def image(path, safe):
    b=path.read_bytes()
    if not 0xa0<=len(b)<=2*1024*1024 or b[0x98:0x9c]!=b"GCTC" or not b[0x9c:0x9f].isdigit():
        raise ValueError("invalid Nyx: "+str(path))
    if b[0x9f] not in ((0x53,) if safe else (0,0x4e)):
        raise ValueError("profile mismatch: "+str(path))
    return b

def put(path,data):
    with path.open("xb") as f:
        f.write(data);f.flush();os.fsync(f.fileno())
    if path.read_bytes()!=data:raise IOError("readback mismatch: "+str(path))

def provision(root, candidate=None, safe=False):
    prefix="exoboot-safe-nyx" if safe else "exoboot-nyx"
    m="safe-nyx-ab" if safe else "nyx-ab"
    directory=root/"bootloader/sys"
    legacy=directory/(prefix+".bin")
    a,b=directory/(prefix+"-a.bin"),directory/(prefix+"-b.bin")
    j0,j1=root/"exoboot"/(m+".0"),root/"exoboot"/(m+".1")
    if any(p.exists() for p in (a,b,j0,j1)):raise FileExistsError("A/B already exists or partially provisioned; inspect before retry")
    good=image(legacy,safe);new=image(candidate,safe) if candidate else None
    ga=hashlib.sha256(good).digest();gb=hashlib.sha256(new).digest() if new else None
    put(a,good)
    if new:put(b,new)
    put(j0,record(ga,gb))
    return {"A":ga.hex(),"B":gb.hex() if gb else None,"trial":bool(gb)}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("sd_root",type=Path)
    p.add_argument("--candidate",type=Path)
    p.add_argument("--safe",action="store_true")
    p.add_argument("--ab-ipl-installed",action="store_true",required=True,
                   help="confirm the new A/B-capable IPL has been installed")
    a=p.parse_args()
    print(provision(a.sd_root,a.candidate,a.safe))

if __name__=="__main__":main()
