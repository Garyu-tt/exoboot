#!/usr/bin/env python3
"""R03 wrapper around the existing reviewed build recipes, on mirbi-linux only.

It verifies the immutable R03 snapshot and approval before any compiler command,
copies it to a new per-attempt source directory, and never executes a Windows EXE.
"""
from pathlib import Path
import argparse
import datetime
import hashlib
import json
import os
import platform
import shutil
import signal
import subprocess
import time
import urllib.parse

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--attempt', choices=('attempt01','attempt02'), required=True)
parser.add_argument('--manifest-sha256', required=True)
args=parser.parse_args()
base=Path(__file__).resolve().parent
deps=Path('/srv/mirbi/memory/projects/exoboot-companion-20261217-3eb8805d/deps')
allowed=Path('/srv/mirbi/memory/projects/exoboot-visual-20261217-3eb8805d')
assert platform.node()=='mirbi-linux'
assert base.parent==allowed and base.name in ('connect-r03','companion-r03')
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
manifest_path=base/'input-manifest.json'
assert sha(manifest_path)==args.manifest_sha256,'input manifest mismatch'
manifest=json.loads(manifest_path.read_text())
assert base.name==manifest['project']+'-r03'
for name,expected in manifest['source_inputs'].items():
    p=base/name
    assert p.resolve().is_relative_to(base) and p.is_file() and not p.is_symlink(),name
    assert p.stat().st_size==expected['bytes'] and sha(p)==expected['sha256'],name
assert sha(base/manifest['gate_path'])==manifest['gate_sha256']
assert sha(base/manifest['freeze_path'])==manifest['freeze_sha256']
assert sha(base/manifest['approval_receipt_path'])==manifest['approval_receipt_sha256']
gate=json.loads((base/manifest['gate_path']).read_text())
assert gate['approval_receipt_sha256']==manifest['approval_receipt_sha256']
assert gate['independent_review_sha256']==manifest['independent_review_sha256']
for review in gate['reviews']:
    assert sha(base/'source'/review['path'])==review['sha256'],review['path']

pinrecord=[]
for name,pin in json.loads((base/'DEPENDENCIES.lock.json').read_text()).items():
    if pin.get('vendored'):continue
    archive=deps/Path(urllib.parse.urlsplit(pin['url']).path).name
    assert sha(archive)==pin['sha256'],'SDK archive changed: '+name
    assert (deps/pin['directory']).is_dir(),name
    pinrecord.append({'dependency':name,'archive':str(archive),'bytes':archive.stat().st_size,'sha256':pin['sha256']})

logs=base/'r03-logs';logs.mkdir(exist_ok=True)
source=base/('source-'+args.attempt)
shutil.copytree(base/'source',source)
record={'status':'RUNNING','server':platform.node(),'platform':platform.platform(),
        'started_utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),
        'project':manifest['project'],'attempt':args.attempt,'manifest_sha256':args.manifest_sha256,
        'gate_sha256':manifest['gate_sha256'],'freeze_sha256':manifest['freeze_sha256'],
        'approval_receipt_sha256':manifest['approval_receipt_sha256'],'runner_sha256':sha(Path(__file__)),
        'source':str(source),'dependency_archives':pinrecord,'commands':[],'artifacts':[],
        'windows_executed':False,'device_operations':False}
result_path=logs/(args.attempt+'-result.json')
assert not result_path.exists()

def save():
    result_path.write_text(json.dumps(record,indent=2)+'\n')

def run(label,command,env=None,timeout=240):
    command=list(map(str,command));log=logs/(args.attempt+'-'+label+'.log')
    started=time.monotonic()
    with log.open('xb') as output:
        process=subprocess.Popen(command,cwd=base,env=env,stdout=output,stderr=subprocess.STDOUT,start_new_session=True)
        try:code=process.wait(timeout=timeout)
        except subprocess.TimeoutExpired:
            os.killpg(process.pid,signal.SIGTERM)
            try:process.wait(timeout=10)
            except subprocess.TimeoutExpired:os.killpg(process.pid,signal.SIGKILL);process.wait()
            code=124
    record['commands'].append({'stage':label,'argv':command,'exit_code':code,
                              'elapsed_seconds':time.monotonic()-started,'log':str(log),'log_sha256':sha(log)})
    save()
    if code:raise RuntimeError(label+' failed; inspect '+str(log))

try:
    save()
    if manifest['project']=='connect':
        run('existing-runner',['python3',base/'reproduce_server_build_r02.py','--base',base,'--deps',deps,
            '--gate-sha256',manifest['gate_sha256'],'--attempt',args.attempt,'--source-subdir',source.name])
        old_result=json.loads((base/'logs'/(args.attempt+'-result.json')).read_text())
        assert old_result['status']=='PASS_BUILD_ONLY'
        outputs=[Path(a['path']) for a in old_result['artifacts']]
    else:
        project=source/'tools/exoboot/companion'
        env=dict(os.environ,EXO_DEPS=str(deps))
        run('existing-build-script',['sh',project/'scripts/build_server.sh'],env=env)
        outputs=sorted((project/'build-windows-x64').glob('*.exe'))
        assert len(outputs)==8
    for path in outputs:
        data=path.read_bytes();assert data[:2]==b'MZ'
        offset=int.from_bytes(data[60:64],'little')
        assert data[offset:offset+4]==b'PE\0\0' and int.from_bytes(data[offset+4:offset+6],'little')==0x8664
        assert int.from_bytes(data[offset+24:offset+26],'little')==0x20b
        record['artifacts'].append({'path':str(path),'bytes':len(data),'sha256':sha(path),'format':'PE32+ x86_64'})
    record['status']='PASS_BUILD_ONLY'
except Exception as error:
    record.update(status='FAILED',error=str(error))
finally:
    record['finished_utc']=datetime.datetime.now(datetime.timezone.utc).isoformat();save()
print(json.dumps(record,indent=2))
raise SystemExit(0 if record['status']=='PASS_BUILD_ONLY' else 1)
