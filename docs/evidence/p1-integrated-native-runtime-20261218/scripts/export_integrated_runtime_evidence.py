#!/usr/bin/env python3
"""Export only this lane's build artifacts; no hardware or account operations."""
from pathlib import Path
import base64,gzip,hashlib,io,json,tarfile
B=Path('/mnt/c/Users/mIrbI/Documents/Exoboot-Skrillex-Continuation/cab492c50379/p0')
P=B/'p1-integrated-runtime-20261218-v1'
O=P/'evidence-export-v1';O.mkdir(exist_ok=False)
files={}
def collect(prefix,directory):
 for path in directory.iterdir():
  if path.is_file() and path.suffix in ('.json','.stdout','.stderr','.log','.txt','.py') and 'expanded' not in path.name:
   files[prefix+'/'+path.name]=path.read_bytes()
collect('runtime',P)
for version in range(1,5):collect('runtime/build-v'+str(version),P/('build-v'+str(version)))
for name in ['MANIFEST.json','SHA256SUMS','integrated.mk','native-controls-reused.json','native-net-controls-reused.json']:
 files['runtime/final/'+name]=(P/'build-v4/runtime'/name).read_bytes()
collect('dependencies',B/'p1-integrated-deps-20261218-v2')
collect('atomic',B/'p1-integrated-atomic-20261218-v1')
z=B/'p1-host-zstd-20261218-v1'
collect('zstd',z)
for version in [1,2]:collect('zstd/build-v'+str(version),z/('build-v'+str(version)))
inventory=[{'path':n,'bytes':len(d),'sha256':hashlib.sha256(d).hexdigest()} for n,d in sorted(files.items())]
files['export-manifest.json']=(json.dumps({'files':inventory,'physical_execution':False},indent=2)+'\n').encode()
stream=io.BytesIO()
with tarfile.open(fileobj=stream,mode='w',format=tarfile.USTAR_FORMAT) as t:
 for name,data in sorted(files.items()):
  e=tarfile.TarInfo(name);e.size=len(data);e.mode=0o644;e.mtime=0;t.addfile(e,io.BytesIO(data))
history=gzip.compress(stream.getvalue(),9,mtime=0)
artifacts={'build-history.tar.gz':history,'integrated-runtime-arm64-addon.tar.gz':(P/'build-v4/integrated-runtime-arm64-addon.tar.gz').read_bytes()}
receipt=[]
for name,data in artifacts.items():
 (O/name).write_bytes(data)
 wire=base64.b64encode(data).decode();parts=[]
 for i,start in enumerate(range(0,len(wire),80000)):
  part=name+'.'+str(i).zfill(3)+'.b64';(O/part).write_text(wire[start:start+80000]);parts.append(part)
 receipt.append({'name':name,'bytes':len(data),'sha256':hashlib.sha256(data).hexdigest(),'parts':parts})
(O/'receipt.json').write_text(json.dumps(receipt,indent=2)+'\n');print(json.dumps(receipt),flush=True)
