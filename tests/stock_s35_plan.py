#!/usr/bin/env python3
"""Offline S35/native09 plan, unresolved-refusal and admission controls.

Plan mode and refused unresolved modes run; record/proc/meminfo checks use
isolated fixtures. No resolved launch, real mount or hardware admission runs.
"""
import hashlib,json,os,re,subprocess,tempfile
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
SCRIPT=ROOT/'tools/p1/launch_stock_compressed_s35.sh'
BASELINE=ROOT/'tools/p1/launch_stock_compressed_s34.sh'
source=SCRIPT.read_text()
def function(name):
    return re.search(r'^'+name+r'\(\) \{\n.*?^\}',source,re.M|re.S).group()
def line(name):
    return re.search(r'^'+name+r'\(\).*$',source,re.M).group()
def pin(name):
    return re.search(r'^'+name+r'=(.*)$',source,re.M).group(1)
def run(shell,env,expected):
    p=subprocess.run(['sh','-c',shell],env=dict(os.environ,**env),capture_output=True,text=True,timeout=5)
    assert p.returncode==expected,(p.returncode,expected,p.stderr)
    return p
results=[]
subprocess.run(['sh','-n',SCRIPT],check=True)
hash_names=('RUNTIME_SHA','MANIFEST_SHA','SUMS_SHA','PACKAGE_SHA')
source_names=('SOURCE','SOURCE_TREE')
runtime_names=source_names+hash_names+('TRANSFER_ALLOCATION_BYTES',)
runtime_pins={name:pin(name) for name in runtime_names}
runtime_unresolved=not(all(re.fullmatch('[0-9a-f]{64}',runtime_pins[name]) for name in hash_names) and
    all(re.fullmatch('[0-9a-f]{40}',runtime_pins[name]) for name in source_names) and
    runtime_pins['TRANSFER_ALLOCATION_BYTES'].isdigit() and 0<int(runtime_pins['TRANSFER_ALLOCATION_BYTES'])<=32*1024*1024)
runtime_fixture={name:str(index)*64 for index,name in enumerate(hash_names,1)}|{
    'SOURCE':'a'*40,'SOURCE_TREE':'b'*40,'TRANSFER_ALLOCATION_BYTES':str(24*1024*1024)}
runtime_check='\n'.join([line('decimal'),line('hex64'),line('hex40'),function('runtime_pins_resolved'),'runtime_pins_resolved'])
run(runtime_check,runtime_pins,1 if runtime_unresolved else 0)
results.append({'case':'production-native09-pin-gate','passed':True,'unresolved':runtime_unresolved})
assert source.index('runtime_pins_resolved || die native09_pins_unresolved') < source.index('host_identity || die host_identity')
for name in runtime_names:
    run(runtime_check,runtime_fixture|{name:'REQUIRED_NATIVE09_'+name},1)
    results.append({'case':'refuse-unresolved-'+name,'passed':True})
for label,changed,expected in [
    ('resolved-synthetic-pins',{},0),('bad-hash',{'RUNTIME_SHA':'g'*64},1),
    ('short-hash',{'SUMS_SHA':'1'*63},1),('zero-allocation',{'TRANSFER_ALLOCATION_BYTES':'0'},1),
    ('short-source',{'SOURCE':'a'*39},1),
    ('allocation-ceiling',{'TRANSFER_ALLOCATION_BYTES':str(32*1024*1024)},0),
    ('allocation-over-ceiling',{'TRANSFER_ALLOCATION_BYTES':str(32*1024*1024+1)},1),
]:
    run(runtime_check,runtime_fixture|changed,expected)
    results.append({'case':label,'passed':True})
assert pin('PREVIOUS')=='/run/p0/p1-stock-amd64v1-s34-01/sample-34'
assert pin('PREVIOUS_RUNNER')=='31202' and pin('PREVIOUS_STARTTIME')=='8978916'
assert pin('PREVIOUS_START_UTC')=='2026-12-18T23:36:13Z'
assert pin('BOOT')=='6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6'
assert pin('PREVIOUS_STATUS')=='3' and pin('PREVIOUS_END')=='2026-12-19T02:08:47Z'
production_unresolved=pin('PREVIOUS_STATUS').startswith('REQUIRES_OBSERVED_') or pin('PREVIOUS_END').startswith('REQUIRES_OBSERVED_')
guard='previous_pins_resolved || die s34_outcome_unresolved'
assert source.index(guard)<source.index('host_identity || die host_identity')<source.index('quiescent || die guest_not_quiescent')
assert source.index('quiescent || die guest_not_quiescent')<source.index('"$B" mkdir "$attempt"')
assert 'timeout -s TERM -k 5 14400 "$@"' in source and 'wall_seconds=14400 kill_grace_seconds=5' in source
assert '7200' not in source
for capture in (False,True):
    p=subprocess.run(['sh',SCRIPT,'plan']+(['--capture-once'] if capture else []),
        capture_output=True,text=True,timeout=5,env=dict(os.environ,EXO_NATIVE_CAPTURE_DIR='/inherited/untrusted'))
    assert p.returncode==0 and '/inherited/untrusted' not in p.stdout+p.stderr
    assert 'capture='+('/run/p0/p1-stock-amd64v1-s35-01/sample-35/capture-01' if capture else 'unset') in p.stderr
    assert '/run/p0/p1-stock-amd64v1-s32-01/initrd.img' in p.stdout.splitlines()
    assert '--disk-cow=/run/p0/p1-stock-amd64v1-s35-01/cow/tmpfs/root.cow' in p.stdout.splitlines()
    assert 'capture_reserve_mib=8 transfer_allocation_bytes='+runtime_pins['TRANSFER_ALLOCATION_BYTES'] in p.stderr
    assert 'runtime=native09 pins='+('unresolved' if runtime_unresolved else 'resolved') in p.stderr
    assert 'S35_BUILD source='+runtime_pins['SOURCE']+' tree='+runtime_pins['SOURCE_TREE']+' package_sha256='+runtime_pins['PACKAGE_SHA'] in p.stderr
    assert 'predecessor_pins='+('unresolved' if production_unresolved else 'resolved') in p.stderr
    assert 'clock_mode=retired wall_seconds=14400' in p.stderr
    args=p.stdout.splitlines()
    assert '--clock-host-monotonic' not in args and '--rtc-host' in args
    assert args[args.index('/run/p0/p1-stock-amd64v1-s32-01/initrd.img')+1:][:3]==['1536','8000000000','native']
    assert '--max-calls=1100000' in args and '--disk-cow-limit-mib=128' in args
    assert '--gpu-output=720x1280:90' in args and args.count('--input-evdev')==2
    baseline=subprocess.run(['sh',BASELINE,'plan']+(['--capture-once'] if capture else []),
        capture_output=True,text=True,timeout=5,check=True)
    assert p.stdout==baseline.stdout.replace('s34','s35').replace('sample-34','sample-35')
    results.append({'case':'plan-capture-'+str(int(capture)),'passed':True})
for arguments in (['plan','--capture-dir=/bad'],['plan','--capture-once','extra']):
    p=subprocess.run(['sh',SCRIPT,*arguments],capture_output=True,timeout=5)
    assert p.returncode==2 and not p.stdout
    results.append({'case':'refuse-options-'+arguments[-1],'passed':True})

previous=function('previous_sample_complete')
assert previous.count('"/proc/$owner"')==1
previous=previous.replace('"/proc/$owner"','"$PROC/$owner"')
base_pins={name:pin(name) for name in ('BOOT','PREVIOUS_RUNNER','PREVIOUS_STARTTIME','PREVIOUS_START_UTC','PREVIOUS_STATUS','PREVIOUS_END')}
# Fixtures reproduce the coordinator-observed identity; they do not reobserve
# the host or inspect or signal any live process.
resolved=base_pins
completion={'schema':'p1-s34-completion-v1','runner_raw_status':3,
    'guest_acceptance_claimed':False,'kde_claimed':False,
    'frame_evidence':'raw native-presenter producer/consumer lines in runner.log'}
def completion_text(changed=None):
    return json.dumps(completion|(changed or {}),separators=(',',':'))
fixture_functions='\n'.join([
    'private_dir() { [ -d "$1" ] && [ ! -L "$1" ]; }',
    'regular() { [ -f "$1" ] && [ ! -L "$1" ]; }',line('decimal'),line('value')])
with tempfile.TemporaryDirectory(prefix='s35-offline-') as tmp:
    root=Path(tmp)
    busy_guard=root/'never-invoke-busybox'
    busy_guard.write_text('#!/bin/sh\nprintf "%s\\n" "$*" >> "$TOOL_LOG"\nexit 99\n')
    busy_guard.chmod(0o700)
    for mode in ('prestage','launch','_supervise'):
        for capture in (False,True):
            case=root/('native09-unresolved-'+mode+'-'+str(int(capture)));case.mkdir()
            patched=source.replace('B=/p0/busybox','B='+str(busy_guard))
            patched=patched.replace('D='+pin('D'),'D='+str(case/'must-not-exist'))
            for name in runtime_names:
                patched=re.sub('^'+name+'=.*$',name+'=REQUIRED_NATIVE09_'+name,patched,flags=re.M)
            script=case/'fixture.sh';script.write_text(patched)
            p=subprocess.run(['sh',script,mode]+(['--capture-once'] if capture else []),
                capture_output=True,text=True,timeout=5,env=dict(os.environ,TOOL_LOG=str(case/'tool.log')))
            assert p.returncode==2 and not p.stdout and p.stderr=='S35_REFUSED native09_pins_unresolved\n',p
            assert not (case/'tool.log').exists() and not (case/'must-not-exist').exists()
            results.append({'case':case.name,'passed':True,'busybox_calls':0})
    for missing in ('PREVIOUS_STATUS','PREVIOUS_END'):
        for mode in ('prestage','launch','_supervise'):
            for capture in (False,True):
                case=root/('unresolved-'+missing+'-'+mode+'-'+str(int(capture)));case.mkdir()
                patched=source.replace('B=/p0/busybox','B='+str(busy_guard))
                patched=patched.replace('D='+pin('D'),'D='+str(case/'must-not-exist'))
                for name in runtime_names:
                    patched=re.sub('^'+name+'=.*$',name+'='+runtime_fixture[name],patched,flags=re.M)
                for name in ('PREVIOUS_STATUS','PREVIOUS_END'):
                    value='REQUIRES_OBSERVED_S34_'+('RAW_STATUS' if name=='PREVIOUS_STATUS' else 'END_UTC') if name==missing else resolved[name]
                    patched=re.sub('^'+name+'=.*$',name+'='+value,patched,flags=re.M)
                script=case/'fixture.sh';script.write_text(patched)
                p=subprocess.run(['sh',script,mode]+(['--capture-once'] if capture else []),
                    capture_output=True,text=True,timeout=5,env=dict(os.environ,TOOL_LOG=str(case/'tool.log')))
                assert p.returncode==2 and not p.stdout and p.stderr=='S35_REFUSED s34_outcome_unresolved\n',p
                assert not (case/'tool.log').exists() and not (case/'must-not-exist').exists()
                results.append({'case':case.name,'passed':True,'busybox_calls':0})
    if runtime_unresolved:
        for mode in ('prestage','launch','_supervise'):
            p=subprocess.run(['sh',SCRIPT,mode],capture_output=True,text=True,timeout=5)
            assert p.returncode==2 and not p.stdout and p.stderr=='S35_REFUSED native09_pins_unresolved\n'
            results.append({'case':'production-unresolved-'+mode,'passed':True})
    for label,changed,value,expected in [
        ('exact-completion-predecessor-fixture',None,None,0),
        ('unresolved-status','PIN_STATUS','REQUIRES_OBSERVED_S34_RAW_STATUS',1),
        ('unresolved-end','PIN_END','REQUIRES_OBSERVED_S34_END_UTC',1),
        ('status-out-of-range','PIN_STATUS','256',1),
        ('oversized-status','PIN_STATUS','0000',1),
        ('malformed-end','PIN_END','aaaa-bb-ccTdd:ee:ffZ',1),
        ('wrong-status','raw-status','143',1),
        ('missing-status','raw-status',None,1),
        ('wrong-end','end.utc','2026-12-18T23:01:01Z',1),
        ('wrong-start-utc','start.utc','2026-12-18T23:36:14Z',1),
        ('missing-start-utc','start.utc',None,1),
        ('wrong-runner','runner-pid','31203',1),
        ('wrong-boot','host-boot-id','another-boot',1),
        ('wrong-starttime','STAT_START','8978917',1),
        ('wrong-stat-pid','STAT_PID','31203',1),
        ('missing-stat','runner-start.stat',None,1),
        ('missing-completion','completion.json',None,1),
        ('contradictory-completion-status','completion.json',completion_text({'runner_raw_status':0}),1),
        ('wrong-completion-schema','completion.json',completion_text({'schema':'p1-s35-completion-v1'}),1),
        ('contradictory-acceptance','completion.json',completion_text({'guest_acceptance_claimed':True}),1),
        ('contradictory-kde','completion.json',completion_text({'kde_claimed':True}),1),
        ('wrong-frame-evidence','completion.json',completion_text({'frame_evidence':'fixture'}),1),
        ('missing-complete-marker','supervisor.stdout','',1),
        ('wrong-complete-marker','supervisor.stdout','S34_COMPLETE raw_status=0',1),
        ('wrong-complete-prefix','supervisor.stdout','prefix S34_COMPLETE raw_status=3',1),
        ('linked-status',None,None,1),
        ('linked-sample',None,None,1),
        *[('owner-present-'+name,'OWNER_PRESENT',name,1) for name in ('runner-pid','supervisor-pid','memory-observer.pid','launcher-pid')],
        *[('owner-missing-'+name,name,None,1) for name in ('supervisor-pid','memory-observer.pid','launcher-pid')],
        *[('owner-invalid-'+name,name,'1',1) for name in ('supervisor-pid','memory-observer.pid','launcher-pid')],
    ]:
        case=root/label;case.mkdir();prev=case/'sample';prev.mkdir();proc=case/'proc';proc.mkdir()
        values={'host-boot-id':resolved['BOOT'],'raw-status':resolved['PREVIOUS_STATUS'],'end.utc':resolved['PREVIOUS_END'],
            'start.utc':resolved['PREVIOUS_START_UTC'],'runner-pid':resolved['PREVIOUS_RUNNER'],
            'supervisor-pid':'31200','memory-observer.pid':'31204','launcher-pid':'31200',
            'completion.json':completion_text(), 'supervisor.stdout':'S34_COMPLETE raw_status=3'}
        stat_pid=value if changed=='STAT_PID' else resolved['PREVIOUS_RUNNER']
        stat_start=value if changed=='STAT_START' else resolved['PREVIOUS_STARTTIME']
        values['runner-start.stat']=stat_pid+' (fixture process) '+' '.join(['S']+['0']*18+[stat_start]+['0']*3)
        for name,text in values.items():(prev/name).write_text(text+'\n')
        pins=dict(resolved)
        if changed=='PIN_STATUS':pins['PREVIOUS_STATUS']=value
        elif changed=='PIN_END':pins['PREVIOUS_END']=value
        elif changed in values:
            path=prev/changed
            if value is None:path.unlink()
            else:path.write_text(value+'\n')
        if changed=='OWNER_PRESENT':(proc/values[value]).mkdir()
        if label=='linked-status':
            (prev/'raw-status').unlink();(case/'status').write_text('3\n');(prev/'raw-status').symlink_to(case/'status')
        if label=='linked-sample':
            prev.rename(case/'moved');prev.symlink_to(case/'moved',target_is_directory=True)
        run(fixture_functions+'\n'+function('previous_pins_resolved')+'\n'+previous+'\nprevious_sample_complete',
            pins|{'B':'/usr/bin/env','PREVIOUS':str(prev),'PROC':str(proc)},expected)
        results.append({'case':label,'passed':True})

    capacity=function('capacity').replace('/proc/meminfo','"$MEMINFO"').replace('/proc/mounts','"$MOUNTS"')
    gate=ROOT/'tools/p1/native-memory-admission.awk'
    assert hashlib.sha256(gate.read_bytes()).hexdigest()==pin('GATE_SHA')
    busy=root/'busybox-fixture'
    busy.write_text('#!/bin/sh\nif [ "$1" = stat ] && [ "$2" = -c ] && [ "$3" = %b ]; then printf "1332632\\n"; else exec "$@"; fi\n')
    busy.chmod(0o700)
    mib=1024*1024;cma=512*mib
    for capture in (0,1):
        for phase,host in (('prestage',168),('poststage',136)):
            required=(1536+128+8+host+280)*mib
            for below in (0,1024):
                case=root/('memory-'+str(capture)+'-'+phase+'-'+str(below));case.mkdir()
                mem=case/'input.meminfo';mem.write_text('MemFree: '+str((cma+required-below)//1024)+' kB\nCmaFree: '+str(cma//1024)+' kB\nSwapTotal: 0 kB\n')
                mounts=case/'input.mounts';mounts.write_text('fixture only\n')
                shell='\n'.join([fixture_functions,line('hex64'),line('hex40'),function('runtime_pins_resolved'),line('sha'),
                    'base_identity() { printf "fixture-identity\\n"; }',capacity,'capacity "$PHASE" "$RECORD"'])
                env={'B':str(busy),'GATE':str(gate),'GATE_SHA':pin('GATE_SHA'),'BASE':str(case/'base'),
                    **runtime_fixture,'CAPTURE_RESERVE_MIB':pin('CAPTURE_RESERVE_MIB'),
                    'capture_requested':str(capture),'MEMINFO':str(mem),'MOUNTS':str(mounts),'PHASE':phase,'RECORD':str(case)}
                run(shell,env,3 if below else 0)
                data=json.loads((case/'memory.json').read_text())
                assert data['host_reserve_bytes']==host*mib and data['remaining_unreserved_bytes']==-below
                assert data['guest_bytes']==1536*mib and data['cow_full_cap_including_metadata_bytes']==128*mib
                assert data['backend_reserve_bytes']==8*mib and data['gpu_shadow_bytes']==256*mib
                assert data['startup_runtime_bytes']==280*mib and data['steady_runtime_bytes']==24*mib
                assert (case/'capture-reserve.bytes').read_text().strip()==str(8*mib)
                results.append({'case':case.name,'passed':True,'remaining_bytes':-below})
print(json.dumps({'schema':'p1-s35-offline-controls-v1','passed':len(results),'records':results,
    'launcher_sha256':hashlib.sha256(SCRIPT.read_bytes()).hexdigest(),'test_sha256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
    'production_predecessor_pins_unresolved':production_unresolved,'physical_execution':False,
    'production_native09_runtime_pins_unresolved':runtime_unresolved,'synthetic_runtime_allocation_bytes':24*1024*1024,
    'launch_modes_executed':['plan','unresolved-refusal-only'],
    'scope':'Synthetic records/admission, unresolved refusal and unchanged argv; no resolved launch or physical host/mount qualification'},indent=2))
