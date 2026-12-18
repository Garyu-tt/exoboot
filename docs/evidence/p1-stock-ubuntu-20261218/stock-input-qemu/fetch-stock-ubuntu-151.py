#!/usr/bin/env python3
import pathlib,urllib.request,hashlib,time,json,subprocess,shutil,os
root=pathlib.Path('/srv/mirbi/memory/projects/p1-a6a743/stock-ubuntu-6.8.0-151')
root.mkdir()
name='linux-image-6.8.0-151-generic_6.8.0-151.151_amd64.deb'
url='https://archive.ubuntu.com/ubuntu/pool/main/l/linux-signed/'+name
expected='0100b9df02a44fd4038bf4f0b98e3f8699bfb6c398d8eeac3c607af34f96a2f8'
record={'purpose':'Reacquire existing project-pinned original Ubuntu kernel; no guest rebuild or patch','url':url,'source_pin':'Skrillex docs/linux-replay-inputs.sha256 at a6b32be83755ba734ef5290e33118e7c690c81bb','expected_sha256':expected,'signature_verification':False,'start_utc':time.strftime('%Y-%m-%dT%H:%M:%SZ',time.gmtime())}
p=root/name
with urllib.request.urlopen(url,timeout=45) as response, p.open('xb') as f:
 record['response_url']=response.url;record['http_status']=response.status;record['response_headers']=dict(response.headers)
 while True:
  data=response.read(1024*1024)
  if not data:break
  f.write(data)
  assert f.tell()<=64*1024**2
record['bytes']=p.stat().st_size;record['sha256']=hashlib.sha256(p.read_bytes()).hexdigest()
assert record['sha256']==expected
dpkg='/usr/bin/dpkg-deb';assert pathlib.Path(dpkg).is_file()
for label,args in [('control',[dpkg,'-I',str(p)]),('contents',[dpkg,'-c',str(p)]),('extract',[dpkg,'-x',str(p),str(root/'package-root')])]:
 r=subprocess.run(args,capture_output=True,timeout=30)
 (root/(label+'.stdout')).write_bytes(r.stdout);(root/(label+'.stderr')).write_bytes(r.stderr)
 record[label]={'command':args,'exit_code':r.returncode};assert r.returncode==0
kernel=root/'package-root/boot/vmlinuz-6.8.0-151-generic';data=kernel.read_bytes()
record['kernel']={'file':str(kernel),'bytes':len(data),'sha256':hashlib.sha256(data).hexdigest(),'boot_signature':data[0x202:0x206].decode('ascii'),'boot_protocol':hex(int.from_bytes(data[0x206:0x208],'little')),'relocatable':data[0x234],'kernel_alignment':int.from_bytes(data[0x230:0x234],'little'),'preferred_address':hex(int.from_bytes(data[0x258:0x260],'little')),'init_size':int.from_bytes(data[0x260:0x264],'little')}
assert record['kernel']['sha256']=='fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be'
record['end_utc']=time.strftime('%Y-%m-%dT%H:%M:%SZ',time.gmtime())
(root/'download.json').write_text(json.dumps(record,indent=2)+'\n');print(json.dumps(record,indent=2))
