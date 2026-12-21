#!/usr/bin/env python3
"""Read-only Native15 stock package and CPU-control review. Never launches a guest."""
import argparse
import importlib.util
import json
import os
from pathlib import Path, PurePosixPath
import re
import tarfile

import pins07 as p
from pins07 import digest, need, parse, read, seal, sha

ROOT = Path(__file__).resolve().parent
G07 = 'p1-g07-native15-physical-20261220/g07-native15-physical-pins.json'
PHYSICAL = '8ac66c01f961ae09aebd594858a379dbfe90f0a270467788b1b10fbe3d33951b'
CONTROL = 'p1-stock-installed1280-candidate-20261220'
LEGACY = 'df692708cbc41ec2b08cc27ee2b58b304317ccdcd3450e8584b8c3c564d16844'
CPU = 'c8d9f1284ea44b872e1b38eee8cef638e6e4ee485669efc3ebcdad1e2b469d0c'
REFERENCE_MANIFEST = '01eb7565e09e2f831d27f97368834c9a0bb71046ec2f959c54060565debc8bff'
REFERENCE_PACKAGE = '0b3b2c58194637dcd04d72bb24283d50a89592710b921837c64dd9651b9c4a21'
REFERENCE_BUILDER = 'b594cfb14e521227debcc96c226199a3a5ab37c4'
ADMISSION = '65dc1614af4aa79a06f14a87eb9e81e38cdd0d8d538e7823e1501856bf816e10'
PREVIOUS_AUDIT = '134de4056642e03723609a8e3e0b516f83b590b03ab5e753cd30c900fe368a27'
PREVIOUS_LAUNCH = 'fdf6b8ec8ddc029a6c9109f505560ae95d055dee757d5e5e49edcc7a7507fffc'
PREVIOUS_COMMANDS = 'cd030c3c857d70a8799740d10b55086af0d7c050536cb2dd71e51d93d39ed68c'
LAUNCH = '0deecaf004a16d39c814a55874a739e893d4c1c6c48017a518abac003d20419d'
REPLAY = (
    ('nvgldemo_main.o', 28, '63a9f272429bdb0f3e286bf2749da36b68f4ec8a2359e9cdd284a1dbcd4f85c3'),
    ('nvgldemo_win_egldevice.o', 30, '43e7bdb1d819f22be33b75886e28f9c7d90002ebb31717dc8ee29733cc763059'),
    ('linux_direct16', 132, 'bf6df522666b6b5f381e26b36de6885cb1f7cf887f31cb4b75b18fd855273801'),
)
SOURCE_DIR = '/var/tmp/skr-native15-g07-20261220-01'
EXPORT = '88fe317ce0ca18b24fd23c41d4ed6b6f826d2ad3'
BUILDER_FILE = '930533582f742df3cfcded36c3fd01389bab4b8b2199c23a98787affcb4c3cf3'
AUDITOR = 'ce17cab76b5d5dc62a4716747fedab06ceb652d5b9ed521b988ac736b6bde316'
NATIVE = '54185802ea7cb699ef1e7b36f3ff4956eb1fd4f201169d537011ad6afa2dea8a'
QEMU = 'c5eef910ffe832bf1ac6ef52ea4b2fa050971e10b21027d307a50ce5f87dcd1f'
NORMAL = '9fd2e0d6596b853bc5f94afd928e257dabfe034ec1b66aba9424886d21ebc14e'
EXTRA = ['build-gpu-submit-off', 'gpu-submit-off', 'build-gpu-submit-on',
         'gpu-submit-on', 'gpu-submit-symbols']
OUTPUT = {'off': '537ef667c3c2b675b9d41f5be843eef47816653b6ff088ef6723cfe9948bc6bc',
          'on': 'bfbffde363c2b7c35d11eb6bed930846c5f164818176f595560dc06ffb1a5b57'}
FEATURE = 'optional-gpu-submit-stats-v1'


def same(a, b):
    return json.dumps(a, sort_keys=True, allow_nan=False) == json.dumps(b, sort_keys=True, allow_nan=False)


def matches(actual, **expected):
    need(all(k in actual and same(actual[k], v) for k, v in expected.items()), 'provenance mismatch')


def legacy(evidence):
    source = evidence / CONTROL / 'candidate.py'
    seal(source, LEGACY)
    seal(source.with_name('cpu_control.py'), CPU)
    spec = importlib.util.spec_from_file_location('stock_original', source)
    c = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(c)
    need(c.NORMAL == NORMAL, 'CPU oracle')
    return c


def binding(evidence, ref):
    physical = parse(seal(evidence / G07, PHYSICAL))
    matches(physical, source=p.SOURCE, tree=p.TREE, builder=REFERENCE_BUILDER,
            libraries_unchanged=True, runtime={'bytes': 668464, 'sha256': p.REFERENCE})
    admission = parse(seal(ref.parent / 'source-admission.json', ADMISSION))
    matches(admission, commit=p.SOURCE, tree=p.TREE, source=SOURCE_DIR,
            builder_commit=REFERENCE_BUILDER, with_installed1280=True, with_gpu_submits=False)
    audit = parse(seal(ref.parent / 'native15-independent-package-audit.json', PREVIOUS_AUDIT))
    matches(audit, source_commit=p.SOURCE, source_tree=p.TREE, command_count=156, verified_streams=312,
            runtime_sha256=p.REFERENCE, runtime_bytes=668464, archive_sha256=REFERENCE_PACKAGE,
            manifest_sha256=REFERENCE_MANIFEST, with_installed1280=True, with_gpu_submits=False,
            expected_nonzero=46, physical_execution=False, guest_modified=False, **{'pass': True})
    seal(ref / p.ARCHIVE, REFERENCE_PACKAGE)
    binary = seal(ref / p.BINARY, p.REFERENCE)
    need(len(binary) == 668464 and b'gpu-submit-stats ' not in binary, 'reference binary')
    old = parse(seal(ref / 'runtime/MANIFEST.json', REFERENCE_MANIFEST))
    matches(old, skrillex_commit=p.SOURCE, skrillex_tree=p.TREE, source_bundle_sha256=admission['bundle_sha256'])
    need('with_gpu_submits' not in old['build_arguments'] and FEATURE not in old['features_compiled']
         and 'gpu_submits' not in old['fixed_cache_diagnostics'], 'instrumented reference')
    controls = ('controls', 'tls_call_controls', 'half_store_controls', 'movups_controls')
    for key, pin in zip(controls, physical['controls'], strict=True):
        binary = ref / 'make/aarch64' / pin['name']
        need(pin['status'] == 0 and digest(binary) == pin['binary']['sha256']
             and binary.stat().st_size == pin['binary']['bytes'], 'G07 control identity')
        matches(audit[key]['aarch64'], **pin['binary'], stdout_sha256=pin['stdout']['sha256'],
                stderr_sha256=pin['stderr']['sha256'])
    need(same(old['commands'], parse(seal(ref / 'commands.json', PREVIOUS_COMMANDS))), 'reference commands')
    return old


def command_plan(old, new):
    def shape(commands, count):
        names = [c['name'] for c in commands]
        need(len(commands) == len(set(names)) == count and
             all(re.fullmatch(r'[A-Za-z0-9_][A-Za-z0-9_.-]*', s) for s in names), 'command names')
        need(all(type(c['exit_code']) is int for c in commands) and
             sum(c['exit_code'] != 0 for c in commands) == 46, 'exit codes')
        return list(zip(names, [c['exit_code'] for c in commands]))
    plan = shape(old, 156)
    idx = plan.index(('build-integrated-runtime', 0))+1
    plan[idx:idx] = [(n, 0) for n in EXTRA]
    need(shape(new, 161) == plan, 'command sequence')


def manifest(old, new, pins):
    for key in ('cpu_profile', 'cpu_profile_flags', 'skrillex_commit', 'skrillex_tree',
                'source_bundle_sha256', 'exoboot_source', 'native_source_archive_sha256',
                'compiler_sha256', 'cxx_compiler_sha256', 'base_egl_manifest_sha256',
                'base_virgl_manifest_sha256', 'installed1280_sources', 'installed1280_control'):
        need(same(new[key], old[key]), 'source, compiler or profile drift')
    matches(new, schema='p1-integrated-native-runtime-v2', skrillex_commit=p.SOURCE, skrillex_tree=p.TREE,
            cpu_profile='experimental-amd64-v1', physical_execution=False, guest_modified=False,
            original_kernel_unchanged=True, donor_unchanged=True,
            features_compiled=old['features_compiled']+[FEATURE])
    matches(new['exoboot_source'], commit=EXPORT)
    matches(new['native_cache'], profile='dense-two-way', sets=768, arena_bytes=8388608)
    args = new['build_arguments']
    need(same(args, dict(old['build_arguments'], output_dir=args['output_dir'], with_gpu_submits=True))
         and args['output_dir'] != old['build_arguments']['output_dir'], 'build argument drift')
    matches(args, source=SOURCE_DIR, commit=p.SOURCE, tree=p.TREE, package=True, fixed_cache_diagnostics=True,
            with_installed1280=True, with_gpu_submits=True)
    lib = lambda m: [x for x in m['files'] if x['path'].startswith('lib/')]
    need(len(lib(new)) == 8 and same(lib(new), lib(old)), 'library drift')
    need(sorted(x['path'] for x in new['files']) == sorted(x['path'] for x in old['files']), 'package paths')
    command_plan(old['commands'], new['commands'])
    d = new['fixed_cache_diagnostics']
    matches(d, enabled=True, version=2, macro='-DSKR_DIAGNOSTIC_FIXED_CACHE=1',
            runtime_binary_sha256=pins['binary_sha256'])
    g, a = d['gpu_submits'], d['audit']
    matches(g, enabled=True, schema='p1-gpu-submit-stats-v1', version=1, control_count=5,
            macro='-DSKR_DIAGNOSTIC_GPU_SUBMITS=1', runtime_binary_sha256=pins['binary_sha256'],
            adapter_objects=['native-virgl-presenter', 'replay-native-output'],
            control_stdout_sha256=OUTPUT, physical_execution=False, guest_rendering_verified=False)
    matches(a, source_commit=p.SOURCE, source_tree=p.TREE, additional_command_count=17,
            runtime_binary_sha256=pins['binary_sha256'], physical_execution=False,
            commands_sha256=sha(json.dumps(new['commands'], sort_keys=True).encode()), **{'pass': True})
    need(same(g, a['expanded_compile']['gpu_submits']), 'GPU audit')
    need(g['control_binaries']['off'] != g['control_binaries']['on'], 'control alias')


def package(build, m):
    rt = build / 'runtime'
    files = {f['path']: f for f in m['files']}
    paths = set(files) | {'MANIFEST.json', 'SHA256SUMS'}
    need(len(paths) == len(m['files'])+2 == 31 and not rt.is_symlink(), 'runtime layout')
    actual = {f.relative_to(rt).as_posix() for f in rt.rglob('*') if f.is_symlink() or not f.is_dir()}
    need(paths == actual, 'runtime file list')
    checksums = {}
    for name in paths - {'SHA256SUMS'}:
        f = rt / name
        resolved = f.resolve(strict=True)
        need(resolved.is_relative_to(rt.resolve()) and resolved.is_file(), 'runtime path')
        if name == 'MANIFEST.json':
            checksums[name] = digest(f)
            continue
        entry = files[name]
        need(f.is_symlink() == ('symlink_target' in entry), 'runtime link')
        if f.is_symlink():
            need(os.readlink(f) == entry['symlink_target'] and resolved.parent == (rt/'lib').resolve(),
                 'library alias')
        else:
            checksums[name] = entry['sha256']
        matches(entry, bytes=resolved.stat().st_size, sha256=digest(resolved))
    lines = read(rt/'SHA256SUMS').decode('ascii').splitlines()
    need(sorted(lines) == sorted(h+'  '+s for s, h in checksums.items()), 'runtime checksums')
    with tarfile.open(build / p.ARCHIVE, 'r:gz') as archive:
        members = archive.getmembers()
        need(len(members) == len(paths) and {t.name for t in members} == paths, 'archive coverage')
        for t in members:
            f = rt / t.name
            if f.is_symlink():
                need(t.issym() and t.linkname == os.readlink(f), 'archive symlink')
            else:
                need(t.isfile() and t.size == f.stat().st_size and
                     archive.extractfile(t).read() == read(f), 'archive bytes')


def launch(ref, build, m):
    previous = parse(seal(ref.parent/'build-command.json', PREVIOUS_LAUNCH))['argv']
    argv = previous.copy()
    old = parse(seal(ref/'runtime/MANIFEST.json', REFERENCE_MANIFEST))['build_arguments']
    out = m['build_arguments']['output_dir']
    need(previous[1:] == ['-B', '-u', str(PurePosixPath(old['output_dir']).parent/'build_runtime.py'),
         '--source', SOURCE_DIR, '--commit', p.SOURCE, '--tree', p.TREE, '--source-bundle',
         old['source_bundle'], '--source-bundle-sha256', old['source_bundle_sha256'],
         '--output-dir', old['output_dir'], '--package', '--fixed-cache-diagnostics',
         '--with-installed1280', '--cpu-profile', 'experimental-amd64-v1', '--native-cache',
         'dense-two-way', '--native-source-archive', old['native_source_archive'],
         '--native-source-sha256', old['native_source_sha256']], 'reference launch')
    argv[3] = str(PurePosixPath(out).parent/'build_runtime.py')
    argv[argv.index('--output-dir')+1] = out
    argv.insert(argv.index('--cpu-profile'), '--with-gpu-submits')
    matches(parse(seal(build.parent/'launch.json', LAUNCH)), argv=argv, source=p.SOURCE, device_used=False, repeat=False)
    matches(parse(read(build.parent/'result.json')), rc=0)


def replay(build, review, compiler_sha256, binary_sha256):
    matches(review, source_commit=p.SOURCE, source_tree=p.TREE, source_tree_recomputed=True,
            baseline_binary_sha256=p.REFERENCE, baseline_manifest_sha256=REFERENCE_MANIFEST,
            gpu_submit_counters=1)
    path = build.parent/'path-difference-01'
    report = parse(seal(path/'receipt.json', review['verified_replay_sha256']))
    matches(report, schema='native15-gpu-submit-replay-v1', commit=p.SOURCE, tree=p.TREE,
            guest_execution=False, compiler_sha256=compiler_sha256)
    for row, (name, count, h) in zip(report['commands'], REPLAY, strict=True):
        expected = binary_sha256 if name == 'linux_direct16' else digest(build/'objects'/name)
        matches(row, name=name, argc=count, argv_nul_sha256=h, expected_sha256=expected)
        seal(path/name, expected)


def verified(ref, build, m, pins):
    launch(ref, build, m)
    for name, copy, h in [('build_runtime.py', 'build_integrated_runtime.py', BUILDER_FILE),
                          ('fixed_cache_diagnostics.py', 'fixed_cache_diagnostics.py', AUDITOR),
                          ('native_source_archive.py', 'native_source_archive.py', NATIVE)]:
        seal(build.parent/name, h)
        seal(build/'runtime'/copy, h)
    for stream in ('stdout', 'stderr'):
        for cmd in m['commands']:
            seal(build / (cmd['name']+'.'+stream), cmd[stream+'_sha256'])
    seal(build/'runtime/source.bundle', m['source_bundle_sha256'])
    seal(build/'runtime/native-source.tgz', m['native_source_archive_sha256'])
    matches(m, commands=parse(read(build/'commands.json')))
    audit = parse(seal(build/'runtime/fixed-cache-diagnostics-audit.json', pins['audit_sha256']))
    need(same(audit, m['fixed_cache_diagnostics']['audit']), 'archived audit')
    for mode in ('off', 'on'):
        seal(build / ('gpu-submit-'+mode), audit['expanded_compile']['gpu_submits']['control_binaries'][mode])
        seal(build / ('gpu-submit-'+mode+'.stdout'), OUTPUT[mode])
    elf = seal(build/p.BINARY, pins['binary_sha256'])
    need(elf[:6] == b'\x7fELF\x02\x01' and elf[18:20] == b'\xb7\x00' and
         elf.count(b'gpu-submit-stats version=1 final=') == 1 and
         b'skr_virtio_gpu_submit_stats\0' in elf and b'gpu-backing-stats ' not in elf, 'runtime ABI')
    receipt = parse(read(build/'bundle-receipt.json'))
    matches(receipt, skrillex_commit=p.SOURCE, skrillex_tree=p.TREE, exoboot_commit=EXPORT,
            exoboot_tree=m['exoboot_source']['tree'], physical_execution=False,
            sha256=pins['package_sha256'], bytes=(build/p.ARCHIVE).stat().st_size,
            binary_sha256=pins['binary_sha256'], binary_bytes=pins['binary_bytes'],
            manifest_sha256=pins['manifest_sha256'], fixed_cache_diagnostics_version=2,
            with_installed1280=True, with_gpu_submits=True)
    review = parse(read(build.parent/'verified.json'))
    matches(review, passed=True, commands=161, streams=322, expected_nonzero=46, unchanged_library_entries=8,
            archive_entries=31, binary_bytes=pins['binary_bytes'], binary_sha256=pins['binary_sha256'],
            manifest_sha256=pins['manifest_sha256'], package_sha256=pins['package_sha256'],
            auditor_sha256=AUDITOR, builder_sha256=BUILDER_FILE, target_execution=False, guest_3d=False)
    need(re.fullmatch('[a-f0-9]{64}', review['review_sha256']), 'review identity')
    replay(build, review, m['compiler_sha256'], pins['binary_sha256'])
    package(build, m)


def verify(args):
    pins = p.validate(read(args.pins), args.pins_sha256)
    ref, build = args.reference.resolve(strict=True), args.build.resolve(strict=True)
    need(not ref.samefile(build) and same(p.measurement(build), pins), 'package measurements')
    old = binding(args.evidence, ref)
    m = parse(seal(build/'runtime/MANIFEST.json', pins['manifest_sha256']))
    manifest(old, m, pins)
    verified(ref, build, m, pins)
    return pins, legacy(args.evidence)


def receipt(directory, pins, pins_sha256):
    return dict(schema='native15-cpu-only-v1', pins_sha256=pins_sha256, source=p.SOURCE,
                reference_sha256=p.REFERENCE, binary_sha256=pins['binary_sha256'],
                manifest_sha256=pins['manifest_sha256'], qemu_sha256=QEMU,
                runner_sha256=digest(directory/'runner.log'), normalized_log_sha256=NORMAL,
                retired=262144, calls=32, physical_execution=False)


def controls(c, args, pins):
    c.seal(args.kernel, *c.interval.STOCK['kernel'])
    c.seal(args.base, *c.interval.STOCK['base'])
    c.initrd(args.packed)
    for name in ('runner.log', 'new-stock.cow', 'cpu07.json'):
        need(not (args.left/name).samefile(args.right/name), 'same control input')
    need(c.control(args.left) == c.control(args.right), 'control mismatch')
    for folder in (args.left, args.right):
        need(same(parse(read(folder/'cpu07.json')), receipt(folder, pins, args.pins_sha256)), 'CPU binding')
    need(digest(args.left/'runner.log') != digest(args.right/'runner.log'), 'reused timing record')
    plan = c.target(b''.join(a.encode('ascii')+b'\0' for a in c.profile()))
    return dict(cpu_controls=2, original_inputs=c.interval.STOCK, fresh_cow_sha256=c.COW,
                normalized_log_sha256=NORMAL, proposed_target=plan, retired=262144, calls=32,
                disk_read=0, disk_written=0, accounting_fault=0)


def common(parser):
    parser.add_argument('--evidence', type=Path, default=ROOT.parent)
    for name in ('reference', 'build', 'pins'):
        parser.add_argument('--'+name, type=Path, required=True)
    parser.add_argument('--pins-sha256', required=True)


def review(args):
    locations = (args.kernel, args.packed, args.base, args.left, args.right)
    need(all(locations) or not any(locations), 'all five control inputs or none')
    pins, c = verify(args)
    report = dict(package=pins, pins_sha256=args.pins_sha256, reference_contract_sha256=PHYSICAL,
                  reference_audit_sha256=PREVIOUS_AUDIT, reference_manifest_sha256=REFERENCE_MANIFEST,
                  source_export=EXPORT, commands=161, streams=322, expected_nonzero=46,
                  cpu_controls=0, physical_execution=False, target_authorized=False, guest_3d=False)
    if all(locations):
        report.update(controls(c, args, pins))
    return report


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    common(cli)
    for key in ('kernel', 'packed', 'base', 'left', 'right'):
        cli.add_argument('--'+key, type=Path)
    try:
        print(json.dumps(review(cli.parse_args()), indent=2))
    except (OSError, ValueError, TypeError, KeyError, IndexError, AttributeError, tarfile.TarError):
        cli.error('Native15 stock candidate verification failed')
