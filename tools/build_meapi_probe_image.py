#!/usr/bin/env python3
"""Build and inspect the relocatable, callable A64 diagnostic image."""
import argparse
import hashlib
import json
import pathlib
import subprocess

ROOT=pathlib.Path(__file__).resolve().parents[1]
SRC=ROOT/"exoboot/remote"

def run(*args):
    return subprocess.check_output([str(a) for a in args],text=True)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--prefix",default="aarch64-none-elf-")
    p.add_argument("--out",type=pathlib.Path,required=True)
    a=p.parse_args()
    out=a.out.resolve()
    out.mkdir(parents=True,exist_ok=True)
    def tool(suffix):return a.prefix+suffix
    flags=["-march=armv8-a","-Os","-ffreestanding","-fno-stack-protector",
           "-mgeneral-regs-only","-fPIC","-fvisibility=hidden",
           "-fno-asynchronous-unwind-tables","-fno-unwind-tables",
           "-fno-builtin","-Wall","-Wextra","-Werror"]
    objects=[]
    for stem in ("meapi_probe_image","meapi_probe_a64"):
        obj=out/(stem+".o")
        run(tool("gcc"),*flags,"-c",SRC/(stem+".c"),"-o",obj)
        objects.append(obj)
    elf=out/"meapi-probe.elf"
    raw=out/"meapi-probe.bin"
    run(tool("gcc"),"-nostdlib","-static","-Wl,--no-undefined",
        "-Wl,--build-id=none","-Wl,-T,"+str(SRC/"meapi_probe_image.ld"),
        *objects,"-o",elf)
    if run(tool("nm"),"-u",elf).strip():
        raise RuntimeError("undefined symbols")
    rel=run(tool("readelf"),"-r",elf)
    if "There are no relocations" not in rel:
        raise RuntimeError(rel)
    run(tool("objcopy"),"-O","binary",elf,raw)
    data=raw.read_bytes()
    if not 0<len(data)<=8192:raise RuntimeError("invalid image size")
    manifest={"format":"MEAPI-A64-CALLABLE-v1","entry_offset":0,
              "bytes":len(data),"sha256":hashlib.sha256(data).hexdigest(),
              "mailbox_alignment":128,"mailbox_bytes":128,
              "requires_trusted_caller":True}
    (out/"manifest.json").write_text(json.dumps(manifest,indent=2)+"\n")
    print(json.dumps(manifest,indent=2))

if __name__=="__main__":main()
