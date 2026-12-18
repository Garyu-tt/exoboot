import pathlib,json,hashlib,subprocess,gzip,base64,time
p=pathlib.Path(__file__).resolve().parent
d=p.parent/'p1-integrated-runtime-proshka-20261218-v3/build-v1'
sha=lambda b:hashlib.sha256(b).hexdigest()
raw=(d/'runtime/MANIFEST.json').read_bytes()
assert sha(raw)=='e57614660f7a26f4e74c00a8002a6e10abd5d6c2bac56724497bdf401a48d6cb'
m=json.loads(raw)
old=d/'native-source';new=p/'source/tools/p1';new.mkdir(parents=True)
seals={}
for f in m['exoboot_source']['files']:
 data=(old/f['path']).read_bytes();assert sha(data)==f['sha256']
 (new/f['path']).write_bytes(data);seals[f['path']]=f['sha256']
patch=gzip.decompress(base64.b64decode((p/'production.patch.gz.b64').read_bytes()))
assert sha(patch)=='b80044176c16dc25d5936f823df2d33046de7f14db1d7c2d864e6ccb42217435'
(p/'production.patch').write_bytes(patch)
subprocess.run(['git','apply','--check',str(p/'production.patch')],cwd=p/'source',check=True)
subprocess.run(['git','apply',str(p/'production.patch')],cwd=p/'source',check=True)
assert sha((new/'native-virgl-presenter.c').read_bytes())=='522cfdcf70b4490c26b2389653ad9d3b9501d5cec09a2dcdf1d0967fbf035398'
commands=json.loads((d/'commands.json').read_bytes())
(p/'objects').mkdir()
records=[]
for name in ['compile-native-virgl-presenter','compile-replay-native-output']:
 oldcmd=next(c for c in commands if c['name']==name)
 argv=[a.replace(str(old),str(new)).replace(str(d/'objects'),str(p/'objects')) for a in oldcmd['argv']]
 start=time.monotonic();r=subprocess.run(argv,cwd=oldcmd['cwd'],capture_output=True,timeout=30)
 records.append(dict(name=name,argv=argv,exit_code=r.returncode,elapsed_seconds=time.monotonic()-start,stdout=r.stdout.decode(),stderr=r.stderr.decode(),stdout_sha256=sha(r.stdout),stderr_sha256=sha(r.stderr)))
 assert r.returncode==0
for name,digest in seals.items():assert sha((old/name).read_bytes())==digest
result=dict(schema='p1-native-presenter-counters-aarch64-compile-v1',physical_execution=False,scope='Two fresh AArch64 production objects only; no runtime relink or GPU execution',prior_manifest_sha256=sha(raw),prior_source_unchanged=True,source_sha256=sha((new/'native-virgl-presenter.c').read_bytes()),header_sha256=sha((new/'native-virgl-presenter.h').read_bytes()),records=records,objects={f.name:dict(bytes=f.stat().st_size,sha256=sha(f.read_bytes())) for f in (p/'objects').iterdir()})
(p/'qualification.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps(dict(commands=len(records),exit_code=0,bytes=(p/'qualification.json').stat().st_size,sha256=sha((p/'qualification.json').read_bytes()))))

