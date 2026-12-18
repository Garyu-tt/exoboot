import hashlib,json,os,pathlib,subprocess,time
P=pathlib.Path('/srv/mirbi/memory/projects/p1-a6a743/guest-accept-private-loader-01')
D=pathlib.Path('/srv/mirbi/memory/projects/exoboot-visual-20261217-3eb8805d/exodus-build/host-deps')
A=pathlib.Path('/srv/mirbi/memory/projects/p1-a6a743/alpine-host-02')
CC=pathlib.Path('/srv/mirbi/memory/projects/exoboot-skrillex-b130-20261217-cab492/p0-tiny-linux-6.12.117/bin/cc')
def sha(p):return hashlib.sha256(pathlib.Path(p).read_bytes()).hexdigest()
assert not (P/'run.json').exists()
bb=P/'busybox'
bb.write_text('#!/bin/sh\nexec '+str(A/'lib/ld-musl-x86_64.so.1')+' '+str(A/'bin/busybox')+' "$@"\n');bb.chmod(0o700)
env=dict(os.environ,CC=str(CC),LD_LIBRARY_PATH=str(D/'usr/lib/x86_64-linux-gnu')+':'+str(D/'lib/x86_64-linux-gnu'))
record={'physical_operations':False,'start_unix':time.time(),'inputs':{str(p):sha(p) for p in (P/'guest-accept-once.sh',P/'test-guest-accept-once.py',bb,A/'lib/ld-musl-x86_64.so.1',A/'bin/busybox',CC)}}
record['environment']={k:env[k] for k in ('CC','LD_LIBRARY_PATH')}
command=['/usr/bin/python3',str(P/'test-guest-accept-once.py'),'--busybox',str(bb),'--out',str(P/'busybox-01')]
record['command']=command
started=time.monotonic()
r=subprocess.run(command,env=env,capture_output=True,timeout=100)
(P/'run.stdout').write_bytes(r.stdout);(P/'run.stderr').write_bytes(r.stderr)
record.update(exit=r.returncode,seconds=time.monotonic()-started,stdout_sha256=sha(P/'run.stdout'),stderr_sha256=sha(P/'run.stderr'),finish_unix=time.time())
(P/'run.json').write_text(json.dumps(record,indent=2)+'\n')
print(json.dumps(record))
