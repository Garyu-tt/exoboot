#!/usr/bin/env python3
"""Exercise actual new builder helpers without building or executing guest code."""
import ast, hashlib, json, os, shlex, subprocess, tempfile
from pathlib import Path
from types import SimpleNamespace

ROOT=Path(__file__).resolve().parents[1]
SOURCE=ROOT/'tools/p1/build_integrated_native_runtime_v2.py'
tree=ast.parse(SOURCE.read_text())
functions=[node for node in tree.body if isinstance(node,ast.FunctionDef) and
    node.name in ('file_sha','qualify_full_profile_gate','write_qemu_wrapper')]
assert len(functions)==3
gate_loop=next(node for node in ast.walk(tree) if isinstance(node,ast.For) and
    isinstance(node.target,ast.Tuple) and [n.id for n in node.target.elts]==['name','binary_name','markers'])
gates=ast.literal_eval(gate_loop.iter)
assert {name for name,_,_ in gates}=={'pf-continuation','user-general-protection','rep-movs-page','sse-address','tsc-clock','replay-host-clock','fault-report','code-fingerprint'}
cpu_node=next(node for node in ast.walk(tree) if isinstance(node,ast.Assign) and
    isinstance(node.targets[0],ast.Name) and node.targets[0].id=='cpu_flags' and
    isinstance(node.value,ast.List) and len(node.value.elts)==5)
cpu_flags=ast.literal_eval(cpu_node.value)
assert set(cpu_flags)=={'-DSKR_DIAGNOSTIC_TRACK_OS_XMM','-DSKR_DIAGNOSTIC_X87_SOFTFLOAT',
    '-DSKR_DIAGNOSTIC_SSE_SOFTFLOAT','-DSKR_DIAGNOSTIC_SSE_UNMASKED','-DSKR_DIAGNOSTIC_PROBE_AMD64_V1'}
pf=next(markers for name,_,markers in gates if name=='pf-continuation')
assert pf==[b'Page-fault continuation reference: recovery and precise retry guards PASS',
    b'Page-fault continuation native: recovery and precise retry guards PASS']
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
