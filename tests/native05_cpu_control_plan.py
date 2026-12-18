#!/usr/bin/env python3
"""Offline admission, predecessor and reference predicates; never runs a CPU guest.

Only complete-script plan mode executes. Individual read-only functions use
synthetic records/proc trees. Real mounts/ownership and deletion are not tested.
"""
import hashlib, json, os, re, subprocess, tempfile
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
SCRIPT=ROOT/'tools/p1/native05_cpu_control.sh'
source=SCRIPT.read_text()
def function(name):
    return re.search(r'^'+name+r'\(\) \{\n.*?^\}',source,re.M|re.S).group()
def line(name):
    return re.search(r'^'+name+r'\(\).*$',source,re.M).group()
def pin(name):
    return re.search(r'^'+name+r'=(.*)$',source,re.M).group(1)
def run(shell,env,expected):
    p=subprocess.run(['sh','-c',shell],env=dict(os.environ,B='/usr/bin/env',**env),
        capture_output=True,text=True,timeout=5)
    assert p.returncode==expected,(p.returncode,expected,p.stderr,p.stdout)
    return p
results=[]
def passed(name):results.append({'case':name,'passed':True})
subprocess.run(['sh','-n',SCRIPT],check=True)
for arguments,rc in [(['plan'],0),([],2),(['run','extra'],2),(['unknown'],2)]:
    p=subprocess.run(['sh',SCRIPT,*arguments],capture_output=True,text=True,timeout=5)
    assert p.returncode==rc,(arguments,p.stderr)
    if rc==0:
        assert 'host128MiB + control40MiB' in p.stdout and 'cpu=30s wall=60s' in p.stdout
    passed('arguments-'+str(arguments))

audit=json.loads((ROOT/'docs/p1-native05-physical-plan/native03-backup-audit.json').read_text())
rows=run(function('inventory')+'\ninventory',{},0).stdout.splitlines()
expected=[]
for name,item in audit['inventory'].items():
    if item['type']=='regular':expected.append(f"F|{name}|{item['bytes']}|{item['sha256']}")
for name,item in audit['symlinks'].items():expected.append(f"L|{name}|{item['target']}|-")
assert sorted(rows)==sorted(expected) and len(rows)==28
assert pin('ARCHIVE_SHA')==audit['archive_sha256']
passed('exact-durable-backup-inventory')

with tempfile.TemporaryDirectory(prefix='native05-offline-') as tmp:
    root=Path(tmp)
    mem=root/'meminfo'
    threshold=512*1024+(128+40)*1024
    base=f'MemFree: {threshold} kB\nCmaFree: {512*1024} kB\nSwapTotal: 0 kB\n'
    for name,contents,rc in [
        ('exact-threshold',base,0),('one-kib-below',base.replace(str(threshold),str(threshold-1)),3),
        ('one-kib-above',base.replace(str(threshold),str(threshold+1)),0),
        ('duplicate',base+'MemFree: 9999999 kB\n',2),
        ('missing',base.replace('SwapTotal: 0 kB\n',''),2),
        ('units',base.replace(' kB',' MB'),2),('swap',base.replace('SwapTotal: 0','SwapTotal: 1'),2),
        ('cma-exceeds-free',base.replace('CmaFree: 524288','CmaFree: 999999'),2),
        ('negative',base.replace(str(threshold),'-1'),2),
        ('large',base.replace(str(threshold),'99999999999'),2),
        ('no-anon-credit',base.replace(str(threshold),str(threshold-1))+'RssAnon: 999999999 kB\n',3),
    ]:
        mem.write_text(contents)
        p=run(function('control_capacity')+'\ncontrol_capacity "$MEM"',{'MEM':str(mem)},rc)
        if rc in (0,3):assert json.loads(p.stdout)['active_guest_credit_bytes']==0
        passed('capacity-'+name)

    # Actual shared state parser; only filesystem ownership is stubbed for CI portability.
    state=function('s33_state').replace('"/proc/$PID','"$PROC/$PID')
    helpers='\n'.join([line(x) for x in ('decimal','value','canonical','sha','starttime')]+[
        'private_dir() { [ -d "$1" ] && [ ! -L "$1" ]; }',
        'regular() { [ -f "$1" ] && [ ! -L "$1" ]; }'])
    pins={x:pin(x) for x in ('PID','START','BOOT')}
    for name,change,rc in [
        ('closed',None,0),('missing-status','raw-status',1),('missing-end','end.utc',1),
        ('wrong-boot','host-boot-id',1),('wrong-pid','runner-pid',1),
        ('status-range','range',1),('end-format','format',1),('wrong-start','start',1),
        ('linked-status','linked',1),('pid-present-wrong-start','proc',1),('binary-change','binary',1),
        ('active-exact-runner','active',0),
    ]:
        case=root/name;case.mkdir();sample=case/'sample';sample.mkdir();proc=case/'proc';proc.mkdir()
        binary=case/'linux_direct16';binary.write_bytes(b'fixture-binary')
        values={'host-boot-id':pins['BOOT'],'runner-pid':pins['PID'],
            'raw-status':'0','end.utc':'2026-12-18T23:01:00Z',
            'runner-start.stat':pins['PID']+' (fixture process) '+' '.join(['S']+['0']*18+[pins['START']]+['0']*3)}
        for key,value in values.items():(sample/key).write_text(value+'\n')
        if change in ('raw-status','end.utc'):(sample/change).unlink()
        elif change in ('host-boot-id','runner-pid'):(sample/change).write_text('wrong\n')
        elif change=='range':(sample/'raw-status').write_text('256\n')
        elif change=='format':(sample/'end.utc').write_text('unfinished\n')
        elif change=='start':(sample/'runner-start.stat').write_text(values['runner-start.stat'].replace(pins['START'],'1'))
        elif change=='linked':(sample/'raw-status').unlink();(sample/'raw-status').symlink_to(binary)
        elif change=='proc':(proc/pins['PID']).mkdir();(proc/pins['PID']/'stat').write_text('wrong\n')
        elif change=='active':
            process=proc/pins['PID'];process.mkdir();(process/'stat').write_text(values['runner-start.stat'])
            (process/'cmdline').write_bytes(str(binary).encode()+b'\0')
            (process/'maps').write_text(f'4000-5000 r-xp 0 00:00 {binary.stat().st_ino} {binary}\n')
        env=pins|{'S33':str(sample),'S33_BINARY':str(binary),'S33_SHA':hashlib.sha256(binary.read_bytes()).hexdigest(),'PROC':str(proc)}
        if change=='binary':binary.write_bytes(b'changed')
        p=run(helpers+'\n'+state+'\ns33_state',env,rc)
        if rc==0:assert p.stdout==('active\n' if change=='active' else 'closed status=0 end=2026-12-18T23:01:00Z\n')
        passed('predecessor-'+name)
    run_guard=re.search(r'^    case "\$state_before" in closed.*$',source,re.M).group()
    for state,expected in [('active',2),('closed status=0 end=2026-12-18T23:01:00Z',0)]:
        run(line('die')+'\n'+run_guard,{'state_before':state},expected)
        passed('run-guard-'+state.split()[0])

    references=function('old_unreferenced').replace('/proc/[0-9]*','"$PROC"/[0-9]*')
    quiet=function('no_guest_process').replace('/proc/[0-9]*/cmdline','"$PROC"/[0-9]*/cmdline')
    for name,rc in [('unused',0),('mapped-path',1),('mapped-alias-inode',1),('other-device',0),
        ('fd-path',1),('fd-alias-inode',1),('cwd-path',1),('maps-unreadable',1),('broken-fd',1)]:
        case=root/('references-'+name);case.mkdir();old=case/'old';old.mkdir();payload=old/'binary';payload.write_bytes(b'old')
        proc=case/'proc';proc.mkdir();process=proc/'10';process.mkdir();(process/'fd').mkdir()
        (process/'maps').write_text('');(process/'cmdline').write_bytes(b'/host/no-guest\0')
        (process/'cwd').symlink_to(case);(process/'exe').symlink_to(SCRIPT);(process/'root').symlink_to(case)
        record=case/'record';record.mkdir();st=payload.stat();device=f'{os.major(st.st_dev):x}:{os.minor(st.st_dev):x}'
        (record/'reference-keys').write_text(f'{st.st_dev}:{st.st_ino}\n')
        if name=='mapped-path':(process/'maps').write_text(f'4000-5000 r-xp 0 00:00 1 {payload}\n')
        elif name in ('mapped-alias-inode','other-device'):
            dev=device if name=='mapped-alias-inode' else 'fff:fff'
            (process/'maps').write_text(f'4000-5000 r-xp 0 {dev} {st.st_ino} /unrelated/alias\n')
        elif name=='fd-path':(process/'fd'/'3').symlink_to(payload)
        elif name=='fd-alias-inode':
            alias=case/'alias';os.link(payload,alias);(process/'fd'/'3').symlink_to(alias)
        elif name=='cwd-path':(process/'cwd').unlink();(process/'cwd').symlink_to(old)
        elif name=='maps-unreadable':(process/'maps').unlink();(process/'maps').mkdir()
        elif name=='broken-fd':(process/'fd'/'3').symlink_to(case/'missing')
        env={'PROC':str(proc),'OLD':str(old),'ARCHIVE':str(case/'archive'),'record':str(record),'map_device':device}
        run(references+'\nold_unreferenced',env,rc);passed('references-'+name)
        if name=='unused':
            for label,argv,expected in [('host',b'/host/no-guest\0',0),('runtime',b'/run/x/linux_direct16\0',1),
                ('replay',b'/run/x/ld16-fixed-replay\0',1)]:
                (process/'cmdline').write_bytes(argv)
                run(quiet+'\nno_guest_process',env,expected);passed('quiescence-'+label)
            (process/'cmdline').unlink();(process/'cmdline').mkdir()
            run(quiet+'\nno_guest_process',env,1);passed('quiescence-unreadable')

    # Actual self-renice in a short dedicated shell; its Python child must
    # inherit 19, while this test coordinator's priority remains unchanged.
    coordinator_nice=os.getpriority(os.PRIO_PROCESS,0)
    priority_record=root/'priority-owner';priority_record.mkdir()
    shell=line('starttime')+'\n'+function('prepare_priority')+'\nprepare_priority || exit 1\n'+\
        '''python3 -c 'import os;print(os.getpriority(os.PRIO_PROCESS,0))' '''
    p=run(shell,{'record':str(priority_record)},0)
    assert p.stdout.strip()=='19' and os.getpriority(os.PRIO_PROCESS,0)==coordinator_nice
    assert 'verified_owner_nice=19' in (priority_record/'priority-policy').read_text()
    passed('actual-owner-renice-and-child-inheritance')
    fail_record=root/'priority-refusal';fail_record.mkdir();busy=root/'busybox-priority-failure'
    busy.write_text('#!/bin/sh\nif [ "$1" = renice ]; then exit 23; fi\nexec "$@"\n');busy.chmod(0o700)
    # Override the local shim only inside this extracted function fixture.
    run('B="$BUSY"\n'+line('starttime')+'\n'+function('prepare_priority')+'\nprepare_priority',
        {'record':str(fail_record),'BUSY':str(busy)},1)
    assert not (fail_record/'priority-policy').exists()
    passed('renice-failure-refuses-before-child')

report={'schema':1,'passed':len(results),'results':results,'physical_execution':False,
    'cpu_execution':False,'deletion_execution':False,'script_sha256':hashlib.sha256(SCRIPT.read_bytes()).hexdigest(),
    'test_sha256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
    'scope':'Synthetic read-only predicates and plan only; real proc/mount/ownership and mutation are not qualified.'}
print(json.dumps(report,indent=2))
