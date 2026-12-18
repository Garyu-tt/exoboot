#!/usr/bin/env python3
import pathlib,urllib.request,hashlib,time,json,subprocess,lzma,shutil
root=pathlib.Path('/srv/mirbi/memory/projects/p1-a6a743/stock-ubuntu-6.8.0-151')
out=root/'module-inspection';out.mkdir()
record={'purpose':'Inspect original Ubuntu companion module package and kernel config; no install or rebuild','start_utc':time.strftime('%Y-%m-%dT%H:%M:%SZ',time.gmtime()),'downloads':[]}
def download(url,name,maximum):
 p=out/name
 with urllib.request.urlopen(url,timeout=45) as response,p.open('xb') as f:
  headers=dict(response.headers);final=response.url
  while True:
   data=response.read(1024*1024)
   if not data:break
   f.write(data);assert f.tell()<=maximum
 data=p.read_bytes()
 record['downloads'].append({'url':url,'response_url':final,'file':name,'bytes':len(data),'sha256':hashlib.sha256(data).hexdigest(),'headers':headers})
 return data
release=download('https://archive.ubuntu.com/ubuntu/dists/noble-updates/InRelease','InRelease',4*1024**2)
index=download('https://archive.ubuntu.com/ubuntu/dists/noble-updates/main/binary-amd64/Packages.xz','Packages.xz',32*1024**2)
lines=release.decode().splitlines();i=lines.index('SHA256:')+1;expected=None
for line in lines[i:]:
 if not line.startswith(' '):break
 digest,size,name=line.split()
 if name=='main/binary-amd64/Packages.xz':expected=(digest,int(size));break
assert expected==(hashlib.sha256(index).hexdigest(),len(index))
record['release_index_hash_checked']=True
keyring=pathlib.Path('/usr/share/keyrings/ubuntu-archive-keyring.gpg');gpg=shutil.which('gpgv')
record['release_signature_verified']=False
if keyring.is_file() and gpg:
 cmd=[gpg,'--keyring',str(keyring),str(out/'InRelease')]
 p=subprocess.run(cmd,capture_output=True,timeout=20)
 (out/'gpgv.stdout').write_bytes(p.stdout);(out/'gpgv.stderr').write_bytes(p.stderr)
 record['release_signature']={'command':cmd,'exit_code':p.returncode,'keyring_sha256':hashlib.sha256(keyring.read_bytes()).hexdigest()}
 assert p.returncode==0
 record['release_signature_verified']=True
name='linux-modules-6.8.0-151-generic';entry=None
for stanza in lzma.decompress(index).decode().split('\n\n'):
 fields={}
 for line in stanza.splitlines():
  if line and not line.startswith(' ') and ':' in line:
   k,v=line.split(':',1);fields[k]=v.strip()
 if fields.get('Package')==name and fields.get('Version')=='6.8.0-151.151':
  entry=fields;break
assert entry is not None, 'Pinned companion package not present in current official index'
record['package_entry']=entry
package_name=entry['Filename'].split('/')[-1]
data=download('https://archive.ubuntu.com/ubuntu/'+entry['Filename'],package_name,128*1024**2)
assert len(data)==int(entry['Size']) and hashlib.sha256(data).hexdigest()==entry['SHA256']
record['package_index_hash_checked']=True
for label,args in [('contents',['/usr/bin/dpkg-deb','-c',str(out/package_name)]),('extract',['/usr/bin/dpkg-deb','-x',str(out/package_name),str(out/'package-root')])]:
 p=subprocess.run(args,capture_output=True,timeout=45)
 (out/(label+'.stdout')).write_bytes(p.stdout);(out/(label+'.stderr')).write_bytes(p.stderr);assert p.returncode==0
record['config_files']=[]
for p in (out/'package-root/boot').glob('config-*'):
 data=p.read_bytes();config=data.decode();wanted=('CONFIG_VIRTIO','CONFIG_DRM','CONFIG_INPUT','CONFIG_EXT4','CONFIG_MODULE','CONFIG_DEVTMPFS','CONFIG_BLK_DEV_INITRD','CONFIG_SMP','CONFIG_X86','CONFIG_ACPI','CONFIG_UNIX','CONFIG_INET')
 selected=[line for line in config.splitlines() if any(line.startswith(x+'=') or line.startswith(x+'_') or line.startswith('# '+x) for x in wanted)]
 record['config_files'].append({'path':str(p),'bytes':len(data),'sha256':hashlib.sha256(data).hexdigest(),'selected':selected})
record['virtio_modules']=[str(p.relative_to(out/'package-root')) for p in (out/'package-root').rglob('*virtio*') if p.is_file()]
record['end_utc']=time.strftime('%Y-%m-%dT%H:%M:%SZ',time.gmtime())
(out/'inspection.json').write_text(json.dumps(record,indent=2)+'\n');print(json.dumps(record,indent=2))
