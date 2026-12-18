#!/usr/bin/env python3
"""Read original archives and the produced CPIO independently of the builder."""
from pathlib import Path
import gzip,hashlib,io,json,stat,tarfile
base=Path('/srv/mirbi/memory/projects/p1-a6a743')
work=base/'stock-gpu-probe-01'
image=work/'image/initramfs-p1-stock-gpu-6.8.0-151.cpio.gz'
packed=image.read_bytes()
cpio=gzip.decompress(packed)
entries={}
position=0
while True:
 header=cpio[position:position+110]
 assert header[:6]==b'070701'
 fields=[int(header[6+i*8:14+i*8],16) for i in range(13)]
 size,namesize=fields[6],fields[11]
 name=cpio[position+110:position+110+namesize]
 assert name.endswith(b'\0')
 name=name[:-1].decode()
 data_start=(position+110+namesize+3)&~3
 data=cpio[data_start:data_start+size]
 assert len(data)==size
 position=(data_start+size+3)&~3
 if name=='TRAILER!!!':break
 assert name not in entries
 entries[name]=(fields[1],fields[2],fields[3],fields[5],data)
assert not any(cpio[position:])
originals=[]
with tarfile.open(base/'alpine-input/alpine-minirootfs-3.25.1-x86_64.tar.gz') as original:
 for member in original:
  name=member.name
  while name.startswith('./'):name=name[2:]
  name=name.rstrip('/')
  if not name or name=='.':continue
  if member.isfile():mode=stat.S_IFREG; data=original.extractfile(member).read()
  elif member.issym():mode=stat.S_IFLNK; data=member.linkname.encode()
  elif member.isdir():mode=stat.S_IFDIR; data=b''
  else:raise AssertionError(member.name)
  assert entries[name]==((member.mode&0o7777)|mode,member.uid,member.gid,int(member.mtime),data),name
  originals.append(name)
assert len(originals)==520
modules=[]
for name in ['virtio_dma_buf.ko','virtio-gpu.ko']:
 original=(work/'image/modules'/name).read_bytes()
 assert entries['p1/gpu-modules/'+name][4]==original
 modules.append({'name':name,'bytes':len(original),'sha256':hashlib.sha256(original).hexdigest(),'cpio_matches_original_signed_elf':True})
result={'schema':'p1-stock-gpu-cpio-preservation-v1','builder_imported':False,'image_bytes':len(packed),'image_sha256':hashlib.sha256(packed).hexdigest(),'cpio_sha256':hashlib.sha256(cpio).hexdigest(),'original_distribution_entries':len(originals),'byte_mode_owner_mtime_checks_pass':True,'modules':modules,'additions':sorted(set(entries)-set(originals)),'scope':'Archive byte inspection only. No execution, kernel rebuild, package patch or host device action.'}
print(json.dumps(result,indent=2))
