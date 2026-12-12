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

def decode_record(raw):
    if len(raw)!=88:raise ValueError("invalid record size")
    magic,seq,good,trial,tries=struct.unpack_from("<5I",raw)
    hashes=(raw[20:52],raw[52:84])
    h=2166136261
    for v in raw[:84]:h=((h^v)*16777619)&0xffffffff
    if (magic!=MAGIC or not seq or good>1 or trial>2 or
        (trial==2 and tries!=0) or
        (trial!=2 and (trial==good or tries>2 or not any(hashes[trial]))) or
        not any(hashes[good]) or h!=struct.unpack_from("<I",raw,84)[0]):
        raise ValueError("invalid record")
    return dict(seq=seq,good=good,trial=trial,tries=tries,
                digests=[v.hex() for v in hashes])

def inspect(root,safe=False):
    prefix="exoboot-safe-nyx" if safe else "exoboot-nyx"
    m="safe-nyx-ab" if safe else "nyx-ab"
    records=[];valid=[]
    for i in range(2):
        path=root/"exoboot"/(m+"."+str(i))
        try:
            r=decode_record(path.read_bytes())
        except FileNotFoundError:
            records.append({"state":"absent"});continue
        except OSError as e:
            records.append({"state":"io_error","error":str(e)});continue
        except ValueError as e:
            records.append({"state":"invalid","error":str(e)});continue
        records.append({"state":"valid",**r});valid.append((i,r))
    latest=None
    if any(r["state"]=="io_error" for r in records):
        state="io_error"
    elif len(valid)==2 and valid[0][1]["seq"]==valid[1][1]["seq"]:
        state="ambiguous"
    elif valid:
        latest=max(valid,key=lambda v:v[1]["seq"])
        state="valid"
    else:
        state="absent" if all(r["state"]=="absent" for r in records) else "invalid"
    slots={}
    for i,slot in enumerate(("A","B")):
        path=root/"bootloader/sys"/(prefix+"-"+slot.lower()+".bin")
        try:
            data=image(path,safe);digest=hashlib.sha256(data).hexdigest()
            expected=latest[1]["digests"][i] if latest else None
            slots[slot]=dict(state="valid_image",size=len(data),sha256=digest,
                             matches_journal=(digest==expected) if expected and int(expected,16) else None)
        except FileNotFoundError:slots[slot]={"state":"absent"}
        except (OSError,ValueError) as e:slots[slot]={"state":"invalid","error":str(e)}
    result=dict(journal_state=state,records=records,slots=slots)
    if latest:
        i,r=latest
        result.update(record_index=i,sequence=r["seq"],confirmed_slot="AB"[r["good"]],
                      trial_slot=None if r["trial"]==2 else "AB"[r["trial"]],
                      attempts_remaining=r["tries"])
    return result

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("sd_root",type=Path)
    p.add_argument("--candidate",type=Path)
    p.add_argument("--safe",action="store_true")
    p.add_argument("--inspect",action="store_true",help="read-only journal and slot verification")
    p.add_argument("--ab-ipl-installed",action="store_true",
                   help="confirm the new A/B-capable IPL has been installed")
    a=p.parse_args()
    if a.inspect:
        if a.candidate or a.ab_ipl_installed:p.error("--inspect cannot be combined with provisioning options")
        import json
        print(json.dumps(inspect(a.sd_root,a.safe),indent=2))
        return
    if not a.ab_ipl_installed:p.error("provisioning requires --ab-ipl-installed")
    print(provision(a.sd_root,a.candidate,a.safe))

if __name__=="__main__":main()
