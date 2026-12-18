#!/usr/bin/env python3
"""Qualify sampled RIP attribution; never treat a candidate ELF base as captured maps."""
from pathlib import Path
import bisect,hashlib,json,os,re,struct,subprocess
A=Path('/srv/mirbi/memory/projects/p1-a6a743/network09-analysis-01')
ROOT=Path('/srv/mirbi/memory/projects/p1-a6a743/alpine-host-02')
KERNEL=Path('/srv/mirbi/memory/projects/p1-a6a743/kernel-01/build/vmlinux')
MAP=KERNEL.with_name('System.map')
D=Path('/srv/mirbi/memory/projects/exoboot-visual-20261217-3eb8805d/exodus-build/host-deps')
env={**os.environ,'LD_LIBRARY_PATH':str(D/'usr/lib/x86_64-linux-gnu')+':'+str(D/'lib/x86_64-linux-gnu')}
T=json.loads((A/'timeline.json').read_text());C=json.loads((A/'elf-candidates.json').read_text())
crypto=C['libraries'][1]['candidates_with_at_least_three_matches'][0]
assert crypto['base']=='0x7f3241116000' and crypto['match_count']==16
musl=next(x for x in C['libraries'][0]['candidates_with_at_least_three_matches'] if x['base']=='0x7f3241719000')
assert musl['match_count']==6
chosen=[('usr/lib/libcrypto.so.3',crypto),('lib/ld-musl-x86_64.so.1',musl)]
chosenpcs=set()
selections=[]
for path,candidate in chosen:
 wanted=set(x['pc'] for x in candidate['matches'])
 rows=next(x['candidates_with_at_least_three_matches'] for x in C['libraries'] if x['path']==path)
 covers=[x['base'] for x in rows if wanted<=set(m['pc'] for m in x['matches'])]
 assert covers==[candidate['base']]
 assert not (wanted & chosenpcs);chosenpcs|=wanted
 manifest=next(x for x in C['elf_manifest'] if x['path']==path)
 selections.append({'path':path,'base':candidate['base'],'matched_distinct_rips':len(wanted),
  'bases_covering_this_complete_selected_cluster':covers,
  'qualification':'Inferred, not captured guest maps. Every selected cluster RIP matches an executable instruction boundary in the original ELF at this single page-aligned base. Cluster-to-library assignment is an assumption.',
  'manifest':manifest})
allpcs={x['rip'].replace('0x0000','0x') for c in T['connections'] for x in c['observed_progress_until_first_payload'] if int(x['rip'],16)<0xffff800000000000}
assert chosenpcs==allpcs
# Confirm the selected load spans do not overlap.
spans=[]
for s in selections:
 base=int(s['base'],16);loads=s['manifest']['loads'];lo=min(x['va']//4096*4096 for x in loads);hi=max((x['va']+x['memsz']+4095)//4096*4096 for x in loads)
 spans.append((base+lo,base+hi))
assert spans[0][1]<=spans[1][0] or spans[1][1]<=spans[0][0]
kd=KERNEL.read_bytes()
assert hashlib.sha256(kd).hexdigest()=='3a845ec188afe6bf5a759a1a97b9609039552ec242bd41c355175db021dbaca7'
shoff=struct.unpack_from('<Q',kd,40)[0];shentsize,shnum=struct.unpack_from('<HH',kd,58)
sections=[struct.unpack_from('<II4QII2Q',kd,shoff+i*shentsize) for i in range(shnum)]
ksyms=[]
for sec in sections:
 if sec[1]!=2:continue
 strings=sections[sec[6]];table=kd[strings[4]:strings[4]+strings[5]]
 for at in range(sec[4],sec[4]+sec[5],sec[9]):
  name,info,other,index,va,size=struct.unpack_from('<IBBHQQ',kd,at)
  if info&15!=2 or not size:continue
  end=table.find(b'\0',name);ksyms.append({'name':table[name:end].decode(),'va':va,'size':size})
rows=[]
excerpt=[]
for c in T['connections']:
 for p in c['observed_progress_until_first_payload']:
  row=dict(p,connection=c['index'],since_connect_us=p['visibility_us']-c['connect_us'])
  pc=int(p['rip'],16)
  if pc>=0xffff800000000000:
   found=[dict(s,offset=pc-s['va']) for s in ksyms if s['va']<=pc<s['va']+s['size']]
   assert found
   row['attribution']={'kind':'direct_nokaslr_sized_vmlinux_symbol','path':'kernel-01/build/vmlinux','elf_va':hex(pc),'functions':found}
   target=KERNEL;va=pc
  else:
   selected=[(path,can,m) for path,can in chosen for m in can['matches'] if int(m['pc'],16)==pc]
   assert len(selected)==1
   path,can,m=selected[0];va=int(m['elf_va'],16);target=ROOT/path
   row['attribution']={'kind':'page_aligned_ELF_base_inference','path':path,'inferred_base':can['base'],'elf_va':m['elf_va'],
     'instruction_from_original_ELF':m['instruction'],'covering_dynamic_symbols':m['covering_dynamic_symbols'],
     'function_claim': [s['name'] for s in m['covering_dynamic_symbols']] or ['unknown: no nonzero-size exported function contains this address']}
  # Narrow original-ELF bytes and surrounding disassembly; these are not runtime memory bytes.
  cmd=[str(D/'usr/bin/objdump'),'-d','--start-address='+hex(va),'--stop-address='+hex(va+40),str(target)]
  raw=subprocess.run(cmd,env=env,stdout=subprocess.PIPE,stderr=subprocess.PIPE,check=True).stdout.decode()
  excerpt.append('CONNECTION %d RETIRED %d RIP %s ORIGINAL_ELF %s VA %s\n%s'%(c['index'],p['retired'],p['rip'],target,hex(va),raw))
  rows.append(row)
kernel_history=[]
for p in T['progress']:
 pc=int(p['rip'],16)
 if p['retired']<320000000 or pc<0xffff800000000000:continue
 found=[dict(s,offset=pc-s['va']) for s in ksyms if s['va']<=pc<s['va']+s['size']]
 kernel_history.append(dict(p,functions=found,time_qualification='historical prefix only: instruction time is earlier than or equal to visibility snapshot, not positioned relative to TCP1 connect' if p['visibility_kind']=='historical_snapshot' else 'file visibility timestamp, not exact instruction time'))
report={'schema':'p1-network09-progress-attribution-v1','selected_base_inferences':selections,
 'nonoverlapping_inferred_load_spans':[list(map(hex,x)) for x in spans],
 'kernel_sha256':hashlib.sha256(kd).hexdigest(),'system_map_sha256':hashlib.sha256(MAP.read_bytes()).hexdigest(),
 'timed_samples':rows,'all_late_kernel_samples':kernel_history,
 'conclusions':{
 'tcp1_timed_samples':'12 user-range points; inferred original libcrypto and musl operations, including exported EVP_DecodeUpdate and CRYPTO_zalloc. Earlier entropy/scheduler samples are only bounded by the later observer snapshot.',
 'tcp2_timed_samples':'11 user-range points and one exact kernel mas_wr_end_piv point. Inferred exported user functions include BN_copy, CRYPTO_clear_realloc twice, memchr, and BUF_MEM_grow_clean. Other sampled offsets fall in stripped internal text and are left unnamed.',
 'ca_loading':'Base64 decoding, allocation and memory-copy samples are compatible with certificate/material preparation before ClientHello, but no guest file-open trace or stack was captured. They do not prove CA-file parsing or its time share.',
 'entropy':'CRNG message predates TCP2 connect. No entropy-function point appears in the 12 observed TCP2 samples; sparse sampling does not exclude unsampled entropy work.',
 'boundaries':'Sampling is every approximately4M retired instructions, not uniform wall-time profiling. No percentage-of-time, call-stack, guest ASLR maps, runtime opcode bytes, or certificate error cause is claimed.'}}
(A/'progress-mapping.json').write_text(json.dumps(report,indent=2)+'\n')
(A/'sampled-original-elf-disassembly.txt').write_text('\n'.join(excerpt))
print(json.dumps({'selected':selections,'timed_samples':rows,'kernel_history':kernel_history,'conclusions':report['conclusions']},indent=2))
