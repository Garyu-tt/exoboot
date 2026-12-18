#!/usr/bin/env python3
"""Small synthetic archives only; no physical/archive transfer or guest execution."""
import hashlib, importlib.util, io, json, os, re, subprocess, tarfile, tempfile
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
SCRIPT=ROOT/'tools/p1/export_closed_s33.sh'
VERIFY=ROOT/'tools/p1/verify_closed_s33_archive.py'
spec=importlib.util.spec_from_file_location('verify_s33',VERIFY)
module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
sha=lambda b:hashlib.sha256(b).hexdigest()
results=[]
def passed(name):results.append({'case':name,'passed':True})
def archive(path,files,extra=None):
    with tarfile.open(path,'w:gz',format=tarfile.USTAR_FORMAT) as stream:
        for name,data in files.items():
            item=tarfile.TarInfo(name);item.size=len(data);stream.addfile(item,io.BytesIO(data))
        if extra:
            name,kind,data=extra;item=tarfile.TarInfo(name);item.type=kind
            if kind==tarfile.REGTYPE:item.size=len(data);stream.addfile(item,io.BytesIO(data))
            else:item.linkname=data;stream.addfile(item)

subprocess.run(['sh','-n',SCRIPT],check=True)
p=subprocess.run(['sh',SCRIPT,'plan'],check=True,capture_output=True,text=True)
assert 'no server/deletion' in p.stdout and module.END in p.stdout
passed('archive-plan-only')
actual_manifest=module.MANIFEST_SHA
assert 'MANIFEST_SHA='+actual_manifest in (ROOT/'tools/p1/launch_stock_compressed_s33.sh').read_text()
passed('real-native04-manifest-pin-binding')
# Only the synthetic record test substitutes its tiny fixture manifest digest;
# the production pin is independently bound to the real launcher above.
manifest=b'{"synthetic_fixture":true}\n';module.MANIFEST_SHA=sha(manifest)
source={
 'sample-33/raw-status':b'3\n','sample-33/end.utc':(module.END+'\n').encode(),
 'sample-33/host-boot-id':(module.BOOT+'\n').encode(),'sample-33/runner-pid':b'20200\n',
 'sample-33/runner-start.stat':('20200 (synthetic fixture) '+' '.join(['S']+['0']*18+['8209942']+['0']*3)+'\n').encode(),
 'sample-33/completion.json':json.dumps({'schema':'p1-s33-completion-v1','runner_raw_status':3,'kde_claimed':False,'guest_acceptance_claimed':False}).encode(),
 'sample-33/runtime-manifest.json':manifest,'sample-33/launcher.sh':b'# synthetic fixture\n',
 'sample-33/final-inputs.sha256':''.join(f'{v}  {k}\n' for k,v in module.INPUTS.items()).encode(),
 'sample-33/supervisor.stdout':b'S33_COMPLETE raw_status=3\n','cow/tmpfs/root.cow':b'cow-fixture\0'*8,
 'sample-33/runner.log':b'fixture only\n','sample-33/serial.log':b'fixture only\n',
}
source['sample-33/launcher.sha256']=(sha(source['sample-33/launcher.sh'])+'\n').encode()
for i in range(40-len(source)):source[f'sample-33/final-admission/fixture-{i}.txt']=b'fixture\n'
def sealed_files(source):
    files=dict(source)
    files['export-final-01/files.txt']=(''.join(name+'\n' for name in source)).encode()
    files['export-final-01/source.sha256']=''.join(f'{sha(data)}  {name}\n' for name,data in source.items()).encode()
    files['export-final-01/source.sizes']=''.join(f'{name} {len(data)}\n' for name,data in source.items()).encode()
    files['export-final-01/source.identity']=''.join(f'{name} 1:{i+1}:{len(data)}:8:1:1:1\n' for i,(name,data) in enumerate(source.items())).encode()
    return files
with tempfile.TemporaryDirectory(prefix='s33-archive-offline-') as temporary:
    root=Path(temporary)
    # Exercise the actual writer pipeline, including the exact status-file
    # spelling. Reader-only synthetic archives cannot catch writer typos.
    text=SCRIPT.read_text()
    pipeline=re.search(r'^\(\n    set -f\n.*?^\[ "\$gzip_status" = 0 \].*?$',text,re.M|re.S).group()
    for failure in ('none','tar','gzip'):
        case=root/('pipeline-'+failure);case.mkdir();export=case/'export-final-01';export.mkdir()
        files=sealed_files(source)
        for name,data in files.items():
            path=case/name;path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(data)
        busy=case/'busybox-fixture'
        busy.write_text('#!/bin/sh\nif [ "$1" = "$PIPE_FAIL" ]; then exit 23; fi\nexec "$@"\n');busy.chmod(0o700)
        shell='fail() { exit 2; }\nvalue() { "$B" cat "$1"; }\n'+pipeline
        p=subprocess.run(['sh','-c',shell],env=dict(os.environ,B=str(busy),D=str(case),E=str(export),PIPE_FAIL=failure),capture_output=True,timeout=5)
        assert p.returncode==(0 if failure=='none' else 2),(failure,p.stderr)
        assert (export/'tar.status').is_file() and not (export/'tar.status+').exists()
        tar_status=int((export/'tar.status').read_text());gzip_status=int((export/'gzip.status').read_text())
        if failure=='none':
            assert tar_status==gzip_status==0
            with tarfile.open(export/'s33-final-01.tar.gz.partial','r:gz') as stream:assert set(stream.getnames())==set(files)
        elif failure=='tar':assert tar_status==23 and gzip_status==0
        else:assert gzip_status==23
        passed('actual-writer-pipeline-'+failure)
    for name,kind in [('valid','valid'),('bad-status','status'),('bad-start','start'),('bad-input','input'),
        ('bad-source-hash','source'),('missing-source','missing'),('duplicate-member','duplicate'),
        ('symlink','symlink'),('hardlink','hardlink'),('traversal','traversal'),('absolute','absolute'),
        ('gzip-crc','crc'),('wrong-archive-size','size'),('wrong-archive-sha','sha'),('existing-output','exists')]:
        case=root/name;case.mkdir();payload=dict(source);extra=None
        if kind=='status':payload['sample-33/raw-status']=b'0\n'
        elif kind=='start':payload['sample-33/runner-start.stat']=payload['sample-33/runner-start.stat'].replace(b'8209942',b'8209943')
        elif kind=='input':payload['sample-33/final-inputs.sha256']=payload['sample-33/final-inputs.sha256'].replace(b'81d08',b'00d08')
        files=sealed_files(payload)
        if kind=='source':files['sample-33/runner.log']=b'changed after source seal\n'
        elif kind=='missing':del files['sample-33/runner.log']
        elif kind=='duplicate':extra=('sample-33/raw-status',tarfile.REGTYPE,b'3\n')
        elif kind=='symlink':extra=('sample-33/linked',tarfile.SYMTYPE,'/etc/passwd')
        elif kind=='hardlink':extra=('sample-33/linked',tarfile.LNKTYPE,'sample-33/raw-status')
        elif kind=='traversal':extra=('sample-33/../../outside',tarfile.REGTYPE,b'bad')
        elif kind=='absolute':extra=('/tmp/outside',tarfile.REGTYPE,b'bad')
        path=case/'archive.tgz';archive(path,files,extra)
        if kind=='crc':data=bytearray(path.read_bytes());data[-8]^=1;path.write_bytes(data)
        expected_size=path.stat().st_size+(1 if kind=='size' else 0)
        expected_sha='0'*64 if kind=='sha' else module.digest(path)
        out=case/'extracted'
        if kind=='exists':out.mkdir()
        before=module.identity(path);archive_hash=module.digest(path)
        rejected=False
        try:result=module.validate_s33(out,module.extract_verified(path,expected_size,expected_sha,out))
        except (ValueError,FileExistsError,KeyError,EOFError,OSError,tarfile.TarError):rejected=True
        assert rejected==(kind!='valid'),name
        assert module.identity(path)==before and module.digest(path)==archive_hash
        if kind=='valid':
            assert result['verified'] and result['regular_member_count']==44
            assert (out/'cow/tmpfs/root.cow').read_bytes()==source['cow/tmpfs/root.cow']
            assert result['cow_sha256']==sha(source['cow/tmpfs/root.cow'])
            assert not result['kde_claimed'] and not result['guest_acceptance_claimed']
        passed(name)
module.MANIFEST_SHA=actual_manifest
print(json.dumps({'schema':1,'passed':len(results),'results':results,'physical_execution':False,
    'source_archive_execution':False,'target_export_execution':False,
    'exporter_sha256':sha(SCRIPT.read_bytes()),'verifier_sha256':sha(VERIFY.read_bytes()),
    'test_sha256':sha(Path(__file__).read_bytes()),'scope':'Synthetic tiny archives and plan; physical export remains unexecuted.'},indent=2))
