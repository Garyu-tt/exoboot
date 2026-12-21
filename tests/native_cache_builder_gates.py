#!/usr/bin/env python3
"""Check the real builder's cache selection and fail-closed gate contract.

Make/QEMU are recorded stand-ins; no runtime or guest is executed. An optional
Skrillex checkout also permits a real host compile of the C layout assertions.
"""
import argparse
import ast
import contextlib
import hashlib
import io
import json
from pathlib import Path
import subprocess
import tempfile
from types import SimpleNamespace

if not __debug__:
    raise SystemExit('Cache builder controls require enabled assertions')

options=argparse.ArgumentParser(description=__doc__)
options.add_argument('--geometry-source',type=Path)
options.add_argument('--cc',default='cc')
args=options.parse_args()
SOURCE=Path(__file__).resolve().parents[1]/'tools/p1/build_integrated_native_runtime_v2.py'
tree=ast.parse(SOURCE.read_text())
names={'file_sha','native_cache_profile','require_cache_markers','require_density_records','qualify_dense_cache'}
functions=[node for node in tree.body if isinstance(node,ast.FunctionDef) and node.name in names]
assert len(functions)==len(names)
namespace={'json':json,'hashlib':hashlib,'Path':Path}
exec(compile(ast.Module(body=functions,type_ignores=[]),str(SOURCE),'exec'),namespace)
profile=namespace['native_cache_profile']
selector=next(node for node in tree.body if isinstance(node,ast.If) and
    isinstance(node.test,ast.Compare) and isinstance(node.test.left,ast.Attribute) and
    node.test.left.attr=='native_cache')
selector_code=compile(ast.Module(body=[selector],type_ignores=[]),str(SOURCE),'exec')
prefix_sources=next(ast.literal_eval(node.value) for node in tree.body
    if isinstance(node,ast.Assign) and isinstance(node.targets[0],ast.Name) and node.targets[0].id=='prefix_sources')
cpu_flags=next(ast.literal_eval(node.value) for node in ast.walk(tree)
    if isinstance(node,ast.Assign) and isinstance(node.targets[0],ast.Name) and
    node.targets[0].id=='cpu_flags' and isinstance(node.value,ast.List) and len(node.value.elts)==5)

# Use the builder's actual parser definitions, without its filesystem/build body.
parser_nodes=[node for node in tree.body if
    (isinstance(node,ast.Assign) and isinstance(node.targets[0],ast.Name) and node.targets[0].id=='parser') or
    (isinstance(node,ast.Expr) and isinstance(node.value,ast.Call) and isinstance(node.value.func,ast.Attribute) and
     isinstance(node.value.func.value,ast.Name) and node.value.func.value.id=='parser' and node.value.func.attr=='add_argument')]
parser_namespace={'argparse':argparse,'Path':Path,'__doc__':'builder argument controls'}
exec(compile(ast.Module(body=parser_nodes,type_ignores=[]),str(SOURCE),'exec'),parser_namespace)
parser=parser_namespace['parser']
required=['--source','source','--commit','a'*40,'--tree','b'*40,'--source-bundle','source.bundle',
          '--source-bundle-sha256','c'*64,'--output-dir','fresh-output']
results=[]
def passed(name):
    results.append(name)

assert parser.parse_args(required).native_cache=='direct'
for selection in ('direct','two-way','dense-two-way'):
    assert parser.parse_args([*required,'--native-cache',selection]).native_cache==selection
for selection in ('dense','unknown'):
    with contextlib.redirect_stderr(io.StringIO()):
        try:parser.parse_args([*required,'--native-cache',selection])
        except SystemExit as error:assert error.code==2
        else:raise AssertionError(selection)
passed('actual-parser-default-explicit-choices-and-refusals')
for selection,flags in [('direct',[]),('two-way',['-DSKR_X64_FIXED_CACHE_2WAY=1'])]:
    assert profile(selection)=={'profile':selection,'flags':flags,'slots':128,'arena_bytes':8388608,'slot_bytes':65536}
    namespace.update(args=SimpleNamespace(native_cache=selection),cache_identity=profile(selection))
    exec(selector_code,namespace)
    assert 'qualification' not in namespace['cache_identity']
passed('existing-profiles-exact-identity-and-no-density-gate')
dense=profile('dense-two-way')
assert dense['flags']==['-DSKR_X64_FIXED_CACHE_2WAY=1','-DSKR_X64_FIXED_CACHE_DENSE=1']
assert dense['arena_bytes']==8388608 and dense['slots']==1536 and dense['slot_bytes']==4096
assert dense['code_bytes']==dense['slots']*dense['slot_bytes']==dense['overflow_offset']
assert dense['overflow_offset']+dense['overflow_bytes']==dense['metadata_offset']
assert dense['metadata_bytes']==dense['slots']*dense['metadata_entry_bytes']
assert dense['metadata_offset']+dense['metadata_bytes']==dense['victim_offset']
assert dense['victim_bytes']==dense['sets']==dense['slots']//2
assert dense['victim_offset']+dense['victim_bytes']==dense['total_bytes']==8041216
assert dense['total_bytes']+dense['unused_bytes']==dense['arena_bytes'] and dense['overflow_cached'] is False
passed('dense-complete-disjoint-8MiB-identity')

outputs={
 'density-layout-wide':b'Fixed cache wide layout: 128 x 65536, unchanged 8 MiB: PASS\nFixed cache density host model wide: emitted-byte identity and capacity: PASS\n',
 'density-layout-dense':b'Fixed cache dense layout: 8041216 bytes total, 1536 x 4096, 65536 overflow, disjoint bounds: PASS\nFixed cache density host model dense: emitted-byte identity and capacity: PASS\n'}
for geometry,slots in [('wide',128),('dense',1536)]:
    lines=[f'Fixed cache density session {geometry}: ownership, invalid bases, reset, caller field mutation: PASS',
           json.dumps({'native_all_slots':geometry,'slots':slots,'hits':2*slots,'emitter_calls':slots,'syncs':slots}),
           json.dumps({'native_overflow':geometry,'retired':113,'blocks':8,'hits':0 if geometry=='dense' else 7,
                       'emitter_calls':16 if geometry=='dense' else 1,'syncs':8 if geometry=='dense' else 1,'code_bytes':5000}),
           f'Fixed cache density native {geometry}: capacity, overflow, sessions, reference equivalence: PASS']
    outputs['density-'+geometry]=('\n'.join(lines)+'\n').encode()
    outputs['density-'+geometry+'-regression']=b'self-modifying immediate PASS\n'
    outputs['density-'+geometry+'-prefix']=b'Fixed native cache prefix revalidation PASS\nPrefix: warm executable PTE alias revalidates ADD-to-AND A-bit mutation PASS\n'
    outputs['density-'+geometry+'-concurrent']=b'256 concurrent Native refusals + 256 Reference runs + lease reacquire PASS\n'
    outputs['density-'+geometry+'-bounds']=b'null, misaligned and 2 overflowing arena bases rejected before code execution\nvalid run after all rejections PASS\n32 cached hits without sync, simulated PE mismatch forces sync, 4 invalid hit requests refused\n'

with tempfile.TemporaryDirectory(prefix='cache-builder-gates-') as temporary:
    root=Path(temporary)
    calls=[];changed={};failure=None
    def run(name,argv,timeout=0):
        calls.append((name,list(argv),timeout))
        if name==failure:raise RuntimeError('recorded command refusal')
        if name=='build-native-cache-density':
            for binary in argv[-4:]:
                binary.parent.mkdir(parents=True,exist_ok=True)
                binary.write_bytes(b'CONTROL ONLY: not an executable')
            for library in ('libskrillex-x87-softfloat.a','libskrillex-softfloat.a'):
                (argv[-1].parent/library).write_bytes(b'CONTROL ONLY: not a library')
        elif name.startswith('build-'):
            Path(argv[-1]).write_bytes(b'CONTROL ONLY: not an executable')
        stdout=changed.get(name,outputs.get(name.removeprefix('native-cache-'),b''))
        return SimpleNamespace(stdout=stdout,stderr=b'',returncode=0)
    namespace.update(run=run,common=['make','-j2'],CC=Path('/controlled/aarch64-gcc'),
                     COMMIT='a'*40,TREE='b'*40,prefix_sources=prefix_sources)
    def attempt(name,flags=cpu_flags):
        out=root/name;out.mkdir()
        calls.clear()
        namespace.update(O=out,cpu_flags=flags,args=SimpleNamespace(native_cache='dense-two-way'),cache_identity=profile('dense-two-way'))
        exec(selector_code,namespace)
        return namespace['cache_identity']['qualification']

    for name,flags in [('experimental',cpu_flags),('conservative',[])]:
        receipt=attempt(name,flags)
        assert len(receipt['controls'])==12 and {item['name'] for item in receipt['controls']}==set(outputs)
        assert receipt['cpu_flags']==(flags or ['-DSKR_DIAGNOSTIC_TRACK_OS_XMM'])
        assert receipt['source_commit']=='a'*40 and receipt['source_tree']=='b'*40
        assert not any(receipt[key] for key in ('physical_execution','linux_boot','performance_claim','default_object_comparison_performed'))
        builds=[record for record in calls if record[0].startswith('build-')]
        executions=[record for record in calls if record[0].startswith('native-cache-')]
        assert len(builds)==10 and len(executions)==12
        assert all(argv[:3]==['qemu-aarch64','-cpu','cortex-a57'] and timeout==60 for _,argv,timeout in executions)
        make=next(argv for label,argv,_ in builds if label=='build-native-cache-density')
        assert 'STOCK_CPU_INIT_PROBE_FLAGS='+' '.join(receipt['cpu_flags']) in make
        assert any('BUILD_DIR='+str(root/name/'dense-cache-controls/make')==part for part in make)
        for label,argv,_ in builds:
            if label=='build-native-cache-density':continue
            assert '-UNDEBUG' in argv and '-mgeneral-regs-only' in argv and '-ffreestanding' in argv
            assert '-DSKR_X64_FIXED_CACHE_2WAY=1' in argv
            assert all(flag in argv for flag in receipt['cpu_flags'])
            assert ('-DSKR_X64_FIXED_CACHE_DENSE=1' in argv)==('-dense-' in label or label.endswith('-identity'))
            assert not any('OBSERVER' in str(argument) for argument in argv)
        assert len(receipt['layout_identity']['checked_fields'])==14
        passed(name+'-fresh-four-plus-eight-native-controls-and-library-profile')
        try:exec(selector_code,namespace)
        except ValueError:pass  # Existing qualification changes identity; never reuse it.
        else:raise AssertionError('qualified identity reused')
        namespace['cache_identity']=profile('dense-two-way')
        try:exec(selector_code,namespace)
        except FileExistsError:pass
        else:raise AssertionError('stale output reused')
    passed('no-qualification-or-directory-reuse')

    if args.geometry_source:
        source=args.geometry_source.resolve()
        layout=root/'experimental/dense-cache-controls/layout-identity.c'
        object_path=root/'actual-layout.o'
        command=[args.cc,'-std=c11','-Wall','-Wextra','-Werror','-Wpedantic','-I'+str(source/'include'),
                 '-I'+str(source/'source'),'-include',str(source/'tests/x64_native_fixed_cache_config.h'),
                 '-DSKR_X64_FIXED_CACHE_2WAY=1','-DSKR_X64_FIXED_CACHE_DENSE=1',*cpu_flags,'-c',str(layout),'-o',str(object_path)]
        subprocess.run(command,check=True,capture_output=True,timeout=30)
        wrong=root/'wrong-layout.c'
        wrong.write_text(layout.read_text().replace('== 6356992, "metadata_offset"','== 6356993, "metadata_offset"'))
        rejected=subprocess.run([str(wrong) if part==str(layout) else part for part in command],capture_output=True,timeout=30)
        assert rejected.returncode!=0 and b'metadata_offset' in rejected.stderr
        passed('actual-host-header-geometry-compile-and-wrong-offset-refusal')

    key='native-cache-density-dense'
    lines=outputs['density-dense'].splitlines()
    for label,changed_lines in [('missing-native',lines[:-1]),('duplicate-native',lines+[lines[-1]]),
                               ('substring-native',lines[:-1]+[b'prefix '+lines[-1]]),
                               ('missing-all-slots',[line for line in lines if b'native_all_slots' not in line]),
                               ('duplicate-all-slots',lines+[lines[1]]),
                               ('overflow-was-cached',[line.replace(b'"hits": 0',b'"hits": 7') for line in lines]),
                               ('wrong-slot-count',[line.replace(b'"slots": 1536',b'"slots": 128') for line in lines]),
                               ('overflow-over-limit',[line.replace(b'"code_bytes": 5000',b'"code_bytes": 65537') for line in lines])]:
        changed={key:b'\n'.join(changed_lines)+b'\n'}
        try:attempt(label)
        except RuntimeError:passed(label+'-refused')
        else:raise AssertionError(label)
    changed={'native-cache-density-layout-dense':outputs['density-layout-dense'].replace(b'8041216',b'8041224')}
    try:attempt('wrong-layout-marker')
    except RuntimeError:passed('wrong-layout-marker-refused')
    else:raise AssertionError('layout identity mismatch')
    changed={}
    for failure in ('build-native-cache-density-identity','build-native-cache-density',
                    'build-native-cache-density-dense-bounds','native-cache-density-dense-bounds'):
        try:attempt(failure)
        except RuntimeError:passed(failure+'-failure-propagates')
        else:raise AssertionError(failure)
        assert calls[-1][0]==failure

print(json.dumps({'schema':1,'passed':len(results),'results':results,
    'builder_sha256':hashlib.sha256(SOURCE.read_bytes()).hexdigest(),
    'scope':'Real parser/helper contract; recorded make/QEMU only, optional actual host C layout compile.',
    'host_geometry_compile':bool(args.geometry_source),'runtime_build_performed':False,
    'guest_or_physical_execution':False},indent=2))
