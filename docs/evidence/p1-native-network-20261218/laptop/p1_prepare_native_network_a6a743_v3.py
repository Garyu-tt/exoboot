#!/usr/bin/env python3
"""Materialize already verified stock ARM64 files; no installation or interfaces."""
from pathlib import Path, PurePosixPath
import gzip,hashlib,io,json,os,subprocess,tarfile,time,urllib.request
BASE=Path(__file__).resolve().parent
OUT=BASE/'p1-native-network-tools-a6a743-v3'
MANIFEST=BASE/'native-network-selected-manifest-a6a743.json'
SHA='3f0d8753e1f0414bc144b6e05405e6fcca2b9d625e8d04fed3dcf526b8834212'
sha=lambda b:hashlib.sha256(b).hexdigest()
OUT.mkdir(exist_ok=False)
(OUT/'packages').mkdir();runtime=OUT/'runtime';runtime.mkdir()
transport=MANIFEST.read_bytes();data=transport.replace(b'\r\n',b'\n');assert sha(data)==SHA
manifest=json.loads(data);wanted=manifest['files'];packages={x['Package']:x for x in manifest['packages']}
sources=[]
for name in sorted({x['package'] for x in wanted}):
    package=packages[name];p=PurePosixPath(package['Filename'])
    assert not p.is_absolute() and '..' not in p.parts and str(p).startswith('pool/')
    url='https://ports.ubuntu.com/ubuntu-ports/'+str(p)
    with urllib.request.urlopen(url,timeout=45) as response: payload=response.read(32*1024*1024)
    assert len(payload)==int(package['Size']) and sha(payload)==package['SHA256']
    local=OUT/'packages'/p.name;local.write_bytes(payload)
    required={x['package_member']:x for x in wanted if x['package']==name}
    found=set()
    proc=subprocess.Popen(['dpkg-deb','--fsys-tarfile',str(local)],stdout=subprocess.PIPE)
    with tarfile.open(fileobj=proc.stdout,mode='r|') as archive:
        for member in archive:
            path=member.name.removeprefix('./')
            if path not in required:continue
            assert member.isfile() and path not in found
            record=required[path];b=archive.extractfile(member).read()
            assert len(b)==record['bytes'] and sha(b)==record['sha256']
            target=runtime/record['path'];target.parent.mkdir(parents=True,exist_ok=True)
            with target.open('xb') as stream:stream.write(b)
            target.chmod(0o755);found.add(path)
    assert proc.wait()==0 and found==set(required)
    sources.append({'package':name,'url':url,'sha256':sha(payload)})
    print(json.dumps({'package':name,'verified_original_files':len(found)}),flush=True)
(runtime/'MANIFEST.json').write_bytes(data)
controls=[]
qemu=Path('/usr/bin/qemu-aarch64');assert qemu.is_file()
loader=runtime/'lib/ld-linux-aarch64.so.1'
for name in ['wpa_supplicant','wpa_cli']:
    argv=[str(qemu),'-cpu','cortex-a57',str(loader),'--inhibit-cache','--library-path',str(runtime/'lib'),str(runtime/'bin'/name),'-v']
    p=subprocess.run(argv,capture_output=True,timeout=25)
    (OUT/(name+'.stdout')).write_bytes(p.stdout);(OUT/(name+'.stderr')).write_bytes(p.stderr)
    controls.append({'argv':argv,'exit_code':p.returncode,'stdout_sha256':sha(p.stdout),'stderr_sha256':sha(p.stderr)})
    assert p.returncode==0
buffer=io.BytesIO()
with tarfile.open(fileobj=buffer,mode='w',format=tarfile.USTAR_FORMAT) as archive:
    for path in sorted(runtime.rglob('*')):
        if not path.is_file():continue
        b=path.read_bytes();entry=tarfile.TarInfo(path.relative_to(runtime).as_posix());entry.size=len(b)
        entry.mode=0o644 if path.name=='MANIFEST.json' else 0o755;entry.mtime=0
        archive.addfile(entry,io.BytesIO(b))
packed=gzip.compress(buffer.getvalue(),compresslevel=9,mtime=0)
(OUT/'native-network-tools.tar.gz').write_bytes(packed)
receipt={'archive':'native-network-tools.tar.gz','bytes':len(packed),'sha256':sha(packed),'uncompressed_tar_sha256':sha(buffer.getvalue()),'manifest_sha256':SHA,'manifest_transport_sha256':sha(transport),'manifest_transport_crlf':transport.count(b'\r\n'),'original_elf_files':len(wanted),'package_installation':False,'interfaces_opened':False,'credentials_handled':False,'physical_execution':False,'qemu_sha256':sha(qemu.read_bytes()),'qemu_scope':'original private loader and original binary -v only','controls':controls,'sources':sources}
(OUT/'receipt.json').write_text(json.dumps(receipt,indent=2)+'\n')
print(json.dumps(receipt),flush=True)
