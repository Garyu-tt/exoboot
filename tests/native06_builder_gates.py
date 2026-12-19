#!/usr/bin/env python3
"""Exercise actual new builder helpers without building or executing guest code."""
import ast, hashlib, json, os, shlex, subprocess, tempfile
from pathlib import Path
from types import SimpleNamespace

ROOT=Path(__file__).resolve().parents[1]
SOURCE=ROOT/'tools/p1/build_integrated_native_runtime_v2.py'
tree=ast.parse(SOURCE.read_text())
functions=[node for node in tree.body if isinstance(node,ast.FunctionDef) and
    node.name in ('file_sha','qualify_full_profile_gate','qualify_amd64_divide_oracle','qualify_amd64_lea_oracle','write_qemu_wrapper')]
gate_loop=next(node for node in ast.walk(tree) if isinstance(node,ast.For) and
    isinstance(node.target,ast.Tuple) and [n.id for n in node.target.elts]==['name','binary_name','markers'])
gates=ast.literal_eval(gate_loop.iter)
expected_gates={'pf-continuation','user-general-protection','privileged-general-protection','divide-fault',
    'user-port-general-protection','lea-address','rep-movs-page','sse-address','tsc-clock','replay-host-clock','fault-report','code-fingerprint'}
actual_gates={name for name,_,_ in gates}
assert actual_gates==expected_gates,{'missing':sorted(expected_gates-actual_gates),'unexpected':sorted(actual_gates-expected_gates)}
assert len(functions)==5
cpu_node=next(node for node in ast.walk(tree) if isinstance(node,ast.Assign) and
    isinstance(node.targets[0],ast.Name) and node.targets[0].id=='cpu_flags' and
    isinstance(node.value,ast.List) and len(node.value.elts)==5)
cpu_flags=ast.literal_eval(cpu_node.value)
assert set(cpu_flags)=={'-DSKR_DIAGNOSTIC_TRACK_OS_XMM','-DSKR_DIAGNOSTIC_X87_SOFTFLOAT',
    '-DSKR_DIAGNOSTIC_SSE_SOFTFLOAT','-DSKR_DIAGNOSTIC_SSE_UNMASKED','-DSKR_DIAGNOSTIC_PROBE_AMD64_V1'}
pf=next(markers for name,_,markers in gates if name=='pf-continuation')
assert pf==[b'Page-fault continuation reference: recovery and precise retry guards PASS',
    b'Page-fault continuation native: recovery and precise retry guards PASS']
gp=next((binary,markers) for name,binary,markers in gates if name=='privileged-general-protection')
assert gp==('x64-privileged-gp',[
    b'CPL3 privileged reference: MOV CR/INVLPG #GP recovery, MSR controls, atomic refusal, fetch priority PASS',
    b'CPL3 privileged native: MOV CR/INVLPG #GP recovery, MSR controls, atomic refusal, fetch priority PASS'])
de=next((binary,markers) for name,binary,markers in gates if name=='divide-fault')
assert de==('x64-divide-fault',[
    b'DIV/IDIV #DE mode=0 cases=552: CPL0/CPL3 TSS IRET, precise frame, unchanged operands, PF priority PASS',
    b'DIV/IDIV #DE mode=1 cases=552: CPL0/CPL3 TSS IRET, precise frame, unchanged operands, PF priority PASS'])
user_io=next((binary,markers) for name,binary,markers in gates if name=='user-port-general-protection')
assert user_io==('x64-user-io',[
    b'IN/OUT diagnostic absent-map #GP mode=0 cases=228: precise IRET, no user port effects, present-map refusal, fetch priority, CPL0 PASS',
    b'IN/OUT diagnostic absent-map #GP mode=1 cases=228: precise IRET, no user port effects, present-map refusal, fetch priority, CPL0 PASS'])
lea=next((binary,markers) for name,binary,markers in gates if name=='lea-address')
assert lea==('x64-lea-address',[
    b'LEA address32/64 mode=0 cases=2361 fetch=45: widths16/32/64, aliases, REX/SIB/EIP, ignored segments, no memory effects PASS',
    b'LEA address32/64 mode=1 cases=2361 fetch=45: widths16/32/64, aliases, REX/SIB/EIP, ignored segments, no memory effects PASS',
    b'LEA refusal/length controls=7 PASS; native AMD64 oracle unavailable on this host'])
# The separate hardware port oracle requires an explicit deny-only preflight
# on a capable engineering host. Runtime builds execute synthetic guest I/O.
assert 'x64-user-io-native-oracle' not in SOURCE.read_text()
experimental=next(node for node in tree.body if isinstance(node,ast.If) and
    isinstance(node.test,ast.Compare) and isinstance(node.test.left,ast.Attribute) and
    node.test.left.attr=='cpu_profile' and ast.literal_eval(node.test.comparators[0])=='experimental-amd64-v1')
oracle_calls=[node for node in ast.walk(tree) if isinstance(node,ast.Call) and
    isinstance(node.func,ast.Name) and node.func.id=='qualify_amd64_divide_oracle']
assert len(oracle_calls)==1 and oracle_calls[0] in list(ast.walk(experimental))
lea_calls=[node for node in ast.walk(tree) if isinstance(node,ast.Call) and
    isinstance(node.func,ast.Name) and node.func.id=='qualify_amd64_lea_oracle']
assert len(lea_calls)==1 and lea_calls[0] in list(ast.walk(experimental))
results=[]
def passed(name):results.append({'case':name,'passed':True})
with tempfile.TemporaryDirectory(prefix='native06-gate-') as temporary:
    root=Path(temporary);make=root/'fresh make';(make/'aarch64').mkdir(parents=True)
    libraries=[make/'aarch64/libskrillex-x87-softfloat.a',make/'aarch64/libskrillex-softfloat.a']
    calls=[];stdout=b'';failure=None
    def run(name,args,expected=0,timeout=0):
        calls.append((name,args,expected,timeout))
        if failure and name.startswith(failure):raise RuntimeError('simulated command refusal')
        if name.startswith('build-'):Path(args[-1]).write_bytes(b'synthetic-control-not-an-ELF')
        return SimpleNamespace(stdout=stdout,stderr=b'',returncode=0)
    namespace={'hashlib':hashlib,'shlex':shlex,'run':run,'M':make,'common':['make','-j2'],
        'cpu_flags':cpu_flags,'cpu_libraries':libraries}
    exec(compile(ast.Module(body=functions,type_ignores=[]),str(SOURCE),'exec'),namespace)
    qualify=namespace['qualify_full_profile_gate']
    for name,binary,markers in gates:
        calls.clear();stdout=b'\n'.join(markers)+b'\n'
        receipt=qualify(name,binary,markers)
        assert len(calls)==2 and calls[0][3]==360 and calls[1][3]==120
        assert calls[0][1][2]=='CPPFLAGS=-Iinclude -UNDEBUG '+' '.join(cpu_flags)
        assert calls[0][1][3]=='LDFLAGS='+' '.join(str(p) for p in libraries)
        assert calls[1][1]==['qemu-aarch64','-cpu','cortex-a57',make/'aarch64'/binary]
        assert receipt['required_markers']==[m.decode() for m in markers]
        assert receipt['binary_sha256']==hashlib.sha256(b'synthetic-control-not-an-ELF').hexdigest()
        passed(name+'-exact-markers-profile-and-libraries')
        for index,marker in enumerate(markers):
            for kind in ('missing','duplicated','substring'):
                changed=list(markers)
                if kind=='missing':changed.pop(index)
                elif kind=='duplicated':changed.append(marker)
                else:changed[index]=b'prefix '+marker+b' suffix'
                stdout=b'\n'.join(changed)+b'\n'
                try:qualify(name,binary,markers)
                except RuntimeError:pass
                else:raise AssertionError((name,index,kind))
                passed(name+'-'+str(index)+'-'+kind)
    for failure in ('build-','experimental-'):
        calls.clear();stdout=b'\n'.join(pf)+b'\n'
        try:qualify('pf-continuation','x64-pf-continuation',pf)
        except RuntimeError:pass
        else:raise AssertionError(failure)
        assert len(calls)==(1 if failure=='build-' else 2)
        passed(failure+'failure-propagates')
    failure=None;stdout=b'Before-fix supervisor frame witness: normal second #PF delivered; copied-frame latch refusal reproduced\n'
    try:qualify('pf-continuation','x64-pf-continuation',pf)
    except RuntimeError:passed('before-fix-witness-is-not-qualification')
    else:raise AssertionError('old witness admitted')

    # The AMD64 oracle is a separate direct host execution; ARM markers or a
    # reference-only success cannot substitute for its real instruction oracle.
    oracle=b'Native AMD64 DIV/IDIV oracle: cases=80 faults=56 vector=0 error=0 preserved operands PASS'
    oracle_markers=[oracle,de[1][0]]
    host_calls=[];host_failure=None;host_stdout=b'\n'.join(oracle_markers)+b'\n'
    def host_run(name,args,expected=0,timeout=0):
        host_calls.append((name,args,expected,timeout))
        if name==host_failure:raise RuntimeError('simulated host command refusal')
        if name.startswith('build-'):
            for target in args:
                if isinstance(target,Path):
                    target.parent.mkdir(parents=True,exist_ok=True)
                    target.write_bytes(b'synthetic-host-artifact')
        return SimpleNamespace(stdout=host_stdout,stderr=b'',returncode=0)
    namespace.update(run=host_run,os=SimpleNamespace(uname=lambda:SimpleNamespace(machine='x86_64')))
    host_qualify=namespace['qualify_amd64_divide_oracle']
    def host_case(label):
        output=root/label;output.mkdir();namespace['O']=output;host_calls.clear()
        return output
    output=host_case('host-exact')
    receipt=host_qualify()
    host_dir=output/'host-divide-controls'
    host_libraries=[host_dir/'libskrillex-x87-softfloat.a',host_dir/'libskrillex-softfloat.a']
    host_binary=host_dir/'x64-divide-fault'
    assert [c[0] for c in host_calls]==['build-experimental-amd64-divide-libraries',
        'build-experimental-amd64-divide-oracle','experimental-amd64-divide-oracle']
    assert [c[3] for c in host_calls]==[360,360,120]
    for call in host_calls[:2]:
        argv=call[1]
        assert argv[:2]==['make','-j2'] and 'BUILD_DIR='+str(host_dir) in argv
        assert 'CC=/usr/bin/cc' in argv and 'CXX=/usr/bin/c++' in argv and 'AR=/usr/bin/ar' in argv
        assert 'CFLAGS=-O2' in argv and 'CXXFLAGS=-O2' in argv
        assert 'CPPFLAGS=-Iinclude -UNDEBUG '+' '.join(cpu_flags) in argv
        assert not any('aarch64' in str(a) or 'cortex' in str(a) or str(a).startswith('CROSS_') for a in argv)
    assert host_calls[0][1][-2:]==host_libraries
    assert host_calls[1][1][-2:]==['LDFLAGS='+' '.join(str(p) for p in host_libraries),host_binary]
    assert host_calls[2][1]==[host_binary]
    assert receipt['runner_mode']=='host-amd64-oracle-and-reference'
    assert receipt['required_markers']==[m.decode() for m in oracle_markers]
    assert receipt['cpu_flags']==cpu_flags and receipt['numeric_libraries']==[str(p) for p in host_libraries]
    assert receipt['binary_sha256']==hashlib.sha256(b'synthetic-host-artifact').hexdigest()
    passed('host-amd64-oracle-direct-execution-full-profile-and-fresh-libraries')
    for label,markers in [
        ('missing-oracle',[de[1][0]]),('missing-reference',[oracle]),
        ('duplicate-oracle',oracle_markers+[oracle]),('duplicate-reference',oracle_markers+[de[1][0]]),
        ('wrong-oracle-count',[oracle.replace(b'cases=80',b'cases=79'),de[1][0]]),
        ('oracle-substring',[b'prefix '+oracle+b' suffix',de[1][0]]),
        ('arm-markers-only',de[1])]:
        host_case(label);host_stdout=b'\n'.join(markers)+b'\n'
        try:host_qualify()
        except RuntimeError:pass
        else:raise AssertionError(label)
        passed('host-refuses-'+label)
    host_stdout=b'\n'.join(oracle_markers)+b'\n'
    for index,name in enumerate(['build-experimental-amd64-divide-libraries',
            'build-experimental-amd64-divide-oracle','experimental-amd64-divide-oracle']):
        host_case('failed-'+str(index));host_failure=name
        try:host_qualify()
        except RuntimeError:pass
        else:raise AssertionError(name)
        assert len(host_calls)==index+1
        passed(name+'-refusal-propagates')
    host_failure=None
    output=host_case('reused-host-output');(output/'host-divide-controls').mkdir()
    try:host_qualify()
    except FileExistsError:pass
    else:raise AssertionError('stale host output admitted')
    assert not host_calls
    passed('host-refuses-existing-output-before-build')
    output=host_case('wrong-host-architecture')
    namespace['os']=SimpleNamespace(uname=lambda:SimpleNamespace(machine='aarch64'))
    try:host_qualify()
    except RuntimeError:pass
    else:raise AssertionError('ARM host admitted as native AMD64 oracle')
    assert not host_calls and not (output/'host-divide-controls').exists()
    passed('host-refuses-non-amd64-before-build')

    # LEA shares only the freshly built host numeric libraries, then builds
    # and directly executes its own control. Missing native/reference output
    # or inconsistent precursor provenance must stop the builder.
    namespace['os']=SimpleNamespace(uname=lambda:SimpleNamespace(machine='x86_64'))
    lea_qualify=namespace['qualify_amd64_lea_oracle']
    lea_host_markers=[lea[1][0],b'LEA native AMD64 oracle cases=2361 refusal/length controls=7 PASS']
    def lea_case(label):
        global host_stdout
        output=host_case('lea-'+label);host_stdout=b'\n'.join(oracle_markers)+b'\n'
        gate=host_qualify();host_calls.clear();host_stdout=b'\n'.join(lea_host_markers)+b'\n'
        return output,gate
    output,gate=lea_case('exact');receipt=lea_qualify(gate)
    assert [c[0] for c in host_calls]==['build-experimental-amd64-lea-oracle','experimental-amd64-lea-oracle']
    assert [c[3] for c in host_calls]==[360,120]
    assert host_calls[1][1]==[output/'host-divide-controls/x64-lea-address']
    assert receipt['required_markers']==[m.decode() for m in lea_host_markers]
    assert receipt['numeric_libraries']==gate['numeric_libraries']
    assert set(receipt['numeric_library_sha256'])==set(gate['numeric_libraries'])
    assert all(v==hashlib.sha256(b'synthetic-host-artifact').hexdigest() for v in receipt['numeric_library_sha256'].values())
    passed('lea-native-host-exact-markers-and-qualified-fresh-libraries')
    for label,markers in [('missing-oracle',[lea_host_markers[0]]),
        ('missing-reference',[lea_host_markers[1]]),('duplicate-oracle',lea_host_markers+[lea_host_markers[1]]),
        ('substring',[lea_host_markers[0],b'prefix '+lea_host_markers[1]]),
        ('wrong-count',[lea_host_markers[0],lea_host_markers[1].replace(b'2361',b'2360')]),
        ('arm-only',lea[1])]:
        output,gate=lea_case(label);host_stdout=b'\n'.join(markers)+b'\n'
        try:lea_qualify(gate)
        except RuntimeError:pass
        else:raise AssertionError(label)
        passed('lea-host-refuses-'+label)
    for key,value in [('name','unqualified'),('cpu_flags',[]),('numeric_libraries',[])]:
        output,gate=lea_case('bad-'+key);gate[key]=value
        try:lea_qualify(gate)
        except RuntimeError:pass
        else:raise AssertionError(key)
        assert not host_calls
        passed('lea-host-refuses-precursor-'+key)
    output,gate=lea_case('stale-binary');(output/'host-divide-controls/x64-lea-address').write_bytes(b'stale')
    try:lea_qualify(gate)
    except RuntimeError:pass
    else:raise AssertionError('LEA stale binary accepted')
    assert not host_calls;passed('lea-host-refuses-existing-binary')
    output,gate=lea_case('missing-library');Path(gate['numeric_libraries'][0]).unlink()
    try:lea_qualify(gate)
    except FileNotFoundError:pass
    else:raise AssertionError('LEA missing native library accepted')
    assert not host_calls;passed('lea-host-refuses-missing-native-library')
    for index,name in enumerate(['build-experimental-amd64-lea-oracle','experimental-amd64-lea-oracle']):
        output,gate=lea_case('failure-'+str(index));host_failure=name
        try:lea_qualify(gate)
        except RuntimeError:pass
        else:raise AssertionError(name)
        assert len(host_calls)==index+1;host_failure=None
        passed(name+'-refusal-propagates')
    output,gate=lea_case('changed-library')
    def changing_host_run(name,args,expected=0,timeout=0):
        result=host_run(name,args,expected,timeout)
        if name=='experimental-amd64-lea-oracle':Path(gate['numeric_libraries'][0]).write_bytes(b'changed')
        return result
    namespace['run']=changing_host_run
    try:lea_qualify(gate)
    except RuntimeError:pass
    else:raise AssertionError('LEA library mutation accepted')
    namespace['run']=host_run;passed('lea-host-refuses-library-mutation')
    output,gate=lea_case('wrong-architecture')
    namespace['os']=SimpleNamespace(uname=lambda:SimpleNamespace(machine='aarch64'))
    try:lea_qualify(gate)
    except RuntimeError:pass
    else:raise AssertionError('LEA ARM host admitted')
    assert not host_calls;passed('lea-host-refuses-non-amd64-before-build')

    # Real shell wrapper forwarding, with metacharacters that must stay literal.
    # The stand-in merely prints argv; no QEMU or CPU binary is invoked.
    standin=root/"argument recorder ' with spaces"
    standin.write_text('#!/usr/bin/env python3\nimport json,sys\nprint(json.dumps(sys.argv[1:]))\n');standin.chmod(0o700)
    wrapper=root/'wrapper.sh';fixed=['--cpu','cortex-a57',"literal $(no_command) ' value"]
    namespace['write_qemu_wrapper'](wrapper,[standin,*fixed])
    forwarded=['kernel with spaces','literal $HOME','semi;colon','line\nbreak']
    actual=subprocess.run([wrapper,*forwarded],check=True,capture_output=True,text=True,timeout=5)
    assert json.loads(actual.stdout)==fixed+forwarded and wrapper.stat().st_mode&0o777==0o700
    passed('qemu-wrapper-exact-argv-and-private-mode')

print(json.dumps({'schema':1,'passed':len(results),'results':results,
    'builder_sha256':hashlib.sha256(SOURCE.read_bytes()).hexdigest(),
    'test_sha256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
    'scope':'Extracted real helpers and literal gate contract; mocked make/QEMU, actual wrapper argv only.',
    'runtime_build_performed':False,'guest_or_physical_execution':False},indent=2))
