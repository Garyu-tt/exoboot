#!/usr/bin/env python3
"""Frozen continuation build driver; laptop WSL only, no target writes."""
from pathlib import Path
import subprocess,hashlib,json,sys
B=Path('/mnt/c/Users/mIrbI/Documents/Exoboot-Skrillex-Continuation/cab492c50379/p0/p1-runtime-probe-bbd0941-02')
COMMIT='07c39e229ec316a8c021db58007a227c9a9bd770'
TREE='c7458150e32ff8eb13bd6b9efa51e1c64331ceb2'
EXO='a8a5b1a062602f53cc737536019823ff12644fb4'
S=B/'source'
def run(name,args):
 with (B/(name+'.log')).open('wb') as f:r=subprocess.run([str(x) for x in args],stdout=f,stderr=subprocess.STDOUT)
 (B/'status.json').write_text(json.dumps({'phase':name,'rc':r.returncode})+'\n')
 if r.returncode:raise SystemExit(r.returncode)
def git(*args):return subprocess.check_output(['git','-c','safe.directory='+str(S),'-C',str(S),*args],text=True).strip()
run('clone',['git','clone','--depth=1','--single-branch','--branch','p1/continuation-20261218-proshka','https://github.com/Garyu-tt/skrillex.git',S])
assert git('rev-parse','HEAD')==COMMIT and git('rev-parse','HEAD^{tree}')==TREE
bundle=B/'source.bundle'
run('bundle',['git','-c','safe.directory='+str(S),'-C',S,'bundle','create',bundle,'HEAD'])
builder=B/'build_runtime.py'
run('builder-download',['curl','--fail','--location','--max-time','60','-o',builder,'https://raw.githubusercontent.com/Garyu-tt/exoboot/'+EXO+'/tools/p1/build_integrated_native_runtime_v2.py'])
assert hashlib.sha256(builder.read_bytes()).hexdigest()=='5265b092f439898b22b36867894d9d4ad0715449955ac0bd42efdfc477d9f089'
run('runtime-build',['python3',builder,'--source',S,'--commit',COMMIT,'--tree',TREE,'--source-bundle',bundle,'--source-bundle-sha256',hashlib.sha256(bundle.read_bytes()).hexdigest(),'--output-dir',B/'build-01','--package','--cpu-profile','experimental-amd64-v1'])
print((B/'build-01/bundle-receipt.json').read_text())
