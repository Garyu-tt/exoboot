#!/usr/bin/env python3
"""Read-only candidate ELF attribution for observed RIP samples."""
from collections import defaultdict
from pathlib import Path
import hashlib,json,os,re,struct,subprocess
D=Path('/srv/mirbi/memory/projects/exoboot-visual-20261217-3eb8805d/exodus-build/host-deps')
ROOT=Path('/srv/mirbi/memory/projects/p1-a6a743/alpine-host-02')
OUT=Path('/srv/mirbi/memory/projects/p1-a6a743/network09-analysis-01')
env={**os.environ,'LD_LIBRARY_PATH':str(D/'usr/lib/x86_64-linux-gnu')+':'+str(D/'lib/x86_64-linux-gnu')}
timeline=json.loads((OUT/'timeline.json').read_text())
samples=[]
for c in timeline['connections']:
 for p in c['observed_progress_until_first_payload']:
  samples.append({**p,'connection':c['index'],'since_connect_us':p['visibility_us']-c['connect_us']})
pcs=sorted(set(int(p['rip'],16) for p in samples if int(p['rip'],16)<0xffff800000000000))
manifest=[]
library_candidates=[]
for relative in ['lib/ld-musl-x86_64.so.1','usr/lib/libcrypto.so.3','usr/lib/libssl.so.3','usr/lib/libapk.so.3.0.0','usr/lib/libz.so.1.4','sbin/apk']:
 p=ROOT/relative;data=p.read_bytes();name=p.name
 assert data[:6]==b'\x7fELF\x02\x01'
 phoff=struct.unpack_from('<Q',data,32)[0];phentsize,phnum=struct.unpack_from('<HH',data,54)
 loads=[]
 for n in range(phnum):
  t,flags,off,va,pa,fs,ms,al=struct.unpack_from('<II6Q',data,phoff+n*phentsize)
  if t==1:loads.append({'flags':flags,'offset':off,'va':va,'filesz':fs,'memsz':ms,'align':al})
 out=OUT/(name+'.objdump.txt')
 with out.open('wb') as stream:
  proc=subprocess.run([str(D/'usr/bin/objdump'),'-d','--no-show-raw-insn',str(p)],env=env,stdout=stream,stderr=subprocess.PIPE)
 assert proc.returncode==0,proc.stderr
 instructions={}
 for line in out.read_text().splitlines():
  m=re.match(r'^\s*([0-9a-f]+):\s+(.*)$',line)
  if m:instructions[int(m.group(1),16)]=m.group(2)
 symsout=subprocess.run([str(D/'usr/bin/objdump'),'-T',str(p)],env=env,stdout=subprocess.PIPE,stderr=subprocess.PIPE,check=True).stdout
 (OUT/(name+'.dynsym.txt')).write_bytes(symsout)
 syms=[]
 for line in symsout.decode().splitlines():
  parts=line.split()
  if len(parts)>=6 and re.fullmatch('[0-9a-f]+',parts[0]) and '.text' in parts:
   idx=parts.index('.text');value=int(parts[0],16);size=int(parts[idx+1],16)
   if size:syms.append({'va':value,'size':size,'name':parts[-1]})
 bylow=defaultdict(list)
 for va in instructions:
  if any(x['flags']&1 and x['va']<=va<x['va']+x['filesz'] for x in loads):bylow[va&4095].append(va)
 bases=set(pc-va for pc in pcs for va in bylow[pc&4095] if pc>=va)
 candidates=[]
 for base in bases:
  matches=[]
  for pc in pcs:
   va=pc-base
   if va not in instructions:continue
   if not any(x['flags']&1 and x['va']<=va<x['va']+x['filesz'] for x in loads):continue
   names=[s for s in syms if s['va']<=va<s['va']+s['size']]
   matches.append({'pc':hex(pc),'elf_va':hex(va),'instruction':instructions[va],
     'covering_dynamic_symbols':[dict(s,offset=va-s['va']) for s in names]})
  if len(matches)>=3:candidates.append({'base':hex(base),'matches':matches,'match_count':len(matches)})
 candidates.sort(key=lambda x:(-x['match_count'],x['base']))
 library_candidates.append({'path':relative,'all_candidate_count':len(bases),
   'candidates_with_at_least_three_matches':candidates})
 manifest.append({'path':relative,'bytes':len(data),'sha256':hashlib.sha256(data).hexdigest(),'loads':loads,
   'decoded_instruction_count':len(instructions),'nonzero_size_dynamic_text_symbols':len(syms),
   'objdump_sha256':hashlib.sha256(out.read_bytes()).hexdigest(),'dynsym_sha256':hashlib.sha256(symsout).hexdigest()})
report={'schema':'p1-rip-elf-candidates-v1','method':'Enumerate all page-aligned bases induced by every sampled user RIP and every executable objdump instruction start with the same low 12 bits. A match is a possible instruction boundary in an executable PT_LOAD, not proof of runtime bytes or library mapping. Rank candidate bases by number of distinct sampled RIPs matched; do not select nearest unrelated dynamic symbols.','samples':samples,'elf_manifest':manifest,'libraries':library_candidates}
(OUT/'elf-candidates.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({'elf_manifest':manifest,'top_candidates':[{'path':x['path'],'candidate_count':x['all_candidate_count'],'best':x['candidates_with_at_least_three_matches'][:3]} for x in library_candidates]},indent=2))
