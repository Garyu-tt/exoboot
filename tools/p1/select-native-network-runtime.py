#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Select the original ELF dependency closure from a previously verified runtime.

No downloads, library changes, package installation or network-interface access.
The source preparation directory and its full signed-package proof are retained.
"""
import argparse
import gzip
import hashlib
import io
import json
from pathlib import Path, PurePosixPath
import tarfile

def sha(data):
    return hashlib.sha256(data).hexdigest()

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--prepared',type=Path,required=True)
    p.add_argument('--manifest-sha256',required=True)
    p.add_argument('--output',type=Path,required=True)
    a=p.parse_args()
    original=a.prepared/'runtime'
    data=(original/'MANIFEST.json').read_bytes()
    if sha(data)!=a.manifest_sha256:raise ValueError('verified original manifest changed')
    manifest=json.loads(data)
    files={f['path']:f for f in manifest['files']}
    pending=['bin/wpa_supplicant','bin/wpa_cli','bin/wpa_passphrase',
             'lib/ld-linux-aarch64.so.1','lib/libnss_files.so.2','lib/libnss_dns.so.2']
    selected=set()
    while pending:
        name=pending.pop()
        if name in selected:continue
        path=PurePosixPath(name)
        if path.is_absolute() or '..' in path.parts:raise ValueError('invalid runtime member')
        f=files[name]
        payload=(original/name).read_bytes()
        if sha(payload)!=f['sha256'] or len(payload)!=f['bytes']:raise ValueError('original ELF changed')
        selected.add(name)
        pending.extend('lib/'+n for n in f['needed'])
    a.output.mkdir(exist_ok=False)
    runtime=a.output/'runtime';runtime.mkdir()
    for name in sorted(selected):
        target=runtime/name;target.parent.mkdir(parents=True,exist_ok=True)
        target.write_bytes((original/name).read_bytes());target.chmod(0o755)
    manifest['files']=[files[name] for name in sorted(selected)]
    manifest['selection']={'recipe_sha256':sha(Path(__file__).read_bytes()),'original_manifest_sha256':sha(data),'purpose':'WPA executables and transitive DT_NEEDED closure, plus original files/DNS NSS modules','unchanged_original_elf_bytes':True,'qemu_control_required_before_physical':True}
    (runtime/'MANIFEST.json').write_text(json.dumps(manifest,indent=2)+'\n')
    buffer=io.BytesIO()
    with tarfile.open(fileobj=buffer,mode='w',format=tarfile.USTAR_FORMAT) as t:
        for path in sorted(runtime.rglob('*')):
            if not path.is_file():continue
            b=path.read_bytes();m=tarfile.TarInfo(path.relative_to(runtime).as_posix());m.size=len(b);m.mode=0o644 if path.name=='MANIFEST.json' else 0o755;m.mtime=0;t.addfile(m,io.BytesIO(b))
    archive=gzip.compress(buffer.getvalue(),compresslevel=9,mtime=0)
    (a.output/'native-network-tools.tar.gz').write_bytes(archive)
    receipt={'bytes':len(archive),'sha256':sha(archive),'manifest_sha256':sha((runtime/'MANIFEST.json').read_bytes()),'files':len(selected),'unchanged_original_elf_bytes':True,'physical_execution':False,'qemu_controls':manifest['controls']}
    (a.output/'receipt.json').write_text(json.dumps(receipt,indent=2)+'\n')
    print(json.dumps(receipt),flush=True)

if __name__=='__main__':
    main()
