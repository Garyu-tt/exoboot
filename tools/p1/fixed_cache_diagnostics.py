#!/usr/bin/env python3
"""Opt-in dense-cache v2 gates and an additional, fail-closed ABI audit.

This does not replace the integrated artifact audit or qualify a guest boot.
The ordinary native09 build and its historical evidence remain separate.
"""
from pathlib import Path
import argparse
import hashlib
import json
import os
import re
import shlex
import struct
import subprocess
import sys

MACRO = 'SKR_DIAGNOSTIC_FIXED_CACHE'
FLAG = '-D' + MACRO + '=1'
INSTALLED_FLAG = '-DSKR_REPLAY_INSTALLED1280=1'
INSTALLED1216_FLAG = '-DSKR_REPLAY_INSTALLED1216=1'
INSTALLED_SHARED = 'tools/linux/replay_installed.h'
INSTALLED_C = 'tools/linux/replay_installed1280.c'
VERSION = 2
FIELDS = '''lookups hit_prefix hit_full misses
miss_empty miss_pc miss_span miss_budget miss_system miss_bytes
prefix_skip_key prefix_skip_tail prefix_probes prefix_matches prefix_short prefix_changed
full_fetches full_fetch_short fetch_ad_commits fetch_ad_retries lift_attempts lift_failures
emit_attempts emit_success emit_failures emitter_calls overflow_retries overflow_executions'''.split()
CPU_FLAGS = ['-DSKR_DIAGNOSTIC_' + name for name in
             ('TRACK_OS_XMM', 'X87_SOFTFLOAT', 'SSE_SOFTFLOAT', 'SSE_UNMASKED', 'PROBE_AMD64_V1')]
CACHE_FLAGS = ['-DSKR_X64_FIXED_CACHE_2WAY=1', '-DSKR_X64_FIXED_CACHE_DENSE=1']
ABI_SOURCES = ['source/x64_run.c', 'tools/linux/replay_system.c', 'tools/linux/replay.c']
CORE_SOURCES = ['source/usir.c', 'source/block_cache.c', 'source/x64_lift.c', 'source/x64_run.c',
                'source/machine.c', 'source/x64_mmu.c', 'source/x64_lapic.c', 'source/x64_interrupt.c',
                'source/x64_syscall.c', 'source/x64_cpuid.c', 'source/aarch64_emit.c', 'source/native_code.c']
SOURCE_PATHS = ['include/skrillex/x64_fixed_cache_stats.h', 'include/skrillex/x64_run.h',
                'source/x64_native_fixed_cache.h', 'source/x64_native_fixed_cache_dense.h',
                *ABI_SOURCES, 'tools/linux/replay_stats.h', 'tools/linux/replay_system.h',
                'tests/x64_dense_cache_stats.c', 'tests/x64_native_fixed_cache_diagnostics.c',
                'tests/linux_replay_stats_cli.py', 'tests/linux_replay_cli.py']
NUMERIC_MARKER = b'Dense statistics: 3 independent units, aggregate, UINT64 saturation and sticky overflow PASS'
NATIVE_MARKERS = [
    b'Fixed-cache observations: native/reference state, faults and memory parity PASS',
    b'Dense observer: exact-fit, uncached overflow, refusal and regeneration parity PASS',
    b'dense-boundary bytes=4096 emitter_calls=1 byte-parity=PASS',
    b'dense-boundary bytes=4112 emitter_calls=2 byte-parity=PASS',
    b'dense-refusal bytes=74072 emitter_calls=1 unchanged-arena=PASS',
    b'case=overflow-retry-refusal retired=0 parity=PASS',
    b'case=overflow-invocation-refusal retired=0 parity=PASS',
]
OBJECT_NAMES = ['nvgldemo_' + name for name in
                ('main', 'parse', 'shader', 'math', 'texture', 'socket', 'os_posix',
                 'preswap', 'cqueue', 'win_egldevice')]
OBJECT_NAMES += ['native-output-device', 'native-virgl-presenter', 'native-presenter-geometry',
                 'replay-native-output', 'replay_net']
CLI_OPTIONS = {
    'plain': ['--progress=1'],
    'progress': ['--progress=1', '--runtime-stats'],
    'final': ['--runtime-stats'],
    'seeded': ['--runtime-stats', '--rng-seed-host'],
    'duplicate': ['--runtime-stats', '--runtime-stats'],
    'invalid': ['--runtime-stats=1'],
}
UINT64_MAX = (1 << 64) - 1


def need(condition, message):
    if not condition:
        raise RuntimeError('fixed-cache diagnostics: ' + message)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def file_sha(path):
    with Path(path).open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def source_seals(source):
    source = Path(source)
    header = (source / SOURCE_PATHS[0]).read_text()
    need(re.findall(r'X\((\w+)\)', header) == FIELDS, 'source counter schema differs from version 2')
    return {path: file_sha(source / path) for path in SOURCE_PATHS}


# The GPU extension adds a private device counter and a conditional API.
# Both native adapters include virtio_gpu.h via native-virgl-presenter.h.
SUBMIT_MACRO = 'SKR_DIAGNOSTIC_GPU_SUBMITS'
SUBMIT_FLAG = '-D' + SUBMIT_MACRO + '=1'
SUBMIT_FEATURE = 'optional-gpu-submit-stats-v1'
SUBMIT_SOURCES = ['source/virtio_gpu.c', 'tools/linux/replay.c', 'tools/linux/replay_gpu.c',
                  'tools/virgl/egl_device.c', 'tools/virgl/virtio_gpu_virgl.c']
SUBMIT_OBJECTS = ('native-virgl-presenter', 'replay-native-output')
SUBMIT_HEADERS = ['include/skrillex/virtio_gpu.h', 'tools/virgl/virtio_gpu_virgl.h']
SUBMIT_TEST = ['tests/virtio_gpu_regression.c', 'source/virtio_gpu.c', 'source/virtio_mmio.c',
               'source/virtio_block.c', 'source/virtio_split.c', 'source/machine.c']
SUBMIT_FILES = sorted(set(SUBMIT_SOURCES + SUBMIT_HEADERS + SUBMIT_TEST + [
    'tests/virtio_gpu_fixture.h', 'tools/linux/replay_gpu.h', 'tools/virgl/egl_device.h',
    'tests/x64_native_fixed_cache_config.h']))
SUBMIT_MARKER = b'virtio-gpu: successful SUBMIT_3D counts, bytes, reset, isolation and failure exclusion PASS\n'
SUBMIT_END = b'virtio-gpu regression: PASS (contract double; no physical/guest rendering claim)\n'
SUBMIT_PREFIX = b'gpu-submit-stats version=1 final='


def submit_macro(words, enabled):
    need(type(enabled) is bool and [w for w in words if SUBMIT_MACRO in w] ==
         ([SUBMIT_FLAG] if enabled else []), 'noncanonical or mixed GPU submit macro')


def submit_commands(output, compiler, binary):
    plan = {}
    for case in ('off', 'on'):
        path = str(output / ('gpu-submit-' + case))
        plan['build-gpu-submit-' + case] = [str(compiler), '-Iinclude', '-O2', '-mcpu=cortex-a57',
            '-mno-outline-atomics', '-std=c11', '-Wall', '-Wextra', '-Werror', '-Wpedantic',
            '-UNDEBUG', '-static', *([SUBMIT_FLAG] if case == 'on' else []), *SUBMIT_TEST, '-o', path]
        plan['gpu-submit-' + case] = ['qemu-aarch64', '-cpu', 'cortex-a57', path]
    plan['gpu-submit-symbols'] = ['aarch64-linux-gnu-readelf', '-Ws', str(binary)]
    return plan


def submit_sources(source):
    need(all((source / name).is_file() and not (source / name).is_symlink() for name in SUBMIT_FILES),
         'GPU submit source missing or symlinked')
    return {name: file_sha(source / name) for name in SUBMIT_FILES}


def submit_controls(output, source, compiler, binary, commands):
    plan = submit_commands(output, compiler, binary)
    records, read = record_outputs(output, commands)
    need({k for k in records if 'gpu-submit-' in k} == set(plan), 'GPU submit control inventory')
    results = {}
    for name, argv in plan.items():
        result = read(name)
        need(result.args == argv and records[name]['cwd'] == str(source) and not result.stderr,
             'GPU submit control command, source or stderr differs')
        results[name] = result.stdout
    off, on = results['gpu-submit-off'], results['gpu-submit-on']
    need(off.endswith(SUBMIT_END) and off.count(SUBMIT_END) == 1 and SUBMIT_MARKER not in off
         and on == SUBMIT_MARKER + off and len(off.splitlines()) == 8
         and digest(off) == '537ef667c3c2b675b9d41f5be843eef47816653b6ff088ef6723cfe9948bc6bc'
         and digest(on) == 'bfbffde363c2b7c35d11eb6bed930846c5f164818176f595560dc06ffb1a5b57',
         'GPU submit control marker or off/on parity')
    need(read('native-virtio-gpu').stdout == off, 'GPU command double differs from ordinary gate')
    symbols = results['gpu-submit-symbols']
    need(len(re.findall(rb'(?m)^\s*[0-9]+:\s*[0-9a-fA-F]+\s+[1-9][0-9]*\s+FUNC\s+GLOBAL\s+'
                        rb'DEFAULT\s+[0-9]+\s+skr_virtio_gpu_submit_stats$', symbols)) == 1,
         'runtime submit function missing or ambiguous')
    elf = binary.read_bytes()
    need(elf.count(SUBMIT_PREFIX) == 1 and b'skr_virtio_gpu_submit_stats\0' in elf
         and b'gpu-backing-stats ' not in elf, 'runtime submit record missing or unrelated diagnostic')
    hashes = {k: file_sha(output / ('gpu-submit-' + k)) for k in ('off', 'on')}
    need(hashes['off'] != hashes['on'], 'identical GPU control binaries')
    return {'schema': 'p1-gpu-submit-stats-v1', 'version': 1, 'enabled': True, 'macro': SUBMIT_FLAG,
            'fields': ['final', 'retired', 'calls', 'completed', 'nonempty', 'payload-bytes', 'resets', 'overflow'],
            'source_files': submit_sources(source), 'adapter_objects': list(SUBMIT_OBJECTS),
            'runtime_binary_sha256': digest(elf), 'control_binaries': hashes,
            'control_stdout_sha256': {'off': digest(off), 'on': digest(on)},
            'control_marker': SUBMIT_MARKER.decode().rstrip(), 'control_count': len(plan),
            'scope': 'completed SUBMIT_3D requests, no draw, process, display or acceleration attribution',
            'physical_execution': False, 'guest_rendering_verified': False}


def build_submit_controls(run, output, source, compiler, binary, commands):
    before = submit_sources(source)
    for name, argv in submit_commands(output, compiler, binary).items():
        run(name, argv, timeout=120)
    report = submit_controls(output, source, compiler, binary, commands)
    need(report['source_files'] == before, 'GPU submit sources changed during controls')
    return report


def same_json(a, b):
    # Reject integer/boolean substitutions and lost or invented keys.
    return json.dumps(a, sort_keys=True, allow_nan=False) == json.dumps(b, sort_keys=True, allow_nan=False)


def load_record(path):
    def pairs(items):
        need(len(dict(items)) == len(items), 'duplicate metadata key')
        return dict(items)
    return json.loads(path.read_bytes(), object_pairs_hook=pairs)


def installed_binding(m, metadata, report, package):
    """Cross-check selected adapter, feature and control in a completed receipt."""
    fields = installed_fields(metadata)
    name, _ = installed_profile('installed1280_sources' in fields, 'installed1216_sources' in fields)
    need(name and set(fields) == {name + '_sources'} and
         same_json(installed_fields(report['expanded_compile']), fields), 'installed audit selection')
    sources = fields[name + '_sources']
    need(isinstance(sources, dict), 'installed source table')
    legacy = name == 'installed1280' and INSTALLED_SHARED not in sources
    expected = {INSTALLED_C, 'tools/linux/replay_' + name + '.h'}
    if not legacy:
        expected.add(INSTALLED_SHARED)
    need(set(sources) == expected, 'installed source inventory')
    selected = {'with_' + name: True}
    if package:
        need(same_json(installed_fields(m['build_arguments']), selected)
             and [f for f in m['features_compiled'] if f.startswith('optional-hosted-installed')] ==
             ['optional-hosted-' + name], 'installed package feature selection')
    elif name == 'installed1216' or 'with_' + name in m:
        fields.update(selected)
    control = name + '_control'
    if control in m or not legacy or any(c['name'].startswith('native-installed') for c in m['commands']):
        trial = m.get(control)
        size = int(name[-4:])
        initrd = '49f01000' if size == 1216 else '4df01000'
        layout = (f'hosted-layout={name} installer-capable=0 ram-mib={size} mapped={size << 20} '
                  f'e820-ram={(size << 20) - 0x60000} kernel=[1-9][0-9]* initrd=38792704 initrd-at={initrd}')
        need(isinstance(trial, dict) and isinstance(trial.get('layout'), str)
             and re.fullmatch(layout, trial['layout']) and type(trial.get('cow_bytes')) is int
             and 0 < trial['cow_bytes'] <= 128 * 1024**2
             and trial.get('synthetic_initrd_sha256') == 'a6a4bf314d4045fccc4fae1ac17505f041918bfa6b1f53cca04c20f4fe6af351'
             and all(trial.get(k) is False for k in ('gpu_opened', 'whole_guest_boot', 'physical_execution')),
             'installed synthetic control')
        fields[control] = trial
    need(same_json(installed_fields(m), fields), 'installed receipt identity')
    return selected


def audit_submit_binding(output, metadata, report, *, package):
    """Bind the additional ABI report to the selected final/qualification record."""
    output = Path(output)
    root = output / 'runtime'
    need(type(package) is bool and (root / 'MANIFEST.json').is_file() == package and
         (output / 'bundle-receipt.json').is_file() == package and
         (output / 'qualification-receipt.json').is_file() != package, 'ambiguous GPU submit receipts')
    need(same_json(metadata, load_record(output / 'fixed-cache-diagnostics.json'))
         and same_json(report, metadata['audit'])
         and same_json(report, load_record(output / 'fixed-cache-diagnostics-audit.json'))
         and same_json(report['expanded_compile']['gpu_submits'], metadata['gpu_submits']),
         'detached GPU submit audit')
    manifest_path = root / 'MANIFEST.json' if package else output / 'qualification-receipt.json'
    m = load_record(manifest_path)
    selected = installed_binding(m, metadata, report, package)
    need(m['cpu_profile'] == 'experimental-amd64-v1' and m['native_cache']['profile'] == 'dense-two-way'
         and same_json(m['fixed_cache_diagnostics'], metadata)
         and m['physical_execution'] is False
         and digest(json.dumps(m['commands'], sort_keys=True).encode()) == report['commands_sha256'],
         'GPU submit profile or command provenance mismatch')
    key = 'skrillex_' if package else 'source_'
    need(m[key+'commit'] == report['source_commit'] and m[key+'tree'] == report['source_tree'],
         'GPU submit source identity mismatch')
    receipt = load_record(output / 'bundle-receipt.json') if package else m
    need(receipt['with_gpu_submits'] is True and receipt['binary_sha256'] ==
         metadata['gpu_submits']['runtime_binary_sha256'] == report['runtime_binary_sha256'] ==
         file_sha(root / 'bin/linux_direct16'),
         'GPU submit runtime binding')
    if package:
        args = m['build_arguments']
        need(m['schema'] == 'p1-integrated-native-runtime-v2' and same_json(installed_fields(receipt), selected)
             and receipt['manifest_sha256'] == file_sha(manifest_path)
             and args['cpu_profile'] == m['cpu_profile'] and args['native_cache'] == m['native_cache']['profile']
             and all(args[k] is True for k in ('with_gpu_submits', 'fixed_cache_diagnostics'))
             and all(m['features_compiled'].count(k) == 1 for k in
                     (SUBMIT_FEATURE, 'optional-fixed-cache-diagnostics-v2')),
             'GPU submit package selection or manifest digest mismatch')
        need(same_json(load_record(root / 'fixed-cache-diagnostics-audit.json'), report),
             'GPU submit packaged audit differs')
        for path in ('bin/linux_direct16', 'fixed-cache-diagnostics-audit.json'):
            need([e['sha256'] for e in m['files'] if e['path'] == path] == [file_sha(root/path)],
                 'GPU submit packaged file identity')
    else:
        need(m['package_created'] is False and m['pass'] is True, 'GPU submit qualification receipt')


def control_outputs(numeric, off, on):
    need(numeric.stdout.splitlines() == [NUMERIC_MARKER] and not numeric.stderr,
         'numeric control must report exactly three new counter units')
    need(off.stdout == on.stdout and off.stderr == on.stderr,
         'macro-off/on control output or sync observations differ')
    syncs = on.stderr.splitlines()
    need(syncs and re.fullmatch(rb'native replay total syncs=(0|[1-9][0-9]*)', syncs[-1]) is not None,
         'missing final native arena sync report')
    need(all(re.fullmatch(rb'native syncs=[1-9][0-9]* last_size=[1-9][0-9]*', line) for line in syncs[:-1]),
         'unexpected native arena stderr')
    lines = on.stdout.splitlines()
    for marker in NATIVE_MARKERS:
        need(lines.count(marker) == 1, 'missing or duplicate native control marker: ' + marker.decode())
    return {'numeric_new_units': 3, 'numeric_marker': NUMERIC_MARKER.decode(),
            'off_on_stdout_sha256': digest(on.stdout), 'off_on_stderr_sha256': digest(on.stderr),
            'native_markers': [line.decode() for line in NATIVE_MARKERS]}


def tokens(line):
    row = {}
    for field in line.split()[1:]:
        need(field.count(b'=') == 1, 'malformed statistics token')
        key, value = field.split(b'=')
        need(key not in row, 'duplicate statistics field')
        row[key] = value
    return row


def decimal(value):
    need(re.fullmatch(rb'0|[1-9][0-9]*', value) is not None, 'noncanonical unsigned counter')
    result = int(value)
    need(result <= UINT64_MAX, 'counter outside uint64')
    return result


def aggregate_output(stderr):
    lines = stderr.splitlines()
    ordinary = [(i, tokens(line)) for i, line in enumerate(lines) if line.startswith(b'runtime-stats ')]
    fixed = [(i, tokens(line)) for i, line in enumerate(lines) if line.startswith(b'fixed-cache-stats ')]
    need(ordinary and len(ordinary) == len(fixed), 'unpaired statistics snapshots')
    expected = [x.encode() for x in ['version', 'final', 'retired', 'calls', *FIELDS, 'overflow']]
    previous = dict.fromkeys(['retired', 'calls', *FIELDS], 0)
    previous_runtime = dict.fromkeys(['elapsed-ns', 'native-blocks', 'cache-hits', 'results'], 0)
    for number, ((oi, raw), (di, row)) in enumerate(zip(ordinary, fixed)):
        need(di == oi + 1, 'diagnostic snapshot is not adjacent to its runtime snapshot')
        need(list(row) == expected, 'unknown, missing or reordered version 2 counter')
        values = {key.decode(): decimal(value) for key, value in row.items()}
        need(values['version'] == VERSION and values['overflow'] == 0, 'version or overflow failure')
        need(values['final'] == int(number == len(fixed) - 1), 'exactly one final snapshot must end the series')
        need(all(raw.get(k) == row[k] for k in (b'final', b'retired', b'calls')), 'snapshot identity mismatch')
        need(raw.get(b'mode') == b'native' and raw.get(b'clock-valid') == b'1' and
             raw.get(b'counter-overflow') == raw.get(b'accounting-fault') == b'0' and
             raw.get(b'results') == raw.get(b'calls'), 'invalid runtime accounting')
        need(all(values[k] >= value for k, value in previous.items()), 'nonmonotonic aggregate')
        previous = {key: values[key] for key in previous}
        for key, value in previous_runtime.items():
            need(key.encode() in raw, 'missing ordinary runtime counter')
            current = decimal(raw[key.encode()])
            need(current >= value, 'nonmonotonic runtime counter')
            previous_runtime[key] = current
        v = values
        need(v['lookups'] == v['hit_prefix'] + v['hit_full'] + v['misses'], 'lookup partition')
        need(v['misses'] == sum(v[k] for k in FIELDS[4:10]), 'miss reason partition')
        need(v['prefix_probes'] == v['prefix_matches'] + v['prefix_short'] + v['prefix_changed'], 'prefix partition')
        need(v['emit_attempts'] == v['emit_success'] + v['emit_failures'], 'logical emission partition')
        need(v['emitter_calls'] == v['emit_attempts'] + v['overflow_retries'], 'actual emission partition')
        for left, right in [('overflow_executions', 'overflow_retries'), ('lift_failures', 'lift_attempts'),
                            ('full_fetch_short', 'full_fetches'), ('fetch_ad_retries', 'fetch_ad_commits')]:
            need(v[left] <= v[right], left + ' exceeds ' + right)
    need(previous['hit_prefix'] > 0 and previous['emit_success'] > 0 and
         previous_runtime['native-blocks'] > 0 and previous_runtime['cache-hits'] > 0,
         'final aggregate does not prove emission and reuse')
    return {'version': VERSION, 'snapshots': len(fixed), 'final': values}


def cli_outputs(results):
    need(set(results) == set(CLI_OPTIONS), 'CLI control set differs')
    need(all(b'gpu-submit-stats ' not in item.stderr for item in results.values()),
         'GPU submit counters printed without a configured GPU')
    expected_stdout = b'Z' * 3073 + b'cI'
    for name in ('plain', 'progress', 'final', 'seeded'):
        need(results[name].returncode == 3 and results[name].stdout == expected_stdout, 'CLI guest result: ' + name)
    plain, progress = results['plain'].stderr, results['progress'].stderr
    prefixes = (b'runtime-stats ', b'fixed-cache-stats ')
    need(not any(line.startswith(prefixes) for line in plain.splitlines()), 'statistics printed without option')
    strip = lambda data: b'\n'.join(line for line in data.splitlines() if not line.startswith(prefixes))
    need(strip(plain) == strip(progress), 'default/progress output changed')
    rows = [tokens(line) for line in progress.splitlines() if line.startswith(b'runtime-stats ')]
    yielded = [tokens(line) for line in progress.splitlines() if line.startswith(b'progress ')]
    need(len(rows) == 4 and len(yielded) == 3, 'synthetic CLI progress count')
    for row, expected in zip(rows, yielded):
        need(all(k in row and k in expected and row[k] == expected[k] for k in (b'retired', b'calls', b'rip')),
             'progress snapshot differs or lacks identity fields')
    need(rows[-1].get(b'retired') == b'15380' and rows[-1].get(b'calls') == b'5', 'final synthetic retirement differs')
    aggregates = {name: aggregate_output(results[name].stderr) for name in ('progress', 'final', 'seeded')}
    need(aggregates['final']['snapshots'] == aggregates['seeded']['snapshots'] == 1, 'final-only extra snapshot')
    seeded = results['seeded'].stderr
    need(b'sensitive-diagnostics=omitted' in seeded and not any(label in seeded for label in
         (b'guest-xmm', b'guest-read', b'guest-bytes', b' rax=', b' rcx=')), 'seeded diagnostics disclose operands')
    for name in ('duplicate', 'invalid'):
        denied = results[name]
        need(denied.returncode == 2 and not denied.stdout and
             not any(line.startswith(prefixes) for line in denied.stderr.splitlines()), 'invalid CLI option accepted')
    return {'aggregates': aggregates, 'default_silence': True, 'default_progress_equivalence': True,
            'seeded_privacy': True, 'invalid_duplicate_refused': True}


def compile_abi(words, enabled, required_sources, source, full_profile=True, *, gpu_submits=False):
    """Inspect the expanded compiler argv, never merely Make variable assignments."""
    words = list(map(str, words))
    submit_macro(words, gpu_submits)
    if gpu_submits:
        need(enabled is True and full_profile is True and required_sources == ABI_SOURCES,
             'GPU submits requires the complete fixed-cache runtime')
        need(not any('SKR_DIAGNOSTIC_GPU_BACKING' in word for word in words), 'mixed GPU diagnostics')
        required_sources = list(dict.fromkeys([*required_sources, *SUBMIT_SOURCES]))
    need([word for word in words if MACRO in word] == ([FLAG] if enabled else []),
         'missing, conflicting or noncanonical ABI macro (even =0 enables #ifdef)')
    need(not any(word.startswith(('@', '-Wp,', '-imacros', '-specs', '--specs')) or
                 word.endswith(('.i', '.ii', '.gch')) for word in words), 'opaque compiler input')
    includes = []
    for i, word in enumerate(words):
        if word == '-include':
            need(i + 1 < len(words), 'missing forced include')
            includes.append(words[i + 1])
        elif word.startswith('-include'):
            raise RuntimeError('fixed-cache diagnostics: opaque forced include')
    need(all(word == 'tests/x64_native_fixed_cache_config.h' for word in includes), 'unknown forced include')
    if full_profile:
        require_profile_macros(words)
    source = Path(source).resolve()
    inputs = [Path(word) if Path(word).is_absolute() else source / word for word in words if word.endswith('.c')]
    for relative in required_sources:
        need(inputs.count(source / relative) == 1, 'missing or replaced ABI source: ' + relative)
    need(all(path.resolve().is_relative_to(source) for path in inputs), 'untracked C input outside pinned source')
    return {'expanded_argv_sha256': digest(json.dumps(words, separators=(',', ':')).encode()),
            'abi_sources': list(required_sources), 'enabled': enabled}


def require_profile_macros(words):
    names = {flag[2:].split('=', 1)[0] for flag in CPU_FLAGS + CACHE_FLAGS}
    observed = {name: [] for name in names}
    for index, word in enumerate(words):
        if not word.startswith(('-D', '-U')):
            continue
        operation, value = word[:2], word[2:]
        if not value:
            need(index + 1 < len(words), 'missing macro operand')
            value = words[index + 1]
        name, _, replacement = value.partition('=')
        if name in names:
            need(operation == '-D', 'CPU/cache macro was undefined: ' + name)
            observed[name].append(replacement if '=' in value else '1')
    need(all(values and all(value == '1' for value in values) for values in observed.values()),
         'CPU/cache profile missing or conflicting; identical repeated definitions are allowed')


def expanded_compile(stdout, compiler, target):
    lines = stdout.decode('utf-8', errors='strict').replace('\\\n', ' ').splitlines()
    matches = []
    for line in lines:
        try:
            words = shlex.split(line)
        except ValueError:
            continue
        if words and words[0] == str(compiler) and '-o' in words and words[words.index('-o') + 1] == str(target):
            matches.append(words)
    need(len(matches) == 1, 'exactly one fresh expanded runtime compile is required')
    return matches[0]


def control_command(name, compiler, libraries, directory):
    flags = ['-Iinclude', '-Isource', '-Itools/linux', '-O2', '-UNDEBUG', '-std=c11',
             '-Wall', '-Wextra', '-Werror', '-Wpedantic', '-D_GNU_SOURCE', *CPU_FLAGS,
             '-mcpu=cortex-a57', '-mno-outline-atomics', '-mgeneral-regs-only', '-mstrict-align']
    if name == 'numeric':
        return list(map(str, [compiler, *flags, FLAG, '-static', 'tests/x64_dense_cache_stats.c', '-o', directory / name]))
    fixed = [*flags, '-include', 'tests/x64_native_fixed_cache_config.h', *CACHE_FLAGS,
             '-DSKR_X64_SYSTEM_CANONICAL_PAIR', '-ffreestanding', '-fno-builtin',
             '-ffunction-sections', '-fdata-sections']
    need(name in ('off', 'on'), 'unknown C control')
    return list(map(str, [compiler, *fixed, *([FLAG] if name == 'on' else []),
            '-static', '-pthread', '-Wl,--gc-sections', '-Wl,--wrap=skr_machine_ram_span',
            '-Wl,--wrap=skr_aarch64_emit_machine', '-Wl,--wrap=skr_native_code_execute_machine',
            'tests/x64_native_fixed_cache_diagnostics.c', 'tests/x64_native_fixed_cache_arena.c',
            *CORE_SOURCES, *libraries, '-o', directory / name]))


def build_controls(run, output, source, compiler, cpu_flags, libraries, core_sources):
    directory = Path(output) / 'fixed-cache-diagnostics'
    directory.mkdir(exist_ok=False)
    need(cpu_flags == CPU_FLAGS and core_sources == CORE_SOURCES, 'CPU profile/core source contract differs')
    before = source_seals(source)
    libs = {str(path): file_sha(path) for path in libraries}
    result = {}
    for name in ('numeric', 'off', 'on'):
        run('build-fixed-cache-' + name, control_command(name, compiler, libraries, directory), timeout=240)
        result[name] = run('fixed-cache-' + name, ['qemu-aarch64', '-cpu', 'cortex-a57', directory / name], timeout=60)
    need(source_seals(source) == before and libs == {str(path): file_sha(path) for path in libraries},
         'source or numeric libraries changed during controls')
    return {'schema': 'p1-fixed-cache-diagnostics-v2', 'enabled': True,
            'version': VERSION, 'fields': FIELDS, 'macro': FLAG, 'source_files': before,
            'numeric_libraries': libs, 'control_outputs': control_outputs(**result),
            'control_binaries': {name: file_sha(directory / name) for name in ('numeric', 'off', 'on')},
            'physical_execution': False, 'whole_guest_boot': False, 'performance_claim': False}


def runtime_controls(run, output, qemu, binary, image):
    directory = Path(output) / 'fixed-cache-diagnostics'
    kernel, initrd = directory / 'synthetic', directory / 'initrd'
    data = image(long_rep=True)
    struct.pack_into('<I', data, 0x268, 0x100)
    struct.pack_into('<4sIII', data, 2816, b'LToP', 16, 16, 0x80000009)
    kernel.write_bytes(data)
    initrd.write_bytes(b'I')
    prefix = [*qemu, binary, kernel, initrd, '32', '20000', 'native']
    env = dict(os.environ)
    env.pop('REPLAY_STATS_CLOCK_MODE', None)
    results = {name: run('fixed-cache-cli-' + name, prefix + options,
                        expected=2 if name in ('duplicate', 'invalid') else 3, timeout=60, env=env)
               for name, options in CLI_OPTIONS.items()}
    return {'cli': cli_outputs(results), 'cli_prefix': list(map(str, prefix)),
            'cli_fixture_sha256': file_sha(kernel), 'cli_initrd_sha256': file_sha(initrd),
            'runtime_binary_sha256': file_sha(binary)}


def record_outputs(output, commands):
    records = {}
    for command in commands:
        name = command['name']
        need(name not in records, 'duplicate command record')
        need(re.fullmatch(r'[A-Za-z0-9_-]+', name) is not None, 'invalid command identity')
        records[name] = command
    def read(name, expected=0):
        need(name in records, 'missing command: ' + name)
        record = records[name]
        need(record['exit_code'] == expected, 'raw status: ' + name)
        data = {}
        for stream in ('stdout', 'stderr'):
            data[stream] = (Path(output) / (name + '.' + stream)).read_bytes()
            need(digest(data[stream]) == record[stream + '_sha256'], 'raw stream changed: ' + name)
        return subprocess.CompletedProcess(record['argv'], record['exit_code'], **data)
    return records, read


def input_seals(paths):
    # Linker operands retain their SONAME/symlink spelling; resolving them would
    # turn libslirp.so.0 into .so.0.4.0 and lose the actual command identity.
    return {str(Path(path).absolute()): file_sha(path) for path in paths}


def input_targets(paths):
    return {str(Path(path).absolute()): {'resolved': str(Path(path).resolve()),
            'symlink': os.readlink(path) if Path(path).is_symlink() else None} for path in paths}


def object_headers(name, argv, source_file, source, output, *, gpu_submits=False):
    """Validate adapter options and seal the explicit transitive header search.

    External/system dependency origin remains the full artifact audit's job.
    Resolved headers, including replay_host_output.h, must not consume the
    affected ABI. Local nonliteral includes fail closed.
    """
    source_file, source, output = Path(source_file), Path(source), Path(output)
    common = ['-O2', '-mcpu=cortex-a57', '-mno-outline-atomics', '-Wall', '-Wextra']
    expected = common + (['-std=c11', '-Werror', '-Wpedantic'] if name == 'replay_net' else
        ['-std=gnu11', '-DEGL_NO_PLATFORM_SPECIFIC_TYPES=1', '-DGL_GLEXT_PROTOTYPES=1',
         '-DEGL_EGLEXT_PROTOTYPES=1', '-DNVGLDEMO_HAS_DEVICE=1'])
    reads_gpu = name in SUBMIT_OBJECTS
    submit_macro(argv, gpu_submits and reads_gpu)
    if gpu_submits and reads_gpu:
        expected.append(SUBMIT_FLAG)
    if name in OBJECT_NAMES[10:14]: expected.append('-Werror')
    need(all(argv.count(flag) == 1 for flag in expected), 'adapter compiler flags differ')
    includes, forced, i = [], [], 1
    while i < len(argv):
        word = argv[i]
        if word in expected:
            i += 1
        elif word.startswith('-I') and len(word) > 2 and Path(word[2:]).is_absolute():
            includes.append(Path(word[2:])); i += 1
        elif word in ('-include', '-c', '-o') and i + 1 < len(argv):
            if word == '-include': forced.append(Path(argv[i + 1]))
            i += 2
        else:
            raise RuntimeError('fixed-cache diagnostics: unknown adapter compiler input: ' + word)
    expected_forced = [output / 'native-drm-headers-compat.h'] if name == 'nvgldemo_win_egldevice' else []
    need(forced == expected_forced, 'adapter forced include differs')
    if forced:
        need(forced[0].read_bytes() == b'#include <xf86drmMode.h>\n#undef bool\n#undef true\n#undef false\n',
             'DRM compatibility header changed')
    pending, seals = [source_file, *forced], {}
    local = (source.resolve(), (output / 'native-source').resolve(), (output / 'nvgldemo').resolve())
    forbidden = r'(?:skrillex/x64_run\.h|replay_(?:stats|system)\.h|SkrX64RunResult|ReplayExecution|ReplayStatistics)'
    while pending:
        path = pending.pop().absolute()
        if str(path) in seals: continue
        data = path.read_bytes(); text = data.decode('utf-8')
        need(not re.search(forbidden, text), 'separate adapter header consumes diagnostic ABI: ' + str(path))
        seals[str(path)] = digest(data)
        for line in text.splitlines():
            directive = re.match(r'\s*#\s*include\s+(.+)', line)
            if not directive: continue
            literal = re.match(r'([<"])([^>"]+)[>"]', directive.group(1))
            if not literal:
                need(not any(path.resolve().is_relative_to(root) for root in local), 'opaque local header include')
                continue
            search = ([path.parent] if literal.group(1) == '"' else []) + includes
            target = next((directory / literal.group(2) for directory in search
                           if (directory / literal.group(2)).is_file()), None)
            if target is not None: pending.append(target)
    if gpu_submits:
        for header in SUBMIT_HEADERS:
            matches = {Path(path).resolve() for path in seals if Path(path).name == Path(header).name}
            need(matches == ({(source/header).resolve()} if reads_gpu else set()),
                 'GPU adapter transitive header differs: ' + name)
    return seals


def provenance(output, source, compiler, commands, binary, libraries, objects, native_source, native_archive, rpath_links=(), *, gpu_submits=False):
    """Capture inputs of the real command; audit re-reads every byte and record."""
    output, source = Path(output), Path(source)
    records, read = record_outputs(output, commands)
    actual = read('build-integrated-runtime')
    need(records['build-integrated-runtime']['cwd'] == str(source) and
         not any(word.startswith(('-C', '--directory')) for word in actual.args),
         'integrated compile checkout differs')
    target = output / 'make/aarch64/linux_direct16'
    words = expanded_compile(actual.stdout, compiler, target)
    compile_abi(words, True, ABI_SOURCES, source, gpu_submits=gpu_submits)
    c_sources = [source / word for word in words if word.endswith('.c')]
    object_sources, headers = {}, {}
    for name in OBJECT_NAMES:
        command = records['compile-host-net-scope' if name == 'replay_net' else 'compile-' + name]
        argv = command['argv']
        expected = (source / 'tools/linux/replay_net.c' if name == 'replay_net' else
                    output / ('nvgldemo' if name.startswith('nvgldemo_') else 'native-source') / (name + '.c'))
        need(argv.count('-c') == 1 and argv[argv.index('-c') + 1] == str(expected), 'precompiled object source changed')
        object_sources[str(output / 'objects' / (name + '.o'))] = str(expected)
        headers.update(object_headers(name, argv, expected, source, output, gpu_submits=gpu_submits))
    return {'compiler': str(compiler), 'compiler_sha256': file_sha(compiler),
            'runtime_target': str(target), 'runtime_binary': str(binary), 'compiled_binary_sha256': file_sha(target),
            'source_commit': subprocess.check_output(['git', '-C', str(source), 'rev-parse', 'HEAD'], text=True).strip(),
            'source_tree': subprocess.check_output(['git', '-C', str(source), 'rev-parse', 'HEAD^{tree}'], text=True).strip(),
            'expanded_compile': words, 'compiled_sources': input_seals(c_sources),
            'link_libraries': input_seals(libraries), 'link_library_targets': input_targets(libraries),
            'rpath_link_dirs': list(map(str, rpath_links)), 'object_header_sha256': headers,
            'objects': input_seals(objects),
            'object_sources': object_sources, 'object_source_sha256': input_seals(object_sources.values()),
            'native_source': native_source, 'native_source_archive_sha256': native_archive,
            'nvgldemo_archive_sha256': '81c82e4d4ccdbeb6fbe83cf0a4450dfcca7517e09205746a6c3004abc5b13746'}


def installed_profile(installed1280, installed1216):
    need(type(installed1280) is bool and type(installed1216) is bool and
         not (installed1280 and installed1216), 'select at most one installed layout')
    if installed1280:
        return 'installed1280', INSTALLED_FLAG
    if installed1216:
        return 'installed1216', INSTALLED1216_FLAG
    return None, None


def installed_fields(record):
    return {k: v for k, v in record.items() if k.startswith(('installed', 'with_installed'))}


def installed_inputs(words, installed1280, installed1216, source):
    """The two hosted layouts share one C unit and use distinct opt-in flags."""
    name, flag = installed_profile(installed1280, installed1216)
    need([v for v in words if 'REPLAY_INSTALLED' in v] == ([flag] if flag else []),
         'installed macro missing, mixed or noncanonical')
    need([v for v in words if Path(v).name.startswith('replay_installed') and v.endswith('.c')] ==
         ([INSTALLED_C] if name else []), 'installed adapter missing or unexpected')
    if not name:
        return {}
    for macro in ('SKR_X64_SYSTEM_CANONICAL_PAIR', 'SKR_REPLAY_KERNEL_ZSTD',
                  'SKR_REPLAY_GPU_VIRGL', 'SKR_REPLAY_HOST_OUTPUT'):
        need([v for v in words if macro in v] == ['-D' + macro], name + ' requires ' + macro)
    paths = [INSTALLED_C, 'tools/linux/replay_' + name + '.h']
    # Preserve the old two-file 1280 receipts only for a pre-shared source tree.
    source = Path(source)
    need(all((source / p).is_file() and not (source / p).is_symlink() for p in paths), name + ' sources')
    shared = source / INSTALLED_SHARED
    if (installed1216 or os.path.lexists(shared) or os.path.lexists(source / 'tools/linux/replay_installed1216.h')
            or any(b'replay_installed.h' in (source / p).read_bytes() for p in paths)):
        need(shared.is_file() and not shared.is_symlink(), 'missing or symlinked installed common header')
        paths.append(INSTALLED_SHARED)
    return {name + '_sources': {p: file_sha(source / p) for p in paths}}


def installed1280_inputs(words, enabled, source):
    return installed_inputs(words, enabled, False, source)


def audit_compile_inputs(output, source, metadata, commands, *, installed1280=False, installed1216=False, gpu_submits=False):
    """Reject mixed/opaque compiler inputs before running the final ELF."""
    _, installed_flag = installed_profile(installed1280, installed1216)
    need(not gpu_submits or installed_flag, 'GPU submissions require an installed layout')
    output, source = Path(output).resolve(), Path(source).resolve()
    p = metadata['provenance']
    git = lambda *args: subprocess.check_output(['git', '-C', str(source), *args], text=True).strip()
    need(git('rev-parse', 'HEAD') == p['source_commit'] and git('rev-parse', 'HEAD^{tree}') == p['source_tree'] and
         not git('status', '--porcelain'), 'compile source identity changed')
    need(source_seals(source) == metadata['source_files'], 'compile source files changed')
    need(file_sha(p['compiler']) == p['compiler_sha256'], 'compiler changed')
    records, read = record_outputs(output, commands)
    actual = read('build-integrated-runtime')
    need(records['build-integrated-runtime']['cwd'] == str(source) and
         not any(word.startswith(('-C', '--directory')) for word in actual.args),
         'integrated compile checkout differs')
    target = output / 'make/aarch64/linux_direct16'
    binary = output / 'runtime/bin/linux_direct16'
    need(p['runtime_target'] == str(target) and p['runtime_binary'] == str(binary), 'runtime path mismatch')
    words = expanded_compile(actual.stdout, p['compiler'], target)
    proof = compile_abi(words, True, ABI_SOURCES, source, gpu_submits=gpu_submits)
    need(words == p['expanded_compile'], 'expanded compiler command changed')
    tracked = set(git('ls-files', '-z').split('\0'))
    installed = installed_inputs(words, installed1280, installed1216, source)
    need(same_json(installed_fields(metadata), installed) and
         all(set(files) <= tracked for files in installed.values()), 'installed source identity')
    make_flags = [arg for arg in actual.args if arg.startswith('REPLAY_CPU_FLAGS=') or 'REPLAY_INSTALLED' in arg]
    if make_flags:
        need(len(make_flags) == 1 and make_flags[0].startswith('REPLAY_CPU_FLAGS=') and
             [v for v in make_flags[0].split('=', 1)[1].split() if 'REPLAY_INSTALLED' in v] ==
             ([installed_flag] if installed_flag else []), 'installed Make selection')
    if gpu_submits:
        need(set(SUBMIT_FILES) <= tracked, 'GPU submit plan or source inventory')
        expected_flags = 'REPLAY_CPU_FLAGS=' + ' '.join(CPU_FLAGS + CACHE_FLAGS + [FLAG, installed_flag, SUBMIT_FLAG])
        need(make_flags == [expected_flags], 'GPU submit Make selection')
        proof['gpu_submits'] = submit_controls(output, source, p['compiler'], binary, commands)
        need(same_json(proof['gpu_submits'], metadata.get('gpu_submits')), 'GPU submit provenance mismatch')
    else:
        need('gpu_submits' not in metadata and not any('gpu-submit-' in name for name in records),
             'unexpected GPU submit evidence')
    sources = [str((source / word).resolve()) for word in words if word.endswith('.c')]
    need(len(sources) == len(set(sources)) and set(sources) == set(p['compiled_sources']), 'compiled source set differs')
    need(all(Path(path).relative_to(source).as_posix() in tracked for path in sources), 'untracked C input')
    expected_objects = {str(output / 'objects' / (name + '.o')) for name in OBJECT_NAMES}
    need(set(p['objects']) == set(p['object_sources']) == expected_objects, 'precompiled object inventory differs')
    need(set(p['object_sources'].values()) == set(p['object_source_sha256']), 'object source inventory differs')
    expected_libraries = {'libskrillex-x87-softfloat.a', 'libskrillex-softfloat.a', 'libslirp.so.0',
                          'libvirglrenderer.so.1', 'libepoxy.so.0', 'libEGL.so.1', 'libGLESv2.so.2',
                          'libevdev.a', 'libzstd.a'}
    need(len(p['link_libraries']) == len(expected_libraries) and
         {Path(path).name for path in p['link_libraries']} == expected_libraries, 'link library inventory differs')
    linked_objects = [word for word in words if word.endswith('.o')]
    linked_libraries = [word for word in words if word.endswith('.a') or re.search(r'\.so(?:\.[0-9]+)*$', word)]
    need(len(linked_objects) == len(expected_objects) and set(linked_objects) == expected_objects,
         'mixed or renamed precompiled ABI object')
    need(len(linked_libraries) == len(p['link_libraries']) and set(linked_libraries) == set(p['link_libraries']),
         'unaccounted library input')
    allowed_values = set(sources) | set(p['objects']) | set(p['link_libraries'])
    allowed_values |= {str(target), 'tests/x64_native_fixed_cache_config.h'}
    macros = CPU_FLAGS + CACHE_FLAGS + [FLAG, '-D_GNU_SOURCE', '-DSKR_X64_SYSTEM_CANONICAL_PAIR',
        '-DSKR_REPLAY_NET_USER', '-DSKR_REPLAY_GPU_VIRGL', '-DSKR_REPLAY_INPUT_EVDEV',
        '-DSKR_REPLAY_KERNEL_ZSTD', '-DSKR_REPLAY_HOST_OUTPUT']
    allowed_options = {'-O2', '-mcpu=cortex-a57', '-mno-outline-atomics', '-std=c11', '-Wall', '-Wextra',
                       '-Werror', '-Wpedantic', '-ffunction-sections', '-fdata-sections', '-pthread',
                       '-include', '-o', '-ldl', '-lm', '-UNDEBUG'}
    allowed_options.update(flag.split('=')[0] for flag in macros)
    allowed_options.update(flag.split('=')[0] + '=1' for flag in macros)
    if installed_flag:
        allowed_options.add(installed_flag)
    if gpu_submits:
        allowed_options.add(SUBMIT_FLAG)
    for word in words[1:]:
        if not word.startswith('-'):
            need(word in allowed_values or str((source / word).resolve()) in sources,
                 'unknown positional compiler/linker input')
        if word.startswith('-l'):
            need(word in ('-lm', '-ldl'), 'unknown implicit library')
        if word.startswith('-'):
            need(word in allowed_options or (word.startswith('-I') and len(word) > 2) or word.startswith('-Wl,'),
                 'unknown compiler/linker option')
        if word.startswith('-Wl,'):
            parts = word.split(',')
            need(parts == ['-Wl', '--gc-sections'] or
                 (len(parts) == 3 and parts[:2] == ['-Wl', '-rpath-link'] and parts[2] in p['rpath_link_dirs']),
                 'opaque linker arguments or unbound search path')
    need({word.split(',')[2] for word in words if word.startswith('-Wl,-rpath-link,')} == set(p['rpath_link_dirs']),
         'link search path inventory differs')
    for key in ('compiled_sources', 'objects', 'object_source_sha256', 'link_libraries'):
        need(input_seals(p[key]) == p[key], key + ' bytes changed')
    need(input_targets(p['link_libraries']) == p['link_library_targets'], 'library symlink/target identity changed')
    need(metadata['numeric_libraries'] == {path: p['link_libraries'][path] for path in p['link_libraries']
         if Path(path).name.startswith('libskrillex-')}, 'numeric library origin differs')
    native_files = {item['path']: item['sha256'] for item in p['native_source']['files']}
    need(p['nvgldemo_archive_sha256'] == '81c82e4d4ccdbeb6fbe83cf0a4450dfcca7517e09205746a6c3004abc5b13746',
         'nvgldemo archive origin differs')
    headers = {}
    for name in OBJECT_NAMES:
        record_name = 'compile-host-net-scope' if name == 'replay_net' else 'compile-' + name
        compiled = read(record_name)
        argv = compiled.args
        obj = str(output / 'objects' / (name + '.o'))
        expected_source = (source / 'tools/linux/replay_net.c' if name == 'replay_net' else
                           output / ('nvgldemo' if name.startswith('nvgldemo_') else 'native-source') / (name + '.c'))
        need(argv[0] == p['compiler'] and argv.count('-c') == argv.count('-o') == 1 and
             argv[argv.index('-c') + 1] == str(expected_source) == p['object_sources'][obj] and
             argv[argv.index('-o') + 1] == obj and records[record_name]['cwd'] == str(source), 'object compile provenance')
        need(not any(MACRO in word for word in argv), 'ABI-independent object received diagnostic flags')
        headers.update(object_headers(name, argv, expected_source, source, output, gpu_submits=gpu_submits))
        if name in OBJECT_NAMES[10:14]:
            need(native_files.get(expected_source.name) == file_sha(expected_source), 'native source archive seal differs')
    for item in p['native_source']['files']:
        need(file_sha(output / 'native-source' / item['path']) == item['sha256'], 'native header/source changed')
    need(headers == p['object_header_sha256'], 'adapter transitive header closure changed')
    need(file_sha(target) == file_sha(binary) == p['compiled_binary_sha256'], 'compiled/copied runtime differs')
    return proof


def audit(output, source, commit, tree, metadata, commands, *, installed1280=False, installed1216=False, gpu_submits=False):
    """Additional audit requiring original source, build files and dependency bytes.

    A record-only export is insufficient: absent binaries, libraries or source
    fail closed. External dependency origin remains the full artifact audit's
    responsibility; this audit binds those inputs to one uniform source ABI.
    """
    installed_profile(installed1280, installed1216)
    output, source = Path(output).resolve(), Path(source).resolve()
    need(metadata['schema'] == 'p1-fixed-cache-diagnostics-v2' and metadata['enabled'] is True and
         metadata['version'] == VERSION and metadata['fields'] == FIELDS and metadata['macro'] == FLAG,
         'manifest version/field/macro contract')
    git = lambda *args: subprocess.check_output(['git', '-C', str(source), *args], text=True).strip()
    need(git('rev-parse', 'HEAD') == commit and git('rev-parse', 'HEAD^{tree}') == tree and
         not git('status', '--porcelain'), 'source identity or clean checkout mismatch')
    need(source_seals(source) == metadata['source_files'], 'diagnostic source changed')
    p = metadata['provenance']
    need(p['source_commit'] == commit and p['source_tree'] == tree, 'manifest source pins mismatch')
    need(file_sha(p['compiler']) == p['compiler_sha256'], 'compiler changed')
    records, read = record_outputs(output, commands)
    expected_controls = {prefix + name for name in ('numeric', 'off', 'on')
                         for prefix in ('build-fixed-cache-', 'fixed-cache-')}
    expected_controls |= {'fixed-cache-cli-' + name for name in CLI_OPTIONS}
    need({name for name in records if 'fixed-cache-' in name} == expected_controls,
         'additional command set differs')
    need('native-runtime-stats-cli' not in records, 'legacy stats gate cannot qualify an enabled diagnostic ABI')
    proof = audit_compile_inputs(output, source, metadata, commands, installed1280=installed1280,
                                 installed1216=installed1216, gpu_submits=gpu_submits)
    proof.update(installed_fields(metadata))
    target, binary = Path(p['runtime_target']), Path(p['runtime_binary'])
    need(file_sha(target) == file_sha(binary) == metadata['runtime_binary_sha256'], 'final runtime binary differs')
    for name in ('numeric', 'off', 'on'):
        control = output / 'fixed-cache-diagnostics' / name
        need(file_sha(control) == metadata['control_binaries'][name], 'control binary changed')
        built = read('build-fixed-cache-' + name)
        need(built.args == control_command(name, p['compiler'], metadata['numeric_libraries'], output / 'fixed-cache-diagnostics'),
             'C control command or input provenance differs')
        required = (['tests/x64_dense_cache_stats.c'] if name == 'numeric' else
                    ['source/x64_run.c', 'tests/x64_native_fixed_cache_diagnostics.c'])
        compile_abi(built.args, name != 'off', required, source, full_profile=name != 'numeric')
        need(built.args[0] == p['compiler'] and all(built.args.count(flag) == 1 for flag in CPU_FLAGS) and
             built.args[-2:] == ['-o', str(control)], 'control compiler/profile/output differs')
        need(records['build-fixed-cache-' + name]['cwd'] == str(source), 'control checkout differs')
        executed = read('fixed-cache-' + name)
        need(executed.args == ['qemu-aarch64', '-cpu', 'cortex-a57', str(control)], 'control execution differs')
    controls = control_outputs(*(read('fixed-cache-' + name) for name in ('numeric', 'off', 'on')))
    need(controls == metadata['control_outputs'], 'control output manifest differs')
    directory = output / 'fixed-cache-diagnostics'
    need(file_sha(directory / 'synthetic') == metadata['cli_fixture_sha256'] and
         file_sha(directory / 'initrd') == metadata['cli_initrd_sha256'] and
         (directory / 'initrd').read_bytes() == b'I', 'CLI fixtures changed')
    prefix = metadata['cli_prefix']
    need(prefix[:3] == ['qemu-aarch64', '-cpu', 'cortex-a57'] and
         prefix[-6:] == [str(binary), str(directory / 'synthetic'), str(directory / 'initrd'), '32', '20000', 'native'],
         'CLI must execute the final runtime with original synthetic controls')
    results = {}
    for name, options in CLI_OPTIONS.items():
        results[name] = read('fixed-cache-cli-' + name, expected=2 if name in ('duplicate', 'invalid') else 3)
        need(results[name].args == prefix + options and records['fixed-cache-cli-' + name]['cwd'] == str(source),
             'CLI command differs: ' + name)
    need(cli_outputs(results) == metadata['cli'], 'CLI output manifest differs')
    return {'pass': True, 'scope': 'additional fixed-cache v2 ABI, provenance and controls only',
            'source_commit': commit, 'source_tree': tree, 'version': VERSION, 'fields': FIELDS,
            'expanded_compile': proof, 'runtime_binary_sha256': file_sha(binary),
            'commands_sha256': digest(json.dumps(commands, sort_keys=True).encode()),
            'additional_command_count': len(expected_controls) +
            (proof['gpu_submits']['control_count'] if gpu_submits else 0), 'macro_off_on_parity': True,
            'physical_execution': False, 'whole_guest_boot': False, 'full_artifact_audit': False}


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--output-dir', required=True, type=Path)
    parser.add_argument('--source', required=True, type=Path)
    parser.add_argument('--commit', required=True)
    parser.add_argument('--tree', required=True)
    layouts = parser.add_mutually_exclusive_group()
    layouts.add_argument('--with-installed1280', action='store_true')
    layouts.add_argument('--with-installed1216', action='store_true')
    parser.add_argument('--with-gpu-submits', action='count', default=0)
    args = parser.parse_args()
    name, _ = installed_profile(args.with_installed1280, args.with_installed1216)
    if name and sys.argv[1:].count('--with-' + name) != 1:
        parser.error('specify --with-' + name + ' explicitly once')
    if args.with_gpu_submits and (args.with_gpu_submits != 1 or not name):
        parser.error('specify --with-gpu-submits and exactly one installed layout explicitly once')
    metadata = load_record(args.output_dir / 'fixed-cache-diagnostics.json')
    commands = load_record(args.output_dir / 'commands.json')
    result = audit(args.output_dir, args.source, args.commit, args.tree, metadata, commands,
                   installed1280=args.with_installed1280, installed1216=args.with_installed1216,
                   gpu_submits=bool(args.with_gpu_submits))
    if args.with_gpu_submits:
        audit_submit_binding(args.output_dir, metadata, result,
                             package=(args.output_dir / 'runtime/MANIFEST.json').is_file())
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    main()
