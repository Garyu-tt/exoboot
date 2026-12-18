#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Extract stock Ubuntu ARM64 networking tools into a private native runtime.

Verify signed repository metadata and original package hashes. Never install a
package, run maintainer scripts, open a network interface or handle credentials.
The result is a host backend, not a modified guest image or a Wi-Fi driver.
"""
import argparse
import datetime
import gzip
import hashlib
import io
import json
import lzma
from pathlib import Path, PurePosixPath
import re
import shutil
import struct
import subprocess
import tarfile
import urllib.request

# Original Ubuntu Archive Automatic Signing Key (2018), distinct from the CD-image signer.
# https://documentation.ubuntu.com/security/software-integrity/image-verification/
BASE = "https://ports.ubuntu.com/ubuntu-ports/"
POCKETS = ("jammy", "jammy-updates", "jammy-security")
PACKAGES = ("wpasupplicant", "libc6", "libgcc-s1", "libcrypt1", "libdbus-1-3",
            "libnl-3-200", "libnl-genl-3-200", "libnl-route-3-200", "libpcsclite1",
            "libreadline8", "libssl3", "libtinfo6", "libsystemd0", "libcap2",
            "libgcrypt20", "libgpg-error0", "liblz4-1", "liblzma5", "libzstd1")
TOOLS = {"wpa_supplicant", "wpa_cli", "wpa_passphrase"}

def sha(data):
    return hashlib.sha256(data).hexdigest()

def save(path, data):
    path.write_text(json.dumps(data, indent=2) + "\n")

def get(url, path, limit):
    with urllib.request.urlopen(url, timeout=45) as response:
        data = response.read(limit+1)
    if len(data) > limit:
        raise ValueError("download exceeds bound")
    path.write_bytes(data)
    return data

def fields(data):
    result = {}
    last = None
    for line in data.splitlines():
        if line.startswith(" ") and last:
            result[last] += "\n" + line[1:]
        elif ": " in line:
            last, value = line.split(": ", 1)
            result[last] = value
    return result

def elf_info(data):
    if data[:6] != b"\x7fELF\x02\x01" or struct.unpack_from("<H",data,18)[0] != 183:
        raise ValueError("not an original ARM64 little endian ELF")
    header=struct.unpack_from("<16sHHIQQQIHHHHHH",data)
    sections=[struct.unpack_from("<IIQQQQIIQQ",data,header[6]+i*header[11]) for i in range(header[12])]
    needed=[]; soname=None
    for section in sections:
        if section[1] != 6: continue
        strings=sections[section[6]]
        table=data[strings[4]:strings[4]+strings[5]]
        for offset in range(section[4],section[4]+section[5],section[9]):
            tag,value=struct.unpack_from("<QQ",data,offset)
            if tag in (1,14):
                name=table[value:].split(b"\0",1)[0].decode()
                if not re.fullmatch(r"[A-Za-z0-9_.+-]+",name): raise ValueError("invalid ELF name")
                if tag==1: needed.append(name)
                else: soname=name
    return needed,soname

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--keyring",type=Path,required=True)
    parser.add_argument("--output",type=Path,required=True)
    parser.add_argument("--verification-root",type=Path,help="Existing verified native Ubuntu rootfs for its unchanged gpgv/loader")
    args=parser.parse_args()
    out=args.output.resolve();out.mkdir(exist_ok=False)
    meta=out/"metadata";meta.mkdir()
    cache=out/"packages";cache.mkdir()
    runtime=out/"runtime";runtime.mkdir()
    (runtime/"lib").mkdir();(runtime/"bin").mkdir()
    keyring=meta/"ubuntu-archive-keyring.gpg"
    shutil.copyfile(args.keyring,keyring)
    if args.verification_root:
        verification_root=args.verification_root.resolve()
        library=verification_root/"usr/lib/x86_64-linux-gnu"
        verifier=[str(library/"ld-linux-x86-64.so.2"),"--inhibit-cache","--library-path",str(library),str(verification_root/"usr/bin/gpgv")]
        verification_provenance={"root":str(verification_root),"gpgv_sha256":sha((verification_root/"usr/bin/gpgv").read_bytes()),"loader_sha256":sha((library/"ld-linux-x86-64.so.2").read_bytes())}
    else:
        verifier=["gpgv"];verification_provenance={"host_verifier":"gpgv"}
    selected={};indices=[]
    for pocket in POCKETS:
        release=meta/(pocket+".InRelease")
        text=get(BASE+"dists/"+pocket+"/InRelease",release,1024*1024)
        verify=subprocess.run(verifier+["--status-fd=1","--keyring",str(keyring),str(release)],capture_output=True,timeout=30)
        (meta/(pocket+".signature.stdout")).write_bytes(verify.stdout)
        (meta/(pocket+".signature.stderr")).write_bytes(verify.stderr)
        if verify.returncode or b"VALIDSIG F6ECB3762474EDA9D21B7022871920D1991BC93C" not in verify.stdout:
            raise ValueError("unverified official Ubuntu repository signature")
        path="main/binary-arm64/Packages.xz"
        expected=None
        section=False
        for line in text.decode().splitlines():
            if line=="SHA256:": section=True;continue
            if section and not line.startswith(" "): break
            if section:
                parts=line.split()
                if len(parts)==3 and parts[2]==path: expected=(parts[0],int(parts[1]))
        if not expected: raise ValueError("signed ARM64 package index absent")
        packed=get(BASE+"dists/"+pocket+"/"+path,meta/(pocket+".Packages.xz"),16*1024*1024)
        if (sha(packed),len(packed)) != expected: raise ValueError("signed package index mismatch")
        index=lzma.decompress(packed).decode()
        indices.append({"pocket":pocket,"inrelease_sha256":sha(text),"index_sha256":sha(packed),"index_bytes":len(packed),"signature_exit_code":verify.returncode})
        for block in index.split("\n\n"):
            entry=fields(block)
            name=entry.get("Package")
            if name not in PACKAGES or entry.get("Architecture") != "arm64": continue
            old=selected.get(name)
            if old and subprocess.run(["dpkg","--compare-versions",entry["Version"],"le",old["Version"]]).returncode==0: continue
            entry["pocket"]=pocket;selected[name]=entry
        print(json.dumps({"verified_pocket":pocket,"selected_packages":len(selected)}),flush=True)
    if set(selected)!=set(PACKAGES): raise ValueError("required native package unavailable")
    files={};packages=[]
    for name in PACKAGES:
        entry=selected[name]
        rel=PurePosixPath(entry["Filename"])
        if rel.is_absolute() or ".." in rel.parts or not str(rel).startswith("pool/"): raise ValueError("invalid signed package path")
        package=cache/rel.name
        data=get(BASE+str(rel),package,32*1024*1024)
        if sha(data)!=entry["SHA256"] or len(data)!=int(entry["Size"]): raise ValueError("signed package checksum mismatch")
        packages.append({k:entry.get(k) for k in ("Package","Version","Architecture","Filename","SHA256","Size","pocket")})
        process=subprocess.Popen(["dpkg-deb","--fsys-tarfile",str(package)],stdout=subprocess.PIPE)
        with tarfile.open(fileobj=process.stdout,mode="r|") as archive:
            for member in archive:
                path=PurePosixPath(member.name.removeprefix("./"))
                if path.is_absolute() or ".." in path.parts: raise ValueError("unsafe package member")
                if not member.isfile(): continue
                wanted_tool=path.name in TOOLS and (path.parent.as_posix() in ("sbin","bin","usr/sbin","usr/bin"))
                wanted_lib=(path.parts[0] in ("lib","usr") and ".so" in path.name)
                if not (wanted_tool or wanted_lib): continue
                payload=archive.extractfile(member).read()
                if payload[:4]!=b"\x7fELF": continue
                needed,soname=elf_info(payload)
                target=("bin/"+path.name) if wanted_tool else ("lib/"+(soname or path.name))
                record={"path":target,"bytes":len(payload),"sha256":sha(payload),"package":name,"package_member":str(path),"needed":needed}
                if target in files and files[target]["sha256"]!=record["sha256"]: raise ValueError("conflicting original ELF")
                (runtime/target).write_bytes(payload);(runtime/target).chmod(0o755)
                files[target]=record
        if process.wait(): raise ValueError("package extraction failed")
        print(json.dumps({"verified_package":name,"version":entry["Version"]}),flush=True)
    if not TOOLS <= {Path(x).name for x in files if x.startswith("bin/")}: raise ValueError("native tools absent")
    names={Path(x).name for x in files if x.startswith("lib/")}
    missing={n for f in files.values() for n in f["needed"] if n not in names}
    if missing: raise ValueError("unresolved original ELF dependencies: "+repr(sorted(missing)))
    qemu=shutil.which("qemu-aarch64")
    controls=[]
    if qemu:
        for tool in ("wpa_supplicant","wpa_cli"):
            argv=[qemu,"-cpu","cortex-a57",str(runtime/"lib/ld-linux-aarch64.so.1"),"--inhibit-cache","--library-path",str(runtime/"lib"),str(runtime/"bin"/tool),"-v"]
            p=subprocess.run(argv,capture_output=True,timeout=20)
            (out/(tool+".stdout")).write_bytes(p.stdout);(out/(tool+".stderr")).write_bytes(p.stderr)
            controls.append({"argv":argv,"exit_code":p.returncode,"stdout_sha256":sha(p.stdout),"stderr_sha256":sha(p.stderr)})
            if p.returncode: raise ValueError("native tool loader/version control failed")
    manifest={"schema":"p1-original-native-network-runtime-v1","created_utc":datetime.datetime.now(datetime.timezone.utc).isoformat(),"recipe_sha256":sha(Path(__file__).read_bytes()),"keyring_sha256":sha(keyring.read_bytes()),"verification":verification_provenance,"source":BASE,"indices":indices,"packages":packages,"files":sorted(files.values(),key=lambda f:f["path"]),"package_installation":False,"driver_development":False,"credentials_handled":False,"physical_execution":False,"qemu_scope":"original loader and version only","controls":controls}
    save(runtime/"MANIFEST.json",manifest)
    buffer=io.BytesIO()
    with tarfile.open(fileobj=buffer,mode="w",format=tarfile.USTAR_FORMAT) as archive:
        for path in sorted(runtime.rglob("*")):
            if not path.is_file(): continue
            data=path.read_bytes();info=tarfile.TarInfo(path.relative_to(runtime).as_posix());info.size=len(data);info.mode=0o755 if path.name!="MANIFEST.json" else 0o644;info.mtime=0
            archive.addfile(info,io.BytesIO(data))
    data=gzip.compress(buffer.getvalue(),compresslevel=9,mtime=0)
    (out/"native-network-tools.tar.gz").write_bytes(data)
    receipt={"archive":"native-network-tools.tar.gz","bytes":len(data),"sha256":sha(data),"manifest_sha256":sha((runtime/"MANIFEST.json").read_bytes()),"original_packages":len(packages),"original_elf_files":len(files),"physical_execution":False,"qemu_controls":controls}
    save(out/"receipt.json",receipt)
    print(json.dumps(receipt),flush=True)

if __name__=="__main__":
    main()
