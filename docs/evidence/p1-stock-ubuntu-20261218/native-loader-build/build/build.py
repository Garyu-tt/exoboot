#!/usr/bin/env python3
import base64,datetime,hashlib,json,os,pathlib,subprocess,time
B=pathlib.Path('/srv/mirbi/memory/projects/exoboot-skrillex-b130-20261217-cab492')
P=B/'p1-kernel-elf64-a6a743'
D=pathlib.Path('/srv/mirbi/memory/projects/exoboot-visual-20261217-3eb8805d/exodus-build/host-deps')
H=pathlib.Path('/srv/mirbi/memory/projects/p1-a6a743/native-zstd-headers-01')
source=P/'source'
receipt={'start_utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'source_commit':'02e03f7998de8d60f30e91362af512149d11aa5f','steps':[],'physical_execution':False}
def step(args,cwd=None,env=None):
 n=len(receipt['steps']);start=time.monotonic();run=subprocess.run(args,cwd=cwd,env=env,capture_output=True,timeout=240)
 (P/f'step-{n:02d}.stdout').write_bytes(run.stdout);(P/f'step-{n:02d}.stderr').write_bytes(run.stderr)
 receipt['steps'].append({'command':args,'cwd':str(cwd) if cwd else None,'exit_code':run.returncode,'seconds':time.monotonic()-start})
 (P/'build.json').write_text(json.dumps(receipt,indent=2)+'\n')
 if run.returncode:raise RuntimeError('step failed '+str(n))
 return run.stdout.decode()
try:
 bundle=base64.b64decode((P/'source.bundle.b64').read_text(),validate=True)
 assert hashlib.sha256(bundle).hexdigest()=='7a99167903cfbbab30fd596d3f96304caed7d3104d61158e6bde2f1ec6dfbf12'
 with (P/'source.bundle').open('xb') as f:f.write(bundle)
 step(['git','clone','--no-local','--no-checkout',str(B/'p1-net-xorps-a6a743/source'),str(source)])
 step(['git','fetch',str(P/'source.bundle'),'HEAD'],source)
 step(['git','checkout','--detach',receipt['source_commit']],source)
 receipt['source_tree']=step(['git','rev-parse','HEAD^{tree}'],source).strip()
 assert receipt['source_tree']=='9fefbcd032ad1cabdce2a7f17d2cee9ff1999bf4'
 assert not step(['git','status','--porcelain'],source).strip()
 library=pathlib.Path('/usr/lib/x86_64-linux-gnu/libzstd.so.1.5.7')
 assert hashlib.sha256(library.read_bytes()).hexdigest()=='2b6086dc619ad12d716a5a6a6cec162b7ff9a71bd772b1d07b51751c503afefd'
 assert hashlib.sha256((H/'zstd.h').read_bytes()).hexdigest()=='9b4bc8245565c98ccfc61c07749928b57e7c0f6fddb0530c4f6aa1971893d88b'
 assert hashlib.sha256((H/'zstd_errors.h').read_bytes()).hexdigest()=='66a8c3f71d12ea6e797e4f622f31f3f8f81c41b36f48cad4f5de7d8bfb6aac0a'
 env=dict(os.environ,LD_LIBRARY_PATH=str(D/'usr/lib/x86_64-linux-gnu')+':'+str(D/'lib/x86_64-linux-gnu'))
 args=[str(B/'p0-tiny-linux-6.12.117/tools/usr/bin/make'),'-j2','CC='+str(B/'p0-tiny-linux-6.12.117/bin/cc'),'ZSTD_CFLAGS=-I'+str(H),'ZSTD_LIBS='+str(library),'check-kernel-zstd']
 receipt['build_environment']={'LD_LIBRARY_PATH':env['LD_LIBRARY_PATH']}
 step(args,source,env)
 step(['python3','-B','tests/linux_replay_cli.py','build/ld16-reference'],source,env)
 receipt['artifacts']=[]
 for name in ['build/ld16-reference-kernel-zstd','build/ld16-reference','build/linux-kernel-elf']:
  p=source/name;receipt['artifacts'].append({'path':str(p),'bytes':p.stat().st_size,'sha256':hashlib.sha256(p.read_bytes()).hexdigest()})
 assert not step(['git','status','--porcelain'],source).strip()
 receipt['status']='BUILD_AND_CONTRACT_TESTS_PASS'
except Exception as exc:
 receipt['status']='FAILED';receipt['error']=repr(exc)
finally:
 receipt['end_utc']=datetime.datetime.now(datetime.timezone.utc).isoformat()
 (P/'build.json').write_text(json.dumps(receipt,indent=2)+'\n');print(json.dumps(receipt),flush=True)
