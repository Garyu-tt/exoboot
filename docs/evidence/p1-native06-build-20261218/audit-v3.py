from pathlib import Path
import gzip, hashlib, json, os, shlex, struct, subprocess, tarfile

if not __debug__:
    raise RuntimeError('Audit requires enabled assertions')
B = Path(__file__).parent
O = B / 'build-01'
R = O / 'runtime'
COMMIT = '7ab2dba946c5c89ef3e161faefe6e0fb8d29e134'
TREE = 'e1fb77286f669dc231e791ead0aaff059b0da1b8'
NATIVE = 'c4e33f0a47824302d2964f69342825d50c8d4ec5356a8b9d5f1c0c7ac2e97ff0'
def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()
receipt = json.loads((O / 'bundle-receipt.json').read_text())
manifest = json.loads((R / 'MANIFEST.json').read_text())
archive = Path(receipt['archive'])
assert sha(archive) == receipt['sha256'] and archive.stat().st_size == receipt['bytes']
assert sha(R / 'MANIFEST.json') == receipt['manifest_sha256']
assert sha(R / 'bin/linux_direct16') == receipt['binary_sha256']
for value in [receipt, manifest]:
    assert value['skrillex_commit'] == COMMIT and value['skrillex_tree'] == TREE
    assert value['cpu_profile'] == 'experimental-amd64-v1'
    assert value['cpu_baseline_release_qualified'] is False
    assert value['native_cache'] == {'profile':'two-way','flags':['-DSKR_X64_FIXED_CACHE_2WAY=1'],
        'slots':128,'arena_bytes':8388608,'slot_bytes':65536}
    assert value['native_source_mode'] == 'explicit-archive'
    assert value['native_source_archive_sha256'] == NATIVE
    assert value['physical_execution'] is False
assert sha(R / 'source.bundle') == sha(B / 'source.bundle') == manifest['source_bundle_sha256']
assert sha(R / 'native-source.tgz') == NATIVE
assert sha(R / 'build_integrated_runtime.py') == '6ae5f2ff0acf353bd5a5b9d9f2d447c9776997d0fae802a125645e83821077be'
assert sha(R / 'native_source_archive.py') == '54185802ea7cb699ef1e7b36f3ff4956eb1fd4f201169d537011ad6afa2dea8a'
assert sha(B / 'native_source_archive.py') == '54185802ea7cb699ef1e7b36f3ff4956eb1fd4f201169d537011ad6afa2dea8a'
git = ['git','-c','safe.directory='+str(B/'source'),'-C',str(B/'source')]
assert subprocess.check_output(git+['rev-parse','HEAD'],text=True).strip() == COMMIT
assert subprocess.check_output(git+['rev-parse','HEAD^{tree}'],text=True).strip() == TREE
assert not subprocess.check_output(git+['status','--porcelain'],text=True).strip()
actual = {p.relative_to(R).as_posix():p for p in R.rglob('*') if p.is_file() and not p.is_symlink()}
links = {p.relative_to(R).as_posix():os.readlink(p) for p in R.rglob('*') if p.is_symlink()}
checks = {}
for line in (R/'SHA256SUMS').read_text().splitlines():
    digest, name = line.split('  ',1)
    assert name not in checks and name in actual
    checks[name] = digest
    assert sha(actual[name]) == digest, name
assert set(checks) == set(actual)-{'SHA256SUMS'}
with tarfile.open(archive, 'r:gz') as stream:
    members = stream.getmembers()
    assert len({m.name for m in members}) == len(members)
    regular = {m.name:m for m in members if m.isfile()}
    archived_links = {m.name:m.linkname for m in members if m.issym()}
    assert set(regular) == set(actual) and archived_links == links
    assert all(m.isfile() or m.issym() for m in members)
    for name, member in regular.items():
        assert member.size == actual[name].stat().st_size
        assert hashlib.sha256(stream.extractfile(member).read()).hexdigest() == sha(actual[name]), name
commands = json.loads((O/'commands.json').read_text())
named = {x['name']:x for x in commands}
assert len(named) == len(commands)
for item in commands:
    for channel in ['stdout','stderr']:
        assert sha(O/(item['name']+'.'+channel)) == item[channel+'_sha256']
required = ['original-stock-cpu-init-default','original-stock-cpu-init-probe',
            'experimental-msr-gp','experimental-sse-reciprocal','native-cache-prefix']
assert all(named[name]['exit_code'] == 0 for name in required)
for name in required[:2]:
    assert b'Original loader vendor/raw/active/ISA path: PASS' in (O/(name+'.stdout')).read_bytes().splitlines()
msr = (O/'experimental-msr-gp.stdout').read_bytes().splitlines()
marker = b'MSR #GP(0): 84 atomic refusals, 7 CPL0/CPL3 frame/IRET recoveries, widths and bounded nesting: PASS'
assert msr.count(marker) == 2
assert b'AMD64 system -> AArch64 -> guest WRMSR, SYSCALL and SYSRETQ: PASS' in msr
report = dict(verified=True, archive=str(archive), archive_bytes=archive.stat().st_size,
    regular_files=len(actual), symlinks=len(links), regular_file_bytes=sum(p.stat().st_size for p in actual.values()),
    archive_sha256=sha(archive), binary_sha256=sha(R/'bin/linux_direct16'), binary_bytes=(R/'bin/linux_direct16').stat().st_size,
    manifest_sha256=sha(R/'MANIFEST.json'), manifest_bytes=(R/'MANIFEST.json').stat().st_size,
    sums_sha256=sha(R/'SHA256SUMS'), sums_bytes=(R/'SHA256SUMS').stat().st_size,
    source_bundle_sha256=sha(B/'source.bundle'), source_bundle_bytes=(B/'source.bundle').stat().st_size,
    native_source_sha256=NATIVE, required_gates={name:named[name]['exit_code'] for name in required},
    command_count=len(commands), receipt=receipt, physical_execution=False)
report['archive_plus_regular_bytes'] = report['archive_bytes'] + report['regular_file_bytes']


# Independent manifest inventory, publication binding and per-command check.
assert manifest['commands'] == commands
files = {item['path']: item for item in manifest['files']}
assert len(files) == len(manifest['files'])
assert set(files) == (set(actual) | set(links)) - {'MANIFEST.json', 'SHA256SUMS'}
for name, item in files.items():
    path = R/name
    assert path.stat().st_size == item['bytes'] and sha(path) == item['sha256']
    if name in links:
        assert item['symlink_target'] == links[name]
        assert not Path(links[name]).is_absolute()
        assert path.resolve(strict=True).is_relative_to(R.resolve())
    else:
        assert 'symlink_target' not in item
from native_source_archive import read_native_archive, git_blob
payloads, source_manifest = read_native_archive((R/'native-source.tgz').read_bytes(), NATIVE)
assert source_manifest == manifest['exoboot_source']
assert source_manifest['commit'] == '88fe317ce0ca18b24fd23c41d4ed6b6f826d2ad3'
assert source_manifest['tree'] == 'de68f4ddf1d247732fe8788ccc8982fd61defae8'
comparison = json.loads((B/'native-published-comparison.json').read_text())
assert comparison['published_exoboot'] == '668d9dead2fadbdea3a206fd9b15a5b18c15f70d'
assert comparison['sealed_source_commit'] == source_manifest['commit']
assert comparison['sealed_source_tree'] == source_manifest['tree']
assert comparison['capture_enabled_during_build'] is False
assert len(comparison['files']) == 7
for item in source_manifest['files']:
    published = B/'published-native'/item['path']
    assert published.read_bytes() == payloads[item['path']]
    assert git_blob(published.read_bytes()) == item['git_blob']
    record = next(x for x in comparison['files'] if x['path'] == item['git_path'])
    assert record == {'path':item['git_path'],'bytes':item['bytes'],
        'sha256':item['sha256'],'git_blob':item['git_blob'],'matches_published':True}
assert (R/'native-source.tgz').stat().st_size == 13454
assert receipt['exoboot_commit'] == source_manifest['commit']
assert receipt['exoboot_tree'] == source_manifest['tree']
assert b'Legacy RCP/RSQRT: hardware=0 API=59160 guest=23664 faults=72 PASS' in (O/'experimental-sse-reciprocal.stdout').read_bytes().splitlines()
flags = ['-DSKR_DIAGNOSTIC_TRACK_OS_XMM','-DSKR_DIAGNOSTIC_X87_SOFTFLOAT',
    '-DSKR_DIAGNOSTIC_SSE_SOFTFLOAT','-DSKR_DIAGNOSTIC_SSE_UNMASKED',
    '-DSKR_DIAGNOSTIC_PROBE_AMD64_V1']
assert manifest['cpu_profile_flags'] == flags
for name in ('build-experimental-msr-gp','build-experimental-sse-reciprocal'):
    args = named[name]['argv']
    assert 'CPPFLAGS=-Iinclude -UNDEBUG '+' '.join(flags) in args
    assert any(x.startswith('LDFLAGS=') and 'libskrillex-x87-softfloat.a' in x and 'libskrillex-softfloat.a' in x for x in args)
assert not any(x.startswith(('CPPFLAGS=', 'LDFLAGS=')) for x in named['build-original-stock-cpu-init']['argv'])
assert 'REPLAY_CPU_FLAGS='+' '.join(flags+['-DSKR_X64_FIXED_CACHE_2WAY=1']) in named['build-integrated-runtime']['argv']
# Check nonzero CLI controls against the frozen builder's intentional statuses.
expected_nonzero = {
    'runtime-cli-help':2,
    'native-default-serial':3,'native-compressed-ro':3,'native-compressed-cow':3,
    'native-extended-budget':3,'native-refuse-implicit-budget':2,
    'native-refuse-unbound-output':2,'native-invalid-output-cleanup':2,
    'native-zstd-elf-normal':3,'native-zstd-elf-profile16':3,
    'native-refuse-missing-nokaslr':2,'native-refuse-truncated-zstd':2,
    'native-seed-record-normal':3,'native-seed-record-profile16':3,
    'native-zstd-seed-record-normal':3,'native-zstd-seed-record-profile16':3,
    'native-code-fingerprint-0':3,'native-code-fingerprint-1':3,
    'native-refuse-duplicate-fingerprint':2,
    'native-package-preflight-default':3,'native-package-preflight-host-seed':3,
}
expected_nonzero.update({'native-compressed-refusal-'+str(i):2 for i in range(6)})
expected_nonzero.update({'native-final-fault-'+layout+'-'+str(selected):3 for layout in ['normal','profile16'] for selected in [0,1]})
actual_nonzero = {x['name']:x['exit_code'] for x in commands if x['exit_code']}
assert actual_nonzero == expected_nonzero, (actual_nonzero, expected_nonzero)
assert manifest['compiler_sha256'] == '50d0961827e521a7c06d7794d4b15282559a117d365a149aaca5726917ab1603'
assert manifest['cxx_compiler_sha256'] == 'ceb85571c9e8f663044c52232059d1e0d32cbb0992e5d1651d0cfde2efc1e075'
assert sha(B/'build_driver.py') == '80b1c8ba6823905e6da9e2974fe20cb2826bc693baa6211c7d6378b905ed84fb'
assert manifest['guest_modified'] is False and manifest['donor_unchanged'] is True
page = 4096
rounded = lambda n: ((n+page-1)//page)*page
allocations = {name:rounded(item.size) for name,item in sorted(regular.items())}
allocation = {'page_bytes':page,'archive':rounded(archive.stat().st_size),
    'runtime_regular':sum(allocations.values()),'control_work_allowance':4*1024*1024,
    'limit':32*1024*1024,'extra_build_inputs':0}
allocation['total'] = allocation['archive']+allocation['runtime_regular']+allocation['control_work_allowance']
allocation['within_limit'] = allocation['total'] <= allocation['limit']
assert allocation['within_limit'], 'Runtime transfer exceeds the 32 MiB admission envelope'
report.update(runtime_file_allocations=allocations,transfer_allocation=allocation,
    native_published_comparison=comparison,command_statuses={x['name']:x['exit_code'] for x in commands},
    expected_nonzero_statuses=actual_nonzero,symlink_targets=links,
    raw_tar_members=[m.name for m in members],capture_enabled_during_build=False,
    cpu_flags_verified=True,native_reference_reciprocal_gate=True)
# New gates use an independent literal contract, not manifest-selected markers.
new_markers = {
 'pf-continuation': ['Page-fault continuation reference: recovery and precise retry guards PASS',
                     'Page-fault continuation native: recovery and precise retry guards PASS'],
 'sse-address': ['SSE address faults: native=0 atomic=2800 recovery=120 priority=160 PASS'],
 'tsc-clock': ['TSC clock reference: deterministic partition/wrap and precise provider controls PASS',
               'TSC clock native: deterministic partition/wrap and precise provider controls PASS'],
 'replay-host-clock': ['Host monotonic replay reference: 5 guest HLT/provider controls PASS',
                      'Host monotonic replay native: 5 guest HLT/provider controls PASS',
                      'Host monotonic replay: coherent clocks, TSC offset, bounded HLT, exact retirement, explicit failures: PASS'],
 'fault-report': ['Captured replay fault state, independent delivery record and status filtering: PASS'],
 'code-fingerprint': ['Code fingerprint: original ELF bytes, bounded executable window, no MMIO/A-D/state changes PASS'],
}
gate_targets = dict(zip(new_markers, ['x64-pf-continuation','x64-sse-address','x64-tsc-clock',
    'replay-host-clock','linux-replay-fault-report','linux-replay-code-fingerprint']))
extra_gates = {x['name']:x for x in manifest['continuation_gates']}
assert len(extra_gates) == len(manifest['continuation_gates'])
assert set(extra_gates) == set(new_markers)|{'host-clock-cli','integrated-final-fault'}
library_paths = [O/'make/aarch64/libskrillex-x87-softfloat.a',O/'make/aarch64/libskrillex-softfloat.a']
library_arg = 'LDFLAGS='+' '.join(str(p) for p in library_paths)
assert all(str(p) in named['build-experimental-cpu-libraries']['argv'] for p in library_paths)
assert all(not p.is_symlink() and p.resolve().is_relative_to(O.resolve()) for p in library_paths)
compiled_flags = {}
def actual_compile(name, output, *, test=True, cache=False):
    # A stale up-to-date target cannot demonstrate the current profile's layout.
    text = (O/(name+'.stdout')).read_text().replace('\\'+'\n',' ')
    candidates = []
    for line in text.splitlines():
        if line.startswith('/usr/bin/aarch64-linux-gnu-gcc ') and str(output) in line:
            words = shlex.split(line)
            if '-o' in words and words[words.index('-o')+1] == str(output):
                candidates.append(words)
    assert len(candidates) == 1, (name,len(candidates))
    words = candidates[0]
    assert all(flag in words for flag in flags)
    assert not any(word.startswith('-DSKR_DIAGNOSTIC_FIXED_CACHE') for word in words)
    if test:assert '-UNDEBUG' in words and '-DNDEBUG' not in words
    if cache:assert '-DSKR_X64_FIXED_CACHE_2WAY=1' in words
    assert all(str(path) in words for path in library_paths)
    compiled_flags[name] = {'full_profile':True,'two_way':cache,'assertions_enabled':test,
        'argument_count':len(words),'argv_sha256':hashlib.sha256(json.dumps(words).encode()).hexdigest()}
for name, markers in new_markers.items():
    build = named['build-experimental-'+name]
    test = named['experimental-'+name]
    assert build['exit_code'] == test['exit_code'] == 0
    assert 'CPPFLAGS=-Iinclude -UNDEBUG '+' '.join(flags) in build['argv']
    assert library_arg in build['argv']
    binary = O/'make/aarch64'/gate_targets[name]
    assert build['argv'][-1] == str(binary)
    assert test['argv'] == ['qemu-aarch64','-cpu','cortex-a57',str(binary)]
    lines = (O/('experimental-'+name+'.stdout')).read_bytes().splitlines()
    assert all(lines.count(marker.encode()) == 1 for marker in markers)
    item = extra_gates[name]
    assert item == {'name':name,'binary':str(binary),'binary_sha256':sha(binary),
        'required_markers':markers,'cpu_flags':flags,'numeric_libraries':[str(p) for p in library_paths]}
    actual_compile('build-experimental-'+name,binary)
    report['required_gates']['experimental-'+name] = 0
fixture = O/'make/aarch64/linux-replay-host-clock-test'
assert library_arg in named['build-experimental-host-clock-cli']['argv']
assert 'CPPFLAGS=-Iinclude -UNDEBUG '+' '.join(flags) in named['build-experimental-host-clock-cli']['argv']
actual_compile('build-experimental-host-clock-cli',fixture)
actual_compile('build-integrated-runtime',O/'make/aarch64/linux_direct16',test=False,cache=True)
clock_markers = ['Host monotonic CLI: opt-in/default, real guest I/O, bounded HLT, EINTR, timestamp/wait failures: PASS',
    'Host monotonic CLI runner mode=native: PASS']
assert named['experimental-host-clock-cli']['exit_code'] == 0
clock_lines = (O/'experimental-host-clock-cli.stdout').read_bytes().splitlines()
assert all(clock_lines.count(marker.encode()) == 1 for marker in clock_markers)
assert extra_gates['host-clock-cli'] == {'name':'host-clock-cli','runner_mode':'native',
    'fixture_binary':str(fixture),'fixture_binary_sha256':sha(fixture),
    'runtime_binary_sha256':sha(R/'bin/linux_direct16'),'required_markers':clock_markers}
wrapper_modes = {}
for label,expected_argv in [
    ('runtime',named['runtime-cli-help']['argv'][:-1]),
    ('fixture',['qemu-aarch64','-cpu','cortex-a57',str(fixture)])]:
    wrapper = O/('host-clock-'+label+'.sh')
    assert wrapper.read_text() == '#!/bin/sh\nexec '+shlex.join(expected_argv)+' "$@"\n'
    assert wrapper.is_file() and not wrapper.is_symlink() and os.access(wrapper,os.X_OK)
    # DrvFS reports 0777 here despite the builder's chmod(0700). Retain the
    # actual mode rather than treating that host projection as a CPU failure.
    wrapper_modes[label] = oct(wrapper.stat().st_mode & 0o777)
report['required_gates']['experimental-host-clock-cli'] = 0
prefixes = ['fault-cpu ','fault-controls ','fault-access ','fault-tables ',
    'fault-raw-last-interrupt ','fault-final-slice ']
for layout in ['normal','profile16']:
    for selected in [0,1]:
        name = 'native-final-fault-'+layout+'-'+str(selected)
        assert named[name]['exit_code'] == 3
        assert (O/(name+'.stdout')).read_bytes() == b'\x09\x20'
        stderr = (O/(name+'.stderr')).read_bytes()
        runtime_prefix = named['runtime-cli-help']['argv'][:-1]
        assert named[name]['argv'][:len(runtime_prefix)] == runtime_prefix
        expected_options = ['--rng-seed-host'] + (['--profile16'] if layout=='profile16' else []) + (['--code-fingerprint'] if selected else [])
        assert named[name]['argv'][len(runtime_prefix):] == [
            str(O/'synthetic-bzImage'),str(O/'synthetic-initrd'),
            '1536' if layout=='profile16' else '64','200','native'] + expected_options
        assert b'stop=guest interrupt or segment fault' in stderr
        assert all(sum(line.startswith(prefix.encode()) for line in stderr.splitlines()) == selected for prefix in prefixes)
        assert not any(word in stderr for word in [b'guest-gpr',b'guest-xmm',b'guest-read',b'guest-bytes=',b' rcx='])
        assert ('--code-fingerprint' in named[name]['argv']) == bool(selected)
        if selected:assert b'fault-controls cr2=0000400000000000' in stderr
        report['required_gates'][name] = 3
assert extra_gates['integrated-final-fault'] == {'name':'integrated-final-fault','runner_mode':'native',
    'ram_mib':[64,1536],'host_seed_enabled':True,'explicit_diagnostics':[False,True],
    'runtime_binary_sha256':sha(R/'bin/linux_direct16'),'fault_record_prefixes':prefixes}

for name in ['build-experimental-msr-gp','build-experimental-sse-reciprocal']:
    assert library_arg in named[name]['argv']
    actual_compile(name,Path(named[name]['argv'][-1]))
assert not any('SKR_DIAGNOSTIC_FIXED_CACHE' in arg
               for command in commands for arg in command['argv'])
assert sha(B/'build_runtime.py') == sha(R/'build_integrated_runtime.py')
assert sha(B/'native_source_archive.py') == sha(R/'native_source_archive.py')
exo = json.loads((B/'published-builder-commit.json').read_text())
assert exo['sha'] == '668d9dead2fadbdea3a206fd9b15a5b18c15f70d'
assert exo['tree']['sha'] == '78221d3dd9846ef51dbfda049d25bc91a2a15d58'
verified_inputs = json.loads((B/'verified-inputs.json').read_text())
assert verified_inputs['commit'] == COMMIT and verified_inputs['tree'] == TREE
assert verified_inputs['exoboot'] == exo['sha'] and verified_inputs['exoboot_tree'] == exo['tree']['sha']
assert verified_inputs['source_bundle_sha256'] == sha(B/'source.bundle')
for item in verified_inputs['files']:
    assert sha(Path(item['path'])) == item['sha256'] and Path(item['path']).stat().st_size == item['bytes']
# Inspect the qualified physical-control input without executing it.
pf = O/'make/aarch64/x64-pf-continuation';data = pf.read_bytes()
assert data[:6] == b'\x7fELF\x02\x01'
header = struct.unpack_from('<16sHHIQQQIHHHHHH',data)
assert header[1] == 2 and header[2] == 183 and header[9] == 56
segments = [struct.unpack_from('<IIQQQQQQ',data,header[5]+i*header[9]) for i in range(header[10])]
assert not any(p[0] in (2,3) for p in segments)
loads = [dict(flags=p[1],offset=p[2],vaddr=p[3],filesz=p[5],memsz=p[6],alignment=p[7]) for p in segments if p[0] == 1]
load_pages = sum(rounded(p['vaddr']+p['memsz'])-(p['vaddr']//4096*4096) for p in loads)
image_span = max(rounded(p['vaddr']+p['memsz']) for p in loads)-min(p['vaddr']//4096*4096 for p in loads)
assert sha(pf) == '18fa595cb78b014183ad7f7c635a12f7f2ef60bd5a9b541a9aa8172b65ce0a35'
assert len(data) == 992336
pf_input = {'path':str(pf),'bytes':len(data),'sha256':sha(pf),'static':True,
    'elf_type':2,'elf_machine':183,'load_segments':loads,'load_page_bytes':load_pages,
    'image_virtual_span_bytes':image_span,'file_page_bytes':rounded(len(data)),
    'source_commit':COMMIT,'source_tree':TREE,'full_profile':flags,
    'required_markers':new_markers['pf-continuation'],'physical_execution':False}
# Read the complete gzip stream to EOF, including the footer CRC.
untar_hash = hashlib.sha256();untar_bytes = 0
with gzip.open(archive,'rb') as stream:
    for block in iter(lambda:stream.read(65536),b''):
        untar_bytes += len(block);untar_hash.update(block)
assert sha(archive) == receipt['sha256']
report.update(continuation_gates_verified=extra_gates,actual_compilation_flags=compiled_flags,
    numerical_libraries=[{'path':str(p),'bytes':p.stat().st_size,'sha256':sha(p)} for p in library_paths],
    standalone_pf_control=pf_input,source_pair={'skrillex_commit':COMMIT,'skrillex_tree':TREE,
    'builder_commit':exo['sha'],'builder_tree':exo['tree']['sha'],
    'builder_sha256':sha(B/'build_runtime.py')},gzip_crc_verified=True,
    uncompressed_tar_bytes=untar_bytes,uncompressed_tar_sha256=untar_hash.hexdigest(),
    cache_observer_flag_supplied=False,wrapper_posix_modes=wrapper_modes,
    auditor_sha256=sha(Path(__file__)),auditor_file=Path(__file__).name)
with (B/'artifact-audit.json').open('x') as stream:
    stream.write(json.dumps(report,indent=2)+'\n')
    stream.flush();os.fsync(stream.fileno())
print(json.dumps({k:report[k] for k in (
    'verified','archive_bytes','archive_sha256','binary_bytes','binary_sha256',
    'manifest_bytes','manifest_sha256','sums_bytes','sums_sha256',
    'command_count','regular_files','symlinks','transfer_allocation','source_pair')}))
