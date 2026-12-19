#!/usr/bin/env python3
"""Bounded offline admission, identity, output and batch dispatch controls."""
import hashlib,json,os,re,shlex,subprocess,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SCRIPT=ROOT/'tools/p1/native09_cpu_controls.sh'
source=SCRIPT.read_text(); cases=[]
def fn(name):
    m=re.search(r'^'+name+r'\(\) \{.*\}$',source,re.M) or re.search(r'^'+name+r'\(\) \{\n.*?^\}',source,re.M|re.S)
    assert m,name
    return m.group()
def pin(name):return shlex.split(re.search(r'^'+name+'=(.*)$',source,re.M).group(1))[0]
def run(text,env={},status=0):
    p=subprocess.run(['sh','-c',text],env=dict(os.environ,B='/usr/bin/env',**env),capture_output=True,text=True,timeout=10)
    assert p.returncode==status,(p.returncode,status,p.stdout,p.stderr)
    return p
def done(name):cases.append(name)
golden={
'pf':['Page-fault continuation reference: recovery and precise retry guards PASS','Page-fault continuation native: recovery and precise retry guards PASS'],
'gp':['CPL3 CLI/STI/HLT reference: precise #GP recovery, atomic refusal, fetch priority PASS','CPL3 CLI/STI/HLT native: precise #GP recovery, atomic refusal, fetch priority PASS'],
'movs':['MOVS page semantics: mode=0 checkpoints=1082 native=0 digest=ab80888ce08fb07c PASS','MOVS page semantics: mode=1 checkpoints=1082 native=0 digest=ab80888ce08fb07c PASS'],
'dense':['Fixed cache density session dense: ownership, invalid bases, reset, caller field mutation: PASS',
'{"native_all_slots":"dense","slots":1536,"hits":3072,"emitter_calls":1536,"syncs":1536}',
'{"case":"384-block-capacity-dense","ways":2,"distinct_pcs":384,"iterations":64,"retired":49153,"native_blocks":24576,"hits":24192,"emissions":384,"sync_calls":384,"sync_bytes":178264,"largest_emission":552,"rax":24512}',
'{"native_overflow":"dense","retired":113,"blocks":8,"hits":0,"emitter_calls":16,"syncs":8,"code_bytes":5448}',
'Fixed cache density native dense: capacity, overflow, sessions, reference equivalence: PASS'],
'privileged_gp':['CPL3 privileged reference: MOV CR/INVLPG #GP recovery, MSR controls, atomic refusal, fetch priority PASS','CPL3 privileged native: MOV CR/INVLPG #GP recovery, MSR controls, atomic refusal, fetch priority PASS'],
'divide_fault':['DIV/IDIV #DE mode=0 cases=552: CPL0/CPL3 TSS IRET, precise frame, unchanged operands, PF priority PASS','DIV/IDIV #DE mode=1 cases=552: CPL0/CPL3 TSS IRET, precise frame, unchanged operands, PF priority PASS'],
'user_io':['IN/OUT diagnostic absent-map #GP mode=0 cases=228: precise IRET, no user port effects, present-map refusal, fetch priority, CPL0 PASS','IN/OUT diagnostic absent-map #GP mode=1 cases=228: precise IRET, no user port effects, present-map refusal, fetch priority, CPL0 PASS'],
'lea':['LEA address32/64 mode=0 cases=2361 fetch=45: widths16/32/64, aliases, REX/SIB/EIP, ignored segments, no memory effects PASS','LEA address32/64 mode=1 cases=2361 fetch=45: widths16/32/64, aliases, REX/SIB/EIP, ignored segments, no memory effects PASS','LEA refusal/length controls=7 PASS; native AMD64 oracle unavailable on this host']}
controls=[('pf','x64-pf-continuation'),('gp','x64-user-gp'),('movs','x64-movs-page'),('dense','cache-density-dense'),('privileged_gp','x64-privileged-gp'),('divide_fault','x64-divide-fault'),('user_io','x64-user-io'),('lea','x64-lea-address')]
assert 'x64-user-io-native-oracle' not in source
assert pin('S34_RAW')=='3' and pin('S34_END')=='2026-12-19T02:08:47Z'
assert pin('S34_SHA')=='4c65312c115d0bdb65d4b6386d306d445dd9a66af54786e7682488037737476d'
def pin_fixture(text,name,value):
    text,count=re.subn('^'+name+'=.*$',name+'='+value,text,flags=re.M);assert count==1,name
    return text
def build_fixture(text):
    for name,width in [('SOURCE',40),('SOURCE_TREE',40),('BUILDER_COMMIT',40),('BUILDER_SHA',64)]:
        text=pin_fixture(text,name,'a'*width)
    return text
subprocess.run(['sh','-n',SCRIPT],check=True)
for args,rc in [(['plan'],0),([],2),(['run'],2),(['run','3'],2),(['offload'],2),(['plan','extra'],2)]:
    p=subprocess.run(['sh',SCRIPT,*args],capture_output=True,text=True,timeout=5)
    assert p.returncode==rc,(args,p.stderr)
    if rc==0:
        assert 'host128MiB + control104MiB' in p.stdout
        assert [line.split()[0].rsplit('/',1)[-1] for line in p.stdout.splitlines() if ' bytes=' in line]==[name for _,name in controls]
    done('argument-'+repr(args))
with tempfile.TemporaryDirectory(prefix='native09-controls-') as tmp:
    root=Path(tmp)
    unsealed=source
    for key in (control.upper() for control,_ in controls):
        unsealed=re.sub('^'+key+'_BYTES=.*$',key+'_BYTES=REQUIRED_NATIVE09_'+key+'_BYTES',unsealed,flags=re.M)
        unsealed=re.sub('^'+key+'_SHA=.*$',key+'_SHA=REQUIRED_NATIVE09_'+key+'_SHA256',unsealed,flags=re.M)
    p=root/'unsealed.sh';p.write_text(unsealed)
    r=subprocess.run(['sh',p,'run','3','2026-12-19T02:08:47Z'],capture_output=True,text=True,timeout=5)
    assert r.returncode==2 and r.stderr=='NATIVE09_CONTROL_REFUSED unresolved_or_invalid_cpu_pins\n'
    done('unsealed-whole-script-before-hardware-access')
    # Every unresolved field must stop the complete dispatcher before even
    # its first external command, not merely before that control's execution.
    marker=root/'external-command-called'
    poison=root/'poison';poison.write_text('#!/bin/sh\n: > '+shlex.quote(str(marker))+'\nexit 91\n');poison.chmod(0o700)
    sealed=build_fixture(source).replace('B=/p0/busybox','B='+shlex.quote(str(poison)))
    sealed=sealed.replace('D=/run/p0/p1-native09-cpu-control-01','D='+shlex.quote(str(root/'must-not-create')))
    artifact_fields=[]
    for control,_ in controls:
        for suffix,value in [('BYTES','1'),('SHA','b'*64)]:
            field=control.upper()+'_'+suffix;artifact_fields.append(field)
            sealed=pin_fixture(sealed,field,value)
    build_fields=['SOURCE','SOURCE_TREE','BUILDER_COMMIT','BUILDER_SHA']
    for field in artifact_fields+build_fields:
        p=root/('unresolved-'+field+'.sh');p.write_text(pin_fixture(sealed,field,'REQUIRED_NATIVE09_'+field))
        r=subprocess.run(['sh',p,'run','3','2026-12-19T02:08:47Z'],capture_output=True,text=True,timeout=5)
        kind='cpu' if field in artifact_fields else 'build'
        assert r.returncode==2 and r.stderr=='NATIVE09_CONTROL_REFUSED unresolved_or_invalid_'+kind+'_pins\n',(field,r.stdout,r.stderr)
        assert not marker.exists() and not (root/'must-not-create').exists(),field
        done('unresolved-'+field+'-before-external-access')
    p=root/'sealed-bad-closure.sh';p.write_text(sealed)
    for raw,end in [('0',pin('S34_END')),('03',pin('S34_END')),('124',pin('S34_END')),('3','2026-12-19T02:08:48Z')]:
        r=subprocess.run(['sh',p,'run',raw,end],capture_output=True,text=True,timeout=5)
        assert r.returncode==2 and r.stderr=='NATIVE09_CONTROL_REFUSED s34_closure_pin\n',(raw,end,r.stderr)
        assert not marker.exists() and not (root/'must-not-create').exists()
        done('exact-closure-arguments-'+raw+'-'+end)
    validator='\n'.join(fn(n) for n in ('decimal','hex64','validate_cpu_pins'))+'\nvalidate_cpu_pins'
    for size,digest,rc in [('1','0'*64,0),('4194304','a'*64,0),('4194305','a'*64,1),('0','a'*64,1),('99999999999999999999','a'*64,1),('1','a'*63,1),('1','g'*64,1)]:
        run(validator,{'CPU_BYTES':size,'CPU_SHA':digest},rc);done('artifact-bound-'+size+'-'+digest[:2])
    mem=root/'meminfo';threshold=(512+128+104)*1024
    good=f'MemFree: {threshold} kB\nCmaFree: 524288 kB\nSwapTotal: 0 kB\n'
    for name,data,rc in [('exact',good,0),('below',good.replace(str(threshold),str(threshold-1)),3),('rss-no-credit',good.replace(str(threshold),str(threshold-1))+'RssAnon: 999999999 kB\n',3),('swap',good.replace('SwapTotal: 0','SwapTotal: 1'),2),('duplicate',good+'MemFree: 999999 kB\n',2),('missing',good.replace('CmaFree: 524288 kB\n',''),2)]:
        mem.write_text(data);r=run(fn('control_capacity')+'\ncontrol_capacity "$MEM"',{'MEM':str(mem)},rc)
        if rc in (0,3):
            d=json.loads(r.stdout);assert d['active_guest_credit_bytes']==0 and d['control_envelope_bytes']==104*1024**2 and d['host_reserve_bytes']==128*1024**2
        done('capacity-'+name)
    record=root/'result';record.mkdir()
    for control,lines in golden.items():
        complete='\n'.join(lines)+'\n'
        variants=[('exact',complete,'','0',0),('missing',complete.split('\n',1)[1],'','0',1),('duplicate',complete+lines[0]+'\n','','0',1),('substring','prefix '+complete,'','0',1),('extra',complete+'unexpected\n','','0',1),('status',complete,'','124',1),('stderr',complete,'failure\n','0',1)]
        if control=='dense':variants += [('overflow-published',complete.replace('"hits":0','"hits":1'),'','0',1),('missed-slot',complete.replace('"slots":1536','"slots":1535'),'','0',1)]
        if control=='lea':variants += [('missing-native',complete.replace(lines[1]+'\n',''),'','0',1),('missing-refusal',complete.replace(lines[2]+'\n',''),'','0',1),('wrong-count',complete.replace('cases=2361','cases=2360'),'','0',1),('wrong-fetch',complete.replace('fetch=45','fetch=44'),'','0',1),('host-oracle',complete.replace(lines[2],'LEA native AMD64 oracle cases=2361 refusal/length controls=7 PASS'),'','0',1),('duplicate-refusal',complete+lines[2]+'\n','','0',1)]
        for name,out,err,status,rc in variants:
            (record/'stdout').write_text(out);(record/'stderr').write_text(err)
            run(fn('control_success')+'\ncontrol_success',{'control':control,'record':str(record),'status':status},rc)
            done('result-'+control+'-'+name)
    # Run the actual identity predicate against synthetic files. Only owner/mount
    # checks and /proc location are replaced; no equipment is accessed.
    helper='\n'.join(fn(n) for n in ('decimal','value','sha','starttime'))+'\nprivate_dir() { [ -d "$1" ] && [ ! -L "$1" ]; }\nregular() { [ -f "$1" ] && [ ! -L "$1" ]; }'
    closure=fn('closed_s34').replace('"/proc/$owner"','"$PROC/$owner"')
    for mode in ['closed','wrong-pid-stat','linked-stat','wrong-start','wrong-raw','wrong-end','missing-completion','empty-completion','malformed-completion','contradictory-completion','wrong-marker','live-runner-pid','live-supervisor-pid','live-memory-observer.pid','live-launcher-pid']:
        d=root/mode;d.mkdir();s=d/'sample';s.mkdir();proc=d/'proc';proc.mkdir();binary=d/'binary';binary.write_bytes(b'original')
        vals={'host-boot-id':pin('BOOT'),'start.utc':'2026-12-18T23:36:13Z','runner-pid':pin('PID'),'supervisor-pid':'30715','memory-observer.pid':'31000','launcher-pid':'30600','raw-status':'3','end.utc':'2026-12-19T02:08:47Z','completion.json':'{"schema":"p1-s34-completion-v1","runner_raw_status":3,"guest_acceptance_claimed":false,"kde_claimed":false,"frame_evidence":"raw native-presenter producer/consumer lines in runner.log"}','supervisor.stdout':'S34_COMPLETE raw_status=3','runner-start.stat':pin('PID')+' (fixture) '+' '.join(['S']+['0']*18+[pin('START')]+['0']*3)}
        for k,v in vals.items():(s/k).write_text(v+'\n')
        if mode=='wrong-pid-stat':(s/'runner-start.stat').write_text(vals['runner-start.stat'].replace(pin('PID'),'123',1)+'\n')
        elif mode=='linked-stat':(s/'runner-start.stat').unlink();(s/'runner-start.stat').symlink_to(binary)
        elif mode=='wrong-start':(s/'runner-start.stat').write_text(vals['runner-start.stat'].replace(pin('START'),'999')+'\n')
        elif mode=='wrong-raw':(s/'raw-status').write_text('0\n')
        elif mode=='wrong-end':(s/'end.utc').write_text('2026-12-19T02:08:48Z\n')
        elif mode=='missing-completion':(s/'completion.json').unlink()
        elif mode=='empty-completion':(s/'completion.json').write_text('')
        elif mode=='malformed-completion':(s/'completion.json').write_text('not-json\n')
        elif mode=='contradictory-completion':(s/'completion.json').write_text(vals['completion.json'].replace('"runner_raw_status":3','"runner_raw_status":124').replace('"kde_claimed":false','"kde_claimed":true')+'\n')
        elif mode=='wrong-marker':(s/'supervisor.stdout').write_text('S34_COMPLETE raw_status=0\n')
        elif mode.startswith('live-'):(proc/vals[mode[5:]]).mkdir()
        env={n:pin(n) for n in ('PID','START','BOOT')};env.update(S34=str(s),S34_BINARY=str(binary),S34_SHA=hashlib.sha256(binary.read_bytes()).hexdigest(),S34_RAW='3',S34_END=vals['end.utc'],PROC=str(proc))
        run(helper+'\n'+closure+'\nclosed_s34',env,0 if mode=='closed' else 1);done('closure-'+mode)
    # Whole batch dispatch uses sealed shell fixtures and synthetic admission.
    # Actual target CPU, mounts and closure are NOT claimed by these controls.
    for scenario in ['complete','gp-fails','privileged_gp-fails','user_io-fails','lea-fails','priority-fails','reused-once']:
        d=root/('batch-'+scenario);d.mkdir();text=build_fixture(source).replace('B=/p0/busybox','B=/usr/bin/env').replace('D=/run/p0/p1-native09-cpu-control-01','D='+shlex.quote(str(d)))
        # Model the observed missing nice applet while running the real host
        # renice command against the dedicated shell. No parent is reniced.
        if scenario in ('complete','priority-fails'):
            helper=d/'busybox-without-nice';nice_marker=d/'nice-called';renice_marker=d/'renice-called'
            body='#!/bin/sh\ncase "$1" in\nnice) : > '+shlex.quote(str(nice_marker))+'; exit 127;;\nrenice) printf \'%s\\n\' "$@" > '+shlex.quote(str(renice_marker))+'; '
            body+=('exit 91' if scenario=='priority-fails' else ':')+';;\nesac\nexec /usr/bin/env "$@"\n'
            helper.write_text(body);helper.chmod(0o700)
            text=text.replace('B=/usr/bin/env','B='+shlex.quote(str(helper)))
        replacements={
            'host_identity':'host_identity() { return 0; }',
            'no_guest_process':'no_guest_process() { return 0; }',
            'closed_s34':"closed_s34() { printf 'closed synthetic\\n'; }",
            'regular':'regular() { [ -f "$1" ] && [ ! -L "$1" ]; }',
            'snapshot':'''snapshot() { printf 'MemFree: 1048576 kB\\nCmaFree: 524288 kB\\nSwapTotal: 0 kB\\n' > "$record/$1.meminfo"; }''',
        }
        for n,replacement in replacements.items():text=text.replace(fn(n),replacement)
        for control,name in controls:
            output='\n'.join(golden[control])+'\n';f=d/name
            body='#!/bin/sh\nprintf \'%s\' '+shlex.quote(output)+'\n'
            if scenario==control+'-fails':body+='exit 9\n'
            f.write_text(body);f.chmod(0o700);key=control.upper()
            text=re.sub('^'+key+'_BYTES=.*$',key+'_BYTES='+str(f.stat().st_size),text,flags=re.M)
            text=re.sub('^'+key+'_SHA=.*$',key+'_SHA='+hashlib.sha256(f.read_bytes()).hexdigest(),text,flags=re.M)
        if scenario=='reused-once':(d/'run-once').mkdir()
        script=d/'run.sh';script.write_text(text)
        result=subprocess.run(['sh',script,'run','3','2026-12-19T02:08:47Z'],capture_output=True,text=True,timeout=15)
        expected=0 if scenario=='complete' else 2 if scenario in ('reused-once','priority-fails') else 3
        assert result.returncode==expected,(scenario,result.stdout,result.stderr)
        passed=re.findall(r'^NATIVE09_CPU_CONTROL_PASS (\w+) record=',result.stdout,re.M)
        order=[control for control,_ in controls]
        if scenario=='complete':
            assert passed==order and result.stdout.count('NATIVE09_ALL_CPU_CONTROLS_PASS ')==1
            assert not nice_marker.exists() and renice_marker.read_text().splitlines()[:3]==['renice','19','-p']
        elif scenario.endswith('-fails') and scenario!='priority-fails':
            failed=scenario[:-6];assert failed+'_control_failed' in result.stderr
            assert passed==order[:order.index(failed)] and 'NATIVE09_ALL_CPU_CONTROLS_PASS' not in result.stdout
            attempts=list(d.glob('run-attempt-*'));assert len(attempts)==1
            for later in order[order.index(failed)+1:]:assert not (attempts[0]/later).exists()
            assert (attempts[0]/failed/'raw-status').read_text()=='9\n'
        elif scenario=='priority-fails':
            assert 'priority_setup' in result.stderr and not passed
            assert not nice_marker.exists() and renice_marker.is_file()
            attempts=list(d.glob('run-attempt-*'));assert len(attempts)==1
            assert not any((attempts[0]/control).exists() for control in order)
        else:
            assert 'run_reuse' in result.stderr and not passed
        assert (d/'run-once').is_dir()==(scenario!='priority-fails')
        done('whole-batch-'+scenario)
print(json.dumps({'schema':1,'passed':len(cases),'cases':cases,'script_sha256':hashlib.sha256(SCRIPT.read_bytes()).hexdigest(),'test_sha256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),'physical_execution':False,'cpu_execution':False,'scope':'Actual shell predicates and batch dispatch with synthetic closure/admission and sealed shell fixtures; no device, target CPU, mount or physical identity qualification.'},indent=2))
