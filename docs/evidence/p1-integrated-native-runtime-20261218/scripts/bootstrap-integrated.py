from pathlib import Path
import base64,gzip,hashlib,subprocess,json
b=Path('/mnt/c/Users/mIrbI/Documents/Exoboot-Skrillex-Continuation/cab492c50379/p0')
p=b/'p1-integrated-runtime-20261218-v1'
parts=[p/'chunks'/('%03d.b64'%i) for i in range(72)]+[p/('tail-%d.b64'%i) for i in range(4)]
s=''.join(''.join(f.read_text().split()) for f in parts)
data=base64.b64decode(s,validate=True)
assert len(data)==156439 and hashlib.sha256(data).hexdigest()=='aa3d04abf3b26101a3d24ab059a1060fd9cd45e567fb415fe82da99212011993'
bundle=p/'source.bundle'
with bundle.open('xb') as f:f.write(data)
def git(repo,*args):return subprocess.check_output(['git','-C',str(repo),*args],text=True).strip()
donor=b/'p1-gpu-runner-20261218-v3/source';old=git(donor,'rev-parse','HEAD');status=git(donor,'status','--porcelain')
assert old=='790ff4938571f2befafb3424059a5637decc2fb0' and not status
src=p/'source'
subprocess.run(['git','clone','--shared','--no-checkout',str(donor),str(src)],check=True)
subprocess.run(['git','-C',str(src),'fetch',str(bundle),'HEAD'],check=True)
subprocess.run(['git','-C',str(src),'checkout','--detach','d664a40d456fafca979ea6f6ea6b8cac2b570455'],check=True)
assert git(src,'rev-parse','HEAD^{tree}')=='bd9747e03e92d9575ef713c29204a0d85b8939ad'
assert not git(src,'status','--porcelain') and git(donor,'rev-parse','HEAD')==old and git(donor,'status','--porcelain')==status
print(json.dumps({'source':str(src),'commit':git(src,'rev-parse','HEAD'),'tree':git(src,'rev-parse','HEAD^{tree}'),'donor_unchanged':True}),flush=True)
s=gzip.decompress(base64.b64decode((b/'p1-integrated-deps-v2.b64').read_bytes()))
assert hashlib.sha256(s).hexdigest()=='25a17e5faacfa0e9088326882cc781cf635e45dc60f5f67897a021fc95f9c48f'
f=b/'p1_prepare_integrated_deps_a6a743_v2.py';f.open('xb').write(s)
with (b/'p1-integrated-deps-20261218-v2.log').open('xb') as log:r=subprocess.run(['python3',str(f)],stdout=log,stderr=subprocess.STDOUT)
print((b/'p1-integrated-deps-20261218-v2.log').read_text()[-7000:])
raise SystemExit(r.returncode)
