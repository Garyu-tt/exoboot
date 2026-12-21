#!/usr/bin/env python3
"""Small synthetic archives only; no physical/archive transfer or guest execution."""
import argparse, hashlib, importlib.util, io, json, os, re, subprocess, tarfile, tempfile
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--exporter',type=Path,default=ROOT/'tools/p1/export_closed_s34.sh')
parser.add_argument('--verifier',type=Path,default=ROOT/'tools/p1/verify_closed_s34_archive.py')
args=parser.parse_args()
SCRIPT=args.exporter; VERIFY=args.verifier
END='2026-12-19T03:36:13Z'  # Synthetic closure, not an observed device result.
spec=importlib.util.spec_from_file_location('verify_s34',VERIFY)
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
assert 'No server/deletion' in p.stdout and 'supply archive RAW END_UTC' in p.stdout
passed('archive-plan-only')
actual_manifest=module.MANIFEST_SHA
assert module.LAUNCHER_SHA==sha((ROOT/'tools/p1/launch_stock_compressed_s34.sh').read_bytes())
assert all(value in (ROOT/'tools/p1/launch_stock_compressed_s34.sh').read_text() for value in module.INPUTS.values())
passed('real-launcher-and-five-input-pins')
assert 'MANIFEST_SHA='+actual_manifest in (ROOT/'tools/p1/launch_stock_compressed_s34.sh').read_text()
passed('real-native06-manifest-pin-binding')
# Only the synthetic record test substitutes its tiny fixture manifest digest;
# the production pin is independently bound to the real launcher above.
manifest=b'{"synthetic_fixture":true}\n';module.MANIFEST_SHA=sha(manifest)
source={
 'sample-34/raw-status':b'3\n','sample-34/end.utc':(END+'\n').encode(),
 'sample-34/start.utc':(module.START+'\n').encode(),'sample-34/host-boot-id':(module.BOOT+'\n').encode(),'sample-34/runner-pid':b'31202\n',
 'sample-34/runner-start.stat':('31202 (synthetic fixture) '+' '.join(['S']+['0']*18+['8978916']+['0']*3)+'\n').encode(),
 'sample-34/completion.json':json.dumps({'schema':'p1-s34-completion-v1','runner_raw_status':3,'kde_claimed':False,'guest_acceptance_claimed':False}).encode(),
 'sample-34/runtime-manifest.json':manifest,'sample-34/launcher.sh':(ROOT/'tools/p1/launch_stock_compressed_s34.sh').read_bytes(),
 'sample-34/final-inputs.sha256':''.join(f'{v}  {k}\n' for k,v in module.INPUTS.items()).encode(),
 'sample-34/supervisor.stdout':b'S34_COMPLETE raw_status=3\n','cow/tmpfs/root.cow':b'cow-fixture\0'*8,
 'sample-34/runner.log':b'fixture only\n','sample-34/serial.log':b'fixture only\n',
}
source['sample-34/launcher.sha256']=(sha(source['sample-34/launcher.sh'])+'\n').encode()
for i in range(40-len(source)):source[f'sample-34/final-admission/fixture-{i}.txt']=b'fixture\n'
def sealed_files(source):
    files=dict(source)
    files['export-final-01/files.txt']=(''.join(name+'\n' for name in source)).encode()
    files['export-final-01/source.sha256']=''.join(f'{sha(data)}  {name}\n' for name,data in source.items()).encode()
    files['export-final-01/source.sizes']=''.join(f'{name} {len(data)}\n' for name,data in source.items()).encode()
    files['export-final-01/source.identity']=''.join(f'{name} 1:{i+1}:{len(data)}:1:1:1\n' for i,(name,data) in enumerate(source.items())).encode()
    files['export-final-01/source.allocation']=''.join(f'{name} {(len(data)+511)//512}\n' for name,data in source.items()).encode()
    return files
with tempfile.TemporaryDirectory(prefix='s34-archive-offline-') as temporary:
    root=Path(temporary)
    # Only the admission function is transplanted. /proc is an isolated fixture,
    # and id/uname/boot reads use a fixture adapter, never target equipment.
    text=SCRIPT.read_text()
    closed=re.search(r'^closed\(\) \{\n.*?^\}',text,re.M|re.S).group()
    assert closed.count('"/proc/$pid"')==1
    closed=closed.replace('"/proc/$pid"','"$PROC/$pid"')
    helpers='\n'.join(re.search(r'^'+name+r'\(\).*$',text,re.M).group()
        for name in ('regular','value'))
    owners={'runner-pid':'31202','supervisor-pid':'30715',
            'memory-observer.pid':'31203','launcher-pid':'30714'}
    for label in ('valid','wrong-stat-pid','linked-stat','wrong-starttime','wrong-raw',
                  'wrong-end','missing-completion','wrong-completion',*owners):
        case=root/('closure-'+label);case.mkdir()
        sample=case/'sample-34';sample.mkdir();proc=case/'proc';proc.mkdir()
        values=owners|{'host-boot-id':module.BOOT,'start.utc':module.START,
            'raw-status':'3','end.utc':END,'completion.json':'{}',
            'runner-start.stat':('31202 (fixture process) '+
                ' '.join(['S']+['0']*18+['8978916']+['0']*3)),
            'supervisor.stdout':'S34_COMPLETE raw_status=3'}
        if label=='wrong-stat-pid':values['runner-start.stat']=values['runner-start.stat'].replace('31202','31299',1)
        if label=='wrong-starttime':values['runner-start.stat']=values['runner-start.stat'].replace('8978916','8978917')
        if label=='wrong-raw':values['raw-status']='124'
        if label=='wrong-end':values['end.utc']='2026-12-19T03:36:14Z'
        if label=='missing-completion':del values['completion.json']
        if label=='wrong-completion':values['supervisor.stdout']='S34_COMPLETE raw_status=124'
        for name,value in values.items():(sample/name).write_text(value+'\n')
        if label=='linked-stat':
            (sample/'runner-start.stat').rename(case/'other.stat')
            (sample/'runner-start.stat').symlink_to(case/'other.stat')
        if label in owners:(proc/owners[label]).mkdir()
        busy=case/'busybox-fixture'
        busy.write_text('#!/bin/sh\n'
            'if [ "$1" = id ]; then printf "0\\n"; '
            'elif [ "$1" = uname ]; then printf "aarch64\\n"; '
            'elif [ "$1" = cat ] && [ "$2" = /proc/sys/kernel/random/boot_id ]; '
            'then printf "%s\\n" "$BOOT"; '
            'elif [ "$1" = stat ] && [ "$3" = "%u:%h" ]; '
            'then printf "0:"; stat -c %h "$4"; else exec "$@"; fi\n')
        busy.chmod(0o700)
        p=subprocess.run(['sh','-c',helpers+'\n'+closed+'\nclosed'],
            env=dict(os.environ,B=str(busy),S=str(sample),PROC=str(proc),
                     BOOT=module.BOOT,RAW='3',END=END),capture_output=True,timeout=5)
        results.append({'case':'closure-'+label,'passed':p.returncode==(0 if label=='valid' else 1),
                        'rejected':p.returncode!=0})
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
            with tarfile.open(export/'s34-final-01.tar.gz.partial','r:gz') as stream:assert set(stream.getnames())==set(files)
        elif failure=='tar':assert tar_status==23 and gzip_status==0
        else:assert gzip_status==23
        passed('actual-writer-pipeline-'+failure)
    for name,kind in [('valid','valid'),('bad-status','status'),('bad-start','start'),('bad-input','input'),
        ('bad-source-hash','source'),('empty-identities','empty-id'),('wrong-identity-size','size-id'),('linked-identity','link-id'),('empty-allocations','empty-alloc'),('malformed-allocation','bad-alloc'),('missing-source','missing'),('duplicate-member','duplicate'),
        ('symlink','symlink'),('hardlink','hardlink'),('traversal','traversal'),('absolute','absolute'),
        ('gzip-crc','crc'),('wrong-archive-size','size'),('wrong-archive-sha','sha'),('existing-output','exists')]:
        case=root/name;case.mkdir();payload=dict(source);extra=None
        if kind=='status':payload['sample-34/raw-status']=b'0\n'
        elif kind=='start':payload['sample-34/runner-start.stat']=payload['sample-34/runner-start.stat'].replace(b'8978916',b'8978917')
        elif kind=='input':payload['sample-34/final-inputs.sha256']=payload['sample-34/final-inputs.sha256'].replace(b'4c653',b'00653')
        files=sealed_files(payload)
        if kind=='empty-id':files['export-final-01/source.identity']=b''
        elif kind=='size-id':files['export-final-01/source.identity']=files['export-final-01/source.identity'].replace(b'sample-34/raw-status 1:1:2:',b'sample-34/raw-status 1:1:3:')
        elif kind=='link-id':files['export-final-01/source.identity']=files['export-final-01/source.identity'].replace(b':1:1:1\n',b':1:1:2\n',1)
        elif kind=='empty-alloc':files['export-final-01/source.allocation']=b''
        elif kind=='bad-alloc':files['export-final-01/source.allocation']=files['export-final-01/source.allocation'].replace(b' 1\n',b' -1\n',1)
        elif kind=='source':files['sample-34/runner.log']=b'changed after source seal\n'
        elif kind=='missing':del files['sample-34/runner.log']
        elif kind=='duplicate':extra=('sample-34/raw-status',tarfile.REGTYPE,b'3\n')
        elif kind=='symlink':extra=('sample-34/linked',tarfile.SYMTYPE,'/etc/passwd')
        elif kind=='hardlink':extra=('sample-34/linked',tarfile.LNKTYPE,'sample-34/raw-status')
        elif kind=='traversal':extra=('sample-34/../../outside',tarfile.REGTYPE,b'bad')
        elif kind=='absolute':extra=('/tmp/outside',tarfile.REGTYPE,b'bad')
        path=case/'archive.tgz';archive(path,files,extra)
        if kind=='crc':data=bytearray(path.read_bytes());data[-8]^=1;path.write_bytes(data)
        expected_size=path.stat().st_size+(1 if kind=='size' else 0)
        expected_sha='0'*64 if kind=='sha' else module.digest(path)
        out=case/'extracted'
        if kind=='exists':out.mkdir()
        before=module.identity(path);archive_hash=module.digest(path)
        rejected=False
        try:result=module.validate_s34(out,module.extract_verified(path,expected_size,expected_sha,out),3,END)
        except (ValueError,FileExistsError,KeyError,EOFError,OSError,tarfile.TarError):rejected=True
        results.append({'case':name,'passed':rejected==(kind!='valid'),'rejected':rejected})
        assert module.identity(path)==before and module.digest(path)==archive_hash
        if kind=='valid' and not rejected:
            assert result['verified'] and result['regular_member_count']==45
            assert (out/'cow/tmpfs/root.cow').read_bytes()==source['cow/tmpfs/root.cow']
            assert result['cow_sha256']==sha(source['cow/tmpfs/root.cow'])
            assert not result['kde_claimed'] and not result['guest_acceptance_claimed']
module.MANIFEST_SHA=actual_manifest
print(json.dumps({'schema':1,'passed':sum(r['passed'] for r in results),'failed':sum(not r['passed'] for r in results),'results':results,'physical_execution':False,
    'source_archive_execution':False,'target_export_execution':False,
    'exporter_sha256':sha(SCRIPT.read_bytes()),'verifier_sha256':sha(VERIFY.read_bytes()),
    'test_sha256':sha(Path(__file__).read_bytes()),'scope':'Synthetic tiny archives and plan; physical export remains unexecuted.'},indent=2))

raise SystemExit(0 if all(r['passed'] for r in results) else 1)
