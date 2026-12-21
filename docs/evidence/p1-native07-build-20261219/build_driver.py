#!/usr/bin/env python3
"""One synchronous frozen laptop-WSL build; no target or USB access."""
from pathlib import Path
import subprocess, hashlib, json, os, time, resource

resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
if not __debug__:
    raise RuntimeError('Qualification driver requires enabled assertions')
os.environ.pop('EXO_NATIVE_CAPTURE_DIR', None)
os.environ.pop('PYTHONOPTIMIZE', None)
for variable in ('QEMU_LOG','QEMU_STRACE','LD_PRELOAD','LD_AUDIT','MAKEFLAGS','MFLAGS','GNUMAKEFLAGS','CPPFLAGS','CFLAGS','LDFLAGS'):
    os.environ.pop(variable,None)
os.setpriority(os.PRIO_PROCESS,0,19)
assert os.getpriority(os.PRIO_PROCESS,0)==19
B = Path('/mnt/c/Users/mIrbI/Documents/Exoboot-Skrillex-Continuation/cab492c50379/p0/p1-runtime-probe-643a-07')
COMMIT = '073ebcd63f26f1c82c0cc2b7b69019a3310ed28d'
TREE = 'a30ee877a1260f856f3a20c6cfbe0572084a8fba'
EXO = '4b5f7e9a59209e3c45c6eeb233474ebcb5ad8462'
EXO_TREE = '9fe2db53bf6564f86347ccb4f4d735b06c74deba'
NATIVE_SHA = 'c4e33f0a47824302d2964f69342825d50c8d4ec5356a8b9d5f1c0c7ac2e97ff0'
S = B / 'source'
assert B.is_dir() and not S.exists()
with (B / 'started.json').open('x') as stream:
    json.dump({'pid': os.getpid(), 'ppid': os.getppid(), 'commit': COMMIT,
               'tree': TREE, 'exoboot': EXO,
               'start_utc': time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()),
               'physical_execution': False,'nice':os.getpriority(os.PRIO_PROCESS,0),
               'boot_id':Path('/proc/sys/kernel/random/boot_id').read_text().strip(),
               'start_ticks':Path('/proc/self/stat').read_text().split(') ',1)[1].split()[19],
               'meminfo':Path('/proc/meminfo').read_text().splitlines()[:6]}, stream)

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def status(phase, state, rc=None):
    value = {'phase': phase, 'state': state, 'rc': rc, 'pid': os.getpid(),
             'utc': time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime())}
    temporary = B / 'status.json.partial'
    temporary.write_text(json.dumps(value) + '\n')
    temporary.replace(B / 'status.json')
    print(json.dumps(value), flush=True)

def run(name, args, timeout):
    status(name, 'running')
    try:
        with (B / (name + '.log')).open('xb') as stream:
            result = subprocess.run([str(x) for x in args], stdout=stream,
                                    stderr=subprocess.STDOUT, timeout=timeout)
    except BaseException:
        status(name, 'exception')
        raise
    status(name, 'finished', result.returncode)
    if result.returncode:
        raise SystemExit(result.returncode)

def git(*args):
    return subprocess.check_output(['git', '-c', 'safe.directory=' + str(S),
                                    '-C', str(S), *args], text=True).strip()

run('clone', ['git', 'clone', '--depth=1', '--single-branch', '--branch',
             'p1/native07-20261219-proshka',
             'https://github.com/Garyu-tt/skrillex.git', S], 600)
run('fetch-exact', ['git', '-c', 'safe.directory=' + str(S), '-C', S,
                    'fetch', '--depth=1', 'origin', COMMIT], 180)
run('checkout-exact', ['git', '-c', 'safe.directory=' + str(S), '-C', S,
                       'checkout', '--detach', COMMIT], 60)
assert git('rev-parse', 'HEAD') == COMMIT
assert git('rev-parse', 'HEAD^{tree}') == TREE and not git('status', '--porcelain')
bundle = B / 'source.bundle'
run('bundle', ['git', '-c', 'safe.directory=' + str(S), '-C', S,
              'bundle', 'create', bundle, 'HEAD'], 180)

run('bundle-verify', ['git','-c','safe.directory='+str(S),'-C',S,'bundle','verify',bundle],60)
exo_metadata = B / 'published-builder-commit.json'
run('exoboot-commit-download', ['curl', '--fail', '--location', '--max-time', '60',
    '-o', exo_metadata, 'https://api.github.com/repos/Garyu-tt/exoboot/git/commits/' + EXO], 90)
exo_record = json.loads(exo_metadata.read_text())
assert exo_record['sha'] == EXO and exo_record['tree']['sha'] == EXO_TREE

pins = [
    ('builder', 'tools/p1/build_integrated_native_runtime_v2.py', 'build_runtime.py',
     'd5130abe429cf73a78d1cffeec4d0bc1c77da55e92b5da874050e5725bae996d', None),
    ('source-helper', 'tools/p1/native_source_archive.py', 'native_source_archive.py',
     '54185802ea7cb699ef1e7b36f3ff4956eb1fd4f201169d537011ad6afa2dea8a', None),
    ('native-source', 'docs/evidence/p1-native-capture-integration-20261218/native-source.tgz',
     'native-source.tgz', NATIVE_SHA, 13454),
]
verified = []
for name, remote, local, digest, size in pins:
    path = B / local
    run(name + '-download', ['curl', '--fail', '--location', '--max-time', '60',
                            '-o', path, 'https://raw.githubusercontent.com/Garyu-tt/exoboot/'
                            + EXO + '/' + remote], 90)
    assert sha(path) == digest, name + ' digest mismatch'
    assert size is None or path.stat().st_size == size, name + ' size mismatch'
    verified.append({'name': name, 'repository_path': remote, 'path': str(path),
                     'sha256': digest, 'bytes': path.stat().st_size})
# Bind the immutable seven-file export to the separately published builder commit.
from native_source_archive import read_native_archive, git_blob
payloads, native_manifest = read_native_archive((B / 'native-source.tgz').read_bytes(), NATIVE_SHA)
assert native_manifest['commit'] == '88fe317ce0ca18b24fd23c41d4ed6b6f826d2ad3'
assert native_manifest['tree'] == 'de68f4ddf1d247732fe8788ccc8982fd61defae8'
published = B / 'published-native'
published.mkdir()
comparisons = []
for item in native_manifest['files']:
    name = item['path']
    path = published / name
    run('native-blob-' + name, ['curl', '--fail', '--location', '--max-time', '60',
        '-o', path, 'https://raw.githubusercontent.com/Garyu-tt/exoboot/' + EXO + '/' + item['git_path']], 90)
    data = path.read_bytes()
    assert data == payloads[name], name + ' published export mismatch'
    assert git_blob(data) == item['git_blob']
    comparisons.append({'path': item['git_path'], 'bytes': len(data),
        'sha256': sha(path), 'git_blob': item['git_blob'], 'matches_published': True})
(B / 'native-published-comparison.json').write_text(json.dumps({
    'published_exoboot': EXO, 'sealed_source_commit': native_manifest['commit'],
    'sealed_source_tree': native_manifest['tree'], 'files': comparisons,
    'capture_enabled_during_build': False}, indent=2) + '\n')

(B / 'verified-inputs.json').write_text(json.dumps({
    'commit': COMMIT, 'tree': TREE, 'exoboot': EXO, 'exoboot_tree': EXO_TREE, 'files': verified,
    'source_bundle_sha256': sha(bundle), 'source_bundle_bytes': bundle.stat().st_size
}, indent=2) + '\n')

run('runtime-build', ['python3', '-u', B / 'build_runtime.py', '--source', S,
    '--commit', COMMIT, '--tree', TREE, '--source-bundle', bundle,
    '--source-bundle-sha256', sha(bundle), '--output-dir', B / 'build-01',
    '--package', '--cpu-profile', 'experimental-amd64-v1', '--native-cache', 'dense-two-way',
    '--native-source-archive', B / 'native-source.tgz',
    '--native-source-sha256', NATIVE_SHA], 2400)
receipt = json.loads((B / 'build-01/bundle-receipt.json').read_text())
assert receipt['skrillex_commit'] == COMMIT and receipt['skrillex_tree'] == TREE
assert receipt['cpu_profile'] == 'experimental-amd64-v1'
assert receipt['cpu_baseline_release_qualified'] is False
assert receipt['native_cache']['profile'] == 'dense-two-way'
assert receipt['native_source_mode'] == 'explicit-archive'
assert receipt['native_source_archive_sha256'] == NATIVE_SHA
assert receipt['physical_execution'] is False
commands = {x['name']: x for x in json.loads((B / 'build-01/commands.json').read_text())}
for name in ['original-stock-cpu-init-default', 'original-stock-cpu-init-probe',
             'experimental-msr-gp', 'experimental-sse-reciprocal', 'native-cache-prefix']:
    assert commands[name]['exit_code'] == 0, name
lines = (B / 'build-01/experimental-msr-gp.stdout').read_bytes().splitlines()
marker = b'MSR #GP(0): 84 atomic refusals, 7 CPL0/CPL3 frame/IRET recoveries, widths and bounded nesting: PASS'
assert lines.count(marker) == 2
assert b'AMD64 system -> AArch64 -> guest WRMSR, SYSCALL and SYSRETQ: PASS' in lines
reciprocal = (B / 'build-01/experimental-sse-reciprocal.stdout').read_bytes().splitlines()
assert b'Legacy RCP/RSQRT: hardware=0 API=59160 guest=23664 faults=72 PASS' in reciprocal
manifest = json.loads((B / 'build-01/runtime/MANIFEST.json').read_text())
new_names = ['pf-continuation','user-general-protection','rep-movs-page','sse-address','tsc-clock','replay-host-clock','fault-report','code-fingerprint']
for name in new_names + ['host-clock-cli']:
    assert commands['experimental-'+name]['exit_code'] == 0, name
for layout in ['normal','profile16']:
    for selected in [0,1]:
        assert commands['native-final-fault-'+layout+'-'+str(selected)]['exit_code'] == 3
new_receipts = {x['name']:x for x in manifest['continuation_gates']}
assert set(new_receipts) == set(new_names + ['host-clock-cli','integrated-final-fault'])
for name in new_names:
    gate = new_receipts[name]
    lines = (B / ('build-01/experimental-'+name+'.stdout')).read_bytes().splitlines()
    assert all(lines.count(marker.encode('ascii')) == 1 for marker in gate['required_markers'])
    assert sha(Path(gate['binary'])) == gate['binary_sha256']
cache=manifest['native_cache']
assert cache==receipt['native_cache']
assert cache['slots']==1536 and cache['slot_bytes']==4096 and cache['arena_bytes']==8388608
assert cache['total_bytes']==8041216 and cache['metadata_entry_bytes']==1096
qualification=cache['qualification']
assert qualification['source_commit']==COMMIT and qualification['source_tree']==TREE
assert len(qualification['controls'])==12 and len(qualification['layout_identity']['checked_fields'])==14
for gate in qualification['controls']:
    name='native-cache-'+gate['name']
    assert commands[name]['exit_code']==0
    lines=(B/('build-01/'+name+'.stdout')).read_bytes().splitlines()
    assert all(lines.count(marker.encode('ascii'))==1 for marker in gate['required_markers'])
    assert sha(Path(gate['binary']))==gate['binary_sha256']
for library in qualification['numeric_libraries']:
    assert sha(Path(library['path']))==library['sha256']
assert not any('OBSERVER' in part or 'SKR_DIAGNOSTIC_FIXED_CACHE' in part
               for command in commands.values() for part in command['argv'])
assert git('rev-parse', 'HEAD') == COMMIT and git('rev-parse','HEAD^{tree}')==TREE and not git('status', '--porcelain')
print(json.dumps(receipt), flush=True)
status('complete', 'finished', 0)
