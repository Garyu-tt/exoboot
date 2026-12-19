#!/usr/bin/env python3
"""Offline S34 predecessor, capture-option and actual admission-function controls.

Only plan mode runs. All record/proc/meminfo checks use isolated fixtures;
root ownership, real mounts and hardware admission are not qualified here.
"""
import hashlib,json,os,re,subprocess,tempfile
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
SCRIPT=ROOT/'tools/p1/launch_stock_compressed_s34.sh'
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
runtime_names=('RUNTIME_SHA','MANIFEST_SHA','SUMS_SHA','TRANSFER_ALLOCATION_BYTES')
runtime_pins={name:pin(name) for name in runtime_names}
runtime_unresolved=not(all(re.fullmatch('[0-9a-f]{64}',runtime_pins[name]) for name in runtime_names[:3]) and
    runtime_pins['TRANSFER_ALLOCATION_BYTES'].isdigit() and 0<int(runtime_pins['TRANSFER_ALLOCATION_BYTES'])<=32*1024*1024)
runtime_fixture={name:str(index)*64 for index,name in enumerate(runtime_names[:3],1)}|{'TRANSFER_ALLOCATION_BYTES':str(24*1024*1024)}
runtime_check='\n'.join([line('decimal'),line('hex64'),function('runtime_pins_resolved'),'runtime_pins_resolved'])
run(runtime_check,runtime_pins,1 if runtime_unresolved else 0)
results.append({'case':'production-native06-pin-gate','passed':True,'unresolved':runtime_unresolved})
assert source.index('runtime_pins_resolved || die native06_pins_unresolved') < source.index('host_identity || die host_identity')
for name in runtime_names:
    run(runtime_check,runtime_fixture|{name:'REQUIRES_AUDITED_NATIVE06_'+name},1)
    results.append({'case':'refuse-unresolved-'+name,'passed':True})
for label,changed,expected in [
    ('resolved-synthetic-pins',{},0),('bad-hash',{'RUNTIME_SHA':'g'*64},1),
    ('short-hash',{'SUMS_SHA':'1'*63},1),('zero-allocation',{'TRANSFER_ALLOCATION_BYTES':'0'},1),
    ('allocation-ceiling',{'TRANSFER_ALLOCATION_BYTES':str(32*1024*1024)},0),
    ('allocation-over-ceiling',{'TRANSFER_ALLOCATION_BYTES':str(32*1024*1024+1)},1),
]:
    run(runtime_check,runtime_fixture|changed,expected)
    results.append({'case':label,'passed':True})
assert pin('PREVIOUS_STATUS')=='3' and pin('PREVIOUS_END')=='2026-12-18T22:41:42Z'
assert pin('PREVIOUS_RUNNER')=='20200' and pin('PREVIOUS_STARTTIME')=='8209942'
assert 'timeout -s TERM -k 5 14400 "$@"' in source and 'wall_seconds=14400 kill_grace_seconds=5' in source
assert '7200' not in source
for capture in (False,True):
    p=subprocess.run(['sh',SCRIPT,'plan']+(['--capture-once'] if capture else []),
        capture_output=True,text=True,timeout=5,env=dict(os.environ,EXO_NATIVE_CAPTURE_DIR='/inherited/untrusted'))
    assert p.returncode==0 and '/inherited/untrusted' not in p.stdout+p.stderr
    assert 'capture='+('/run/p0/p1-stock-amd64v1-s34-01/sample-34/capture-01' if capture else 'unset') in p.stderr
    assert '/run/p0/p1-stock-amd64v1-s32-01/initrd.img' in p.stdout.splitlines()
    assert '--disk-cow=/run/p0/p1-stock-amd64v1-s34-01/cow/tmpfs/root.cow' in p.stdout.splitlines()
    assert 'capture_reserve_mib=8 transfer_allocation_bytes='+runtime_pins['TRANSFER_ALLOCATION_BYTES'] in p.stderr
    assert 'runtime=native06 pins='+('unresolved' if runtime_unresolved else 'resolved') in p.stderr
    assert 'clock_mode=retired wall_seconds=14400' in p.stderr
    args=p.stdout.splitlines()
    assert '--clock-host-monotonic' not in args and '--rtc-host' in args
    assert args[args.index('/run/p0/p1-stock-amd64v1-s32-01/initrd.img')+1:][:3]==['1536','8000000000','native']
    assert '--max-calls=1100000' in args and '--disk-cow-limit-mib=128' in args
    assert '--gpu-output=720x1280:90' in args and args.count('--input-evdev')==2
    results.append({'case':'plan-capture-'+str(int(capture)),'passed':True})
for arguments in (['plan','--capture-dir=/bad'],['plan','--capture-once','extra']):
    p=subprocess.run(['sh',SCRIPT,*arguments],capture_output=True,timeout=5)
    assert p.returncode==2 and not p.stdout
    results.append({'case':'refuse-options-'+arguments[-1],'passed':True})

previous=function('previous_sample_complete')
assert previous.count('"/proc/$PREVIOUS_RUNNER"')==1
previous=previous.replace('"/proc/$PREVIOUS_RUNNER"','"$PROC/$PREVIOUS_RUNNER"')
base_pins={name:pin(name) for name in ('BOOT','PREVIOUS_RUNNER','PREVIOUS_STARTTIME','PREVIOUS_STATUS','PREVIOUS_END')}
production_unresolved=base_pins['PREVIOUS_STATUS'].startswith('REQUIRES_OBSERVED_') or base_pins['PREVIOUS_END'].startswith('REQUIRES_OBSERVED_')
# The record fixture binds the observed predecessor; it never inspects /proc on the host.
resolved=dict(base_pins)
fixture_functions='\n'.join([
    'private_dir() { [ -d "$1" ] && [ ! -L "$1" ]; }',
    'regular() { [ -f "$1" ] && [ ! -L "$1" ]; }',line('decimal'),line('value')])
with tempfile.TemporaryDirectory(prefix='s34-offline-') as tmp:
    root=Path(tmp)
    for label,changed,value,expected in [
        ('exact-observed-predecessor-fixture',None,None,0),
        ('unresolved-status','PIN_STATUS','REQUIRES_OBSERVED_S33_RAW_STATUS',1),
        ('unresolved-end','PIN_END','REQUIRES_OBSERVED_S33_END_UTC',1),
        ('status-out-of-range','PIN_STATUS','256',1),
        ('wrong-status','raw-status','143',1),
        ('missing-status','raw-status',None,1),
        ('wrong-end','end.utc','2026-12-18T23:01:01Z',1),
        ('wrong-runner','runner-pid','20201',1),
        ('wrong-boot','host-boot-id','another-boot',1),
        ('wrong-starttime','STAT_START','8209943',1),
        ('wrong-stat-pid','STAT_PID','20201',1),
        ('missing-stat','runner-start.stat',None,1),
        ('runner-present',None,None,1),
        ('linked-status',None,None,1),
        ('linked-sample',None,None,1),
    ]:
        case=root/label;case.mkdir();prev=case/'sample';prev.mkdir();proc=case/'proc';proc.mkdir()
        values={'host-boot-id':resolved['BOOT'],'raw-status':resolved['PREVIOUS_STATUS'],'end.utc':resolved['PREVIOUS_END'],
            'runner-pid':resolved['PREVIOUS_RUNNER']}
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
        if label=='runner-present':(proc/resolved['PREVIOUS_RUNNER']).mkdir()
        if label=='linked-status':
            (prev/'raw-status').unlink();(case/'status').write_text('0\n');(prev/'raw-status').symlink_to(case/'status')
        if label=='linked-sample':
            prev.rename(case/'moved');prev.symlink_to(case/'moved',target_is_directory=True)
        run(fixture_functions+'\n'+previous+'\nprevious_sample_complete',pins|{'B':'/usr/bin/env','PREVIOUS':str(prev),'PROC':str(proc)},expected)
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
                shell='\n'.join([fixture_functions,line('hex64'),function('runtime_pins_resolved'),line('sha'),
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
print(json.dumps({'schema':'p1-s34-offline-controls-v1','passed':len(results),'records':results,
    'launcher_sha256':hashlib.sha256(SCRIPT.read_bytes()).hexdigest(),'test_sha256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
    'production_predecessor_pins_unresolved':production_unresolved,'physical_execution':False,
    'production_native06_runtime_pins_unresolved':runtime_unresolved,'synthetic_runtime_allocation_bytes':24*1024*1024,
    'launch_modes_executed':['plan'],'scope':'Synthetic records/admission and explicit capture options; not physical host/mount qualification'},indent=2))
