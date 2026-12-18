#!/usr/bin/env python3
"""Package original native NVIDIA demo and matched BSP modules; never install/load."""
from pathlib import Path, PurePosixPath
import base64, gzip, hashlib, io, json, os, subprocess, sys, tarfile

B = Path(__file__).resolve().parent
O = B / 'p1-native-display-input-a6a743-v1'
O.mkdir(exist_ok=False)
sha = lambda b: hashlib.sha256(b).hexdigest()
gear = base64.b64decode((B/'native-gears-addon-a6a743-v1.tgz.b64').read_bytes(), validate=True)
assert len(gear) == 56639 and sha(gear) == '595e1fc366faf1333d9bfe6f877e39981d77e85f95ebc63c0666211855734be6'
mod = (B/'p1-native-input-display-modules-a6a743-v1'/'p1-native-input-display-modules-a6a743-v1.tgz').read_bytes()
assert len(mod) == 27224 and sha(mod) == 'dd4c2dbd5087539609fde25bc1cab4a7631246d6c208e115c7e7176deefe7749'
entries = []
for label, data in [('native-gears', gear), ('native-modules', mod)]:
    with tarfile.open(fileobj=io.BytesIO(data), mode='r:gz') as t:
        for m in t:
            p = PurePosixPath(m.name)
            assert not p.is_absolute() and '..' not in p.parts and m.isfile(), m.name
            b = t.extractfile(m).read()
            target = O/label/Path(*p.parts)
            target.parent.mkdir(parents=True, exist_ok=True)
            with target.open('xb') as f:
                f.write(b)
            entries.append({'path': target.relative_to(O).as_posix(), 'bytes':len(b), 'sha256':sha(b), 'mode':m.mode})
linux_base = '/mnt/c/Users/mIrbI/Documents/Exoboot-Skrillex-Continuation/cab492c50379/p0'
egl = linux_base + '/p1-host-egl-probe-20261218-v1/build-v2/runtime'
argv = ['wsl.exe','--exec','/usr/bin/qemu-aarch64','-cpu','cortex-a57',egl+'/lib/ld-linux-aarch64.so.1',
        '--inhibit-cache','--library-path',egl+'/lib','--list',
        linux_base+'/'+O.name+'/native-gears/gears']
r = subprocess.run(argv, capture_output=True, timeout=20)
(O/'loader.stdout').write_bytes(r.stdout)
(O/'loader.stderr').write_bytes(r.stderr)
record = {'schema':'p1-native-display-input-addon-v1','source_archives':[
    {'label':'native-gears','bytes':len(gear),'sha256':sha(gear)},
    {'label':'native-modules','bytes':len(mod),'sha256':sha(mod)}],
    'files':entries,'loader_preflight':{'argv':argv,'exit_code':r.returncode,'stdout_sha256':sha(r.stdout),'stderr_sha256':sha(r.stderr)},
    'physical_execution':False,'host_modules_loaded':False,'guest_os':False,'presentation':False}
(O/'preparation.json').write_text(json.dumps(record,indent=2)+'\n')
print(json.dumps(record['loader_preflight']))
assert r.returncode == 0, r.stderr.decode(errors='replace')
modes = {x['path']:x['mode'] for x in entries}
raw = io.BytesIO()
with tarfile.open(fileobj=raw,mode='w',format=tarfile.USTAR_FORMAT) as t:
    for p in sorted(O.rglob('*')):
        if not p.is_file(): continue
        data=p.read_bytes(); name=p.relative_to(O).as_posix()
        m=tarfile.TarInfo(name);m.size=len(data);m.mode=modes.get(name,0o644);m.mtime=0
        t.addfile(m,io.BytesIO(data))
payload=gzip.compress(raw.getvalue(),compresslevel=9,mtime=0)
archive=B/'p1-native-display-input-a6a743-v1.tgz'
with archive.open('xb') as f:f.write(payload)
receipt={'archive':str(archive),'bytes':len(payload),'sha256':sha(payload),'physical_execution':False}
(O/'package-receipt.json').write_text(json.dumps(receipt,indent=2)+'\n')
original=(B/'p1_s29_transfer_a6a743_v1.py').read_bytes()
assert sha(original)=='dd0de32604d4d25d44f7bd70a2eb5754de3347b3e6256501c35d8800d22d0876'
s=original.decode()
pairs=[('p1-s29-transfer-a6a743-v1','p1-nativeio-transfer-a6a743-v1'),
('1c1fb877eb667069a4336fe49703f3edb0cfbb1325e425118319370ab32a0bb6',sha(payload)),
("TAG = 'a6a743-s29a'","TAG = 'a6a743-nativeio1'"),
("BASE/'p1-s29-a6a743-v1.tar.gz'","BASE/'p1-native-display-input-a6a743-v1.tgz'"),
('== 6462867','== '+str(len(payload))),('7700-s29-receiver.txt','9600-nativeio-receiver.txt'),
('7701+i:04d','9601+i:04d'),('-s29-data.txt','-nativeio-data.txt'),
('verified P1 runtime and userspace archive','original native NVIDIA demo and matched S27 modules')]
for old,new in pairs:
    assert s.count(old)==1,(old,s.count(old))
    s=s.replace(old,new)
helper=B/'p1_nativeio_transfer_a6a743_v1.py'
with helper.open('x',encoding='utf-8',newline='\n') as f:f.write(s)
print(json.dumps(receipt))
subprocess.run([sys.executable,str(helper),'prepare'],check=True)

