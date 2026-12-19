#!/usr/bin/env python3
"""Bounded read-only tails from the existing USB link, preserving each snapshot."""
import argparse,datetime,hashlib,json,re,urllib.request
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--output-root',type=Path,required=True)
p.add_argument('--port',type=int,default=26366);a=p.parse_args()
if not 1024 <= a.port <= 65535:p.error('--port must be an unprivileged TCP port')
now=datetime.datetime.now(datetime.timezone.utc);out=a.output_root/now.strftime('%Y%m%dT%H%M%S.%fZ');out.mkdir(parents=True,exist_ok=False)
opener=urllib.request.build_opener(urllib.request.ProxyHandler({}));meta={};texts={}
for name,limit in [('runner.log',65536),('serial.log',16384),('memory-samples.tsv',4096),('start.utc',256),('admission.json',4096)]:
 url='http://172.31.0.2:'+str(a.port)+'/'+name
 with opener.open(urllib.request.Request(url,method='HEAD'),timeout=10) as h:length=int(h.headers['Content-Length'])
 if not 0 < length <= 67108864:raise ValueError('unexpected source length '+name)
 req=urllib.request.Request(url,headers={'Range':'bytes='+str(max(0,length-limit))+'-'+str(length-1)})
 with opener.open(req,timeout=10) as r:
  content_range=r.headers.get('Content-Range');data=r.read(limit+1)
  if len(data)>limit or (r.status!=206 and int(r.headers.get('Content-Length',limit+1))>limit):raise ValueError('unbounded response '+name)
  if r.status not in (200,206):raise ValueError('HTTP status')
 (out/name).write_bytes(data);texts[name]=data.decode(errors='replace');meta[name]={'bytes':len(data),'sha256':hashlib.sha256(data).hexdigest(),'content_range':content_range,'tail_only':True}
lines=texts['runner.log'].splitlines();stats=[x for x in lines if x.startswith('runtime-stats ')];progress=[x for x in lines if x.startswith('progress ')];frames=[x for x in lines if x.startswith('native-presenter ')];stop=[x for x in lines if x.startswith(('stop=','guest-code-fingerprint '))]
result={'observed_utc':now.isoformat(),'snapshot_dir':str(out),'start':texts['start.utc'].strip(),'stats':stats[-1:] or progress[-1:],'frames':frames[-2:],'stop':stop[-2:],'serial_tail':texts['serial.log'].splitlines()[-4:],'memory_tail':texts['memory-samples.tsv'].splitlines()[-1:],'files':meta}
(out/'snapshot.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps({k:v for k,v in result.items() if k!='files'}))
