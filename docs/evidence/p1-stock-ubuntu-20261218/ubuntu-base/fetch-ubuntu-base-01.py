#!/usr/bin/env python3
import pathlib,urllib.request,hashlib,json,time,re,tarfile
out=pathlib.Path('/srv/mirbi/memory/projects/p1-a6a743/ubuntu-base-input-01');out.mkdir()
base='https://cdimage.ubuntu.com/ubuntu-base/releases/24.04/release/'
name='ubuntu-base-24.04.5-base-amd64.tar.gz'
record={'purpose':'Original matching Ubuntu24.04LTS userspace; no guest source edits or package installation','start_utc':time.strftime('%Y-%m-%dT%H:%M:%SZ',time.gmtime()),'downloads':[],'gpg_signature_verified':False}
def fetch(name,limit):
 with urllib.request.urlopen(base+name,timeout=45) as r:
  data=r.read(limit+1);assert len(data)<=limit
  meta={'url':base+name,'response_url':r.geturl(),'headers':dict(r.headers),'file':name,'bytes':len(data),'sha256':hashlib.sha256(data).hexdigest()}
 with (out/name).open('xb') as f:f.write(data)
 record['downloads'].append(meta)
 return data
sums=fetch('SHA256SUMS',65536).decode();fetch('SHA256SUMS.gpg',65536)
found=[line.split()[0] for line in sums.splitlines() if line.split()[-1].lstrip('*')==name];assert len(found)==1 and re.fullmatch('[0-9a-f]{64}',found[0])
data=fetch(name,64*1024*1024);assert hashlib.sha256(data).hexdigest()==found[0];record['official_sha256_matches']=True
with tarfile.open(out/name) as t:
 members=t.getmembers();record['members']=len(members);record['unpacked_regular_bytes']=sum(x.size for x in members if x.isfile());record['symlinks']=[{'name':x.name,'target':x.linkname} for x in members if x.issym() and x.name.count('/')<=2]
 for suffix in ['etc/os-release','usr/lib/os-release','var/lib/dpkg/status','etc/apt/sources.list','etc/apt/sources.list.d/ubuntu.sources']:
  matches=[x for x in members if x.name.lstrip('./')==suffix and x.isfile()]
  if matches:
   data=t.extractfile(matches[0]).read();(out/('inspect-'+suffix.replace('/','_'))).write_bytes(data)
record['end_utc']=time.strftime('%Y-%m-%dT%H:%M:%SZ',time.gmtime())
(out/'download.json').write_text(json.dumps(record,indent=2)+'\n');print(json.dumps(record,indent=2))
