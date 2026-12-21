"""Synthetic fail-closed checks. Optional archive tests never run QEMU."""
import copy
import json
import os
from pathlib import Path
from types import SimpleNamespace
import tempfile
import unittest

import candidate07 as c
import cpu_control07 as cpu
import pins07 as p

EVIDENCE = Path(os.environ.get('EXO_EVIDENCE', c.ROOT.parent))


def simulated():
    fields = p.measurement()
    for key in fields:
        if fields[key] is None:
            fields[key] = 123456 if key == 'binary_bytes' else p.sha(key.encode())
    return fields


def commands():
    baseline = [dict(name='base-'+str(i), exit_code=2 if i < 46 else 0) for i in range(156)]
    baseline[70]['name'] = 'build-integrated-runtime'
    return baseline, copy.deepcopy(baseline[:71] + [dict(name=n, exit_code=0) for n in c.EXTRA] + baseline[71:])


def manifests():
    pins = simulated()
    prev, new = commands()
    old = dict(schema='p1-integrated-native-runtime-v2', skrillex_commit=p.SOURCE, skrillex_tree=p.TREE,
               cpu_profile='experimental-amd64-v1', cpu_profile_flags=['cpu'],
               source_bundle_sha256='bundle', exoboot_source=dict(commit=c.EXPORT),
               native_source_archive_sha256='export', compiler_sha256='cc', cxx_compiler_sha256='cxx',
               base_egl_manifest_sha256='egl', base_virgl_manifest_sha256='virgl',
               installed1280_sources={'adapter': 'hash'}, installed1280_control={'layout': 'installed1280'},
               features_compiled=['optional-hosted-installed1280'], commands=prev,
               physical_execution=False, guest_modified=False, original_kernel_unchanged=True, donor_unchanged=True,
               build_arguments=dict(source=c.SOURCE_DIR, commit=p.SOURCE, tree=p.TREE, output_dir='control',
                                    with_installed1280=True, fixed_cache_diagnostics=True, package=True),
               native_cache=dict(profile='dense-two-way', sets=768, arena_bytes=8388608),
               files=[dict(path='lib/'+str(i), sha256='digest') for i in range(8)])
    m = copy.deepcopy(old)
    m['commands'] = new
    m['features_compiled'].append(c.FEATURE)
    m['build_arguments'].update(output_dir='variant', with_gpu_submits=True)
    b = pins['binary_sha256']
    gpu = dict(schema='p1-gpu-submit-stats-v1', version=1, control_count=5, enabled=True,
               macro='-DSKR_DIAGNOSTIC_GPU_SUBMITS=1', runtime_binary_sha256=b,
               control_binaries={'off': 'one', 'on': 'two'}, physical_execution=False,
               guest_rendering_verified=False, control_stdout_sha256=c.OUTPUT.copy(),
               adapter_objects=['native-virgl-presenter', 'replay-native-output'])
    audit = dict(source_commit=p.SOURCE, source_tree=p.TREE, additional_command_count=17,
                 runtime_binary_sha256=b, physical_execution=False,
                 commands_sha256=p.sha(json.dumps(new, sort_keys=True).encode()),
                 expanded_compile={'gpu_submits': copy.deepcopy(gpu)}, **{'pass': True})
    m['fixed_cache_diagnostics'] = dict(enabled=True, version=2, macro='-DSKR_DIAGNOSTIC_FIXED_CACHE=1',
                                     runtime_binary_sha256=b, audit=audit, gpu_submits=gpu)
    return old, m, pins


class Gates(unittest.TestCase):
    def test_published_contract(self):
        pin = p.parse(p.seal(EVIDENCE/c.G07, c.PHYSICAL))
        self.assertEqual(pin['runtime'], {'bytes': 668464, 'sha256': p.REFERENCE})
        self.assertEqual((pin['source'], pin['tree']), (p.SOURCE, p.TREE))
        self.assertEqual(len(pin['controls']), 4)
        self.assertTrue(all(v['status'] == 0 for v in pin['controls']))

    def test_unbound_template_is_inert(self):
        raw = p.read(c.ROOT/'pins.template.json')
        self.assertEqual(p.measurement(), p.parse(raw))
        with self.assertRaises(ValueError):
            p.validate(raw, p.sha(raw))
        # Invalid pins fail before any archive path is resolved.
        with self.assertRaises(ValueError):
            c.verify(SimpleNamespace(pins=c.ROOT/'pins.template.json', pins_sha256=p.sha(raw)))

    def test_pin_digest_and_structure(self):
        fields = simulated()
        data = json.dumps(fields).encode()
        self.assertEqual(p.validate(data, p.sha(data)), fields)
        with self.assertRaises(ValueError):
            p.validate(data+b' ', p.sha(data))
        for key in fields:
            for candidate in (dict(fields, **{key: None}), {k:v for k,v in fields.items() if k != key}):
                raw = json.dumps(candidate).encode()
                with self.subTest(key=key), self.assertRaises(ValueError):
                    p.validate(raw, p.sha(raw))
        for change in (dict(binary_sha256=p.OLD), dict(binary_sha256=p.REFERENCE), dict(binary_bytes=True),
                       dict(binary_sha256=fields['manifest_sha256']), dict(builder=c.REFERENCE_BUILDER),
                       dict(tree=p.SOURCE), dict(unknown=1), dict(binary_sha256='0'*64)):
            raw = json.dumps(dict(fields, **change)).encode()
            with self.assertRaises(ValueError):
                p.validate(raw, p.sha(raw))
        raw = b'{"tree":"duplicate",'+data[1:]
        with self.assertRaises(ValueError):
            p.validate(raw, p.sha(raw))

    def test_commands(self):
        prev, valid = commands()
        c.command_plan(prev, valid)
        for changes in (valid[:-1], list(reversed(valid)), valid[:71]+valid[72:]+valid[71:72]):
            with self.assertRaises(ValueError):
                c.command_plan(prev, changes)
        for i, key, value in [(0, 'exit_code', 3), (0, 'exit_code', 0), (71, 'exit_code', False),
                              (71, 'name', '../outside'), (75, 'name', valid[72]['name'])]:
            changed = copy.deepcopy(valid)
            changed[i][key] = value
            with self.assertRaises(ValueError):
                c.command_plan(prev, changed)

    def test_manifest(self):
        old, valid, pins = manifests()
        c.manifest(old, valid, pins)
        for path, replacement in [
            ('skrillex_commit', '0'*40), ('skrillex_tree', '0'*40), ('source_bundle_sha256', 'other'),
            ('exoboot_source.commit', p.BUILDER), ('compiler_sha256', 'other'), ('guest_modified', True),
            ('native_cache.sets', 1024), ('build_arguments.with_gpu_submits', 1),
            ('build_arguments.with_installed1280', False), ('build_arguments.output_dir', 'control'),
            ('fixed_cache_diagnostics.audit.pass', 1), ('fixed_cache_diagnostics.audit.commands_sha256', ''),
            ('fixed_cache_diagnostics.runtime_binary_sha256', p.REFERENCE),
            ('fixed_cache_diagnostics.gpu_submits.runtime_binary_sha256', p.OLD),
            ('fixed_cache_diagnostics.gpu_submits.enabled', False),
            ('fixed_cache_diagnostics.gpu_submits.control_binaries.on', 'one'),
            ('fixed_cache_diagnostics.gpu_submits.control_stdout_sha256.off', 'stale'),
            ('fixed_cache_diagnostics.audit.expanded_compile.gpu_submits.control_count', 0),
            ('features_compiled', [c.FEATURE]), ('physical_execution', True), ('files', [])]:
            changed = copy.deepcopy(valid)
            parts = path.split('.')
            node = changed
            for key in parts[:-1]:
                node = node[key]
            node[parts[-1]] = replacement
            with self.subTest(field=path), self.assertRaises(ValueError):
                c.manifest(old, changed, pins)

    def test_cpu_argv(self):
        legacy = c.legacy(EVIDENCE)
        self.assertEqual(legacy.NORMAL, c.NORMAL)
        argv = cpu.command(legacy, *map(Path, ('build', 'egl', 'virgl', 'kernel', 'base', 'out')))
        self.assertEqual(argv[10:20], ['1280', '262144', 'native', '--graphics-boot-budget',
            '--max-calls=4096', '--progress=65536', '--installed1280', '--native-kernel-zstd',
            '--runtime-stats', '--code-fingerprint'])
        self.assertEqual(argv[-2:], ['--disk-cow-limit-mib=128', '--cmdline='+legacy.SYSTEM])
        self.assertFalse(any(x.startswith(('--serial', '--gpu', '--input', '--net', '--rng', '--rtc'))
                             for x in argv))
        raw = b''.join(a.encode('ascii')+b'\0' for a in legacy.profile())
        self.assertEqual(legacy.target(raw)['sha256'],
                         'fdbb834aa9efd8de741ffcfb0e60666f1116df6a17f2857148ea6fd03f0a8814')
        with self.assertRaises(ValueError):
            legacy.normalized(b''.join(f' elapsed-ns={n} \n'.encode() for n in range(1, 6)))

    def test_partial_review(self):
        args = SimpleNamespace(kernel=Path('kernel'), packed=None, base=None, left=None, right=None)
        with self.assertRaisesRegex(ValueError, 'all five'):
            c.review(args)

    def test_replay_receipt(self):
        with tempfile.TemporaryDirectory(dir=c.ROOT) as folder:
            build, replay = Path(folder)/'build-01', Path(folder)/'path-difference-01'
            (build/'objects').mkdir(parents=True)
            replay.mkdir()
            commands = []
            for name, count, h in c.REPLAY:
                data = name.encode('ascii')
                (replay/name).write_bytes(data)
                if name != 'linux_direct16':
                    (build/'objects'/name).write_bytes(data)
                commands.append(dict(name=name, argc=count, argv_nul_sha256=h, expected_sha256=p.sha(data)))
            binary = commands[-1]['expected_sha256']
            receipt = dict(schema='native15-gpu-submit-replay-v1', commit=p.SOURCE, tree=p.TREE,
                           guest_execution=False, compiler_sha256='cc', commands=commands)
            record = replay/'receipt.json'
            record.write_text(json.dumps(receipt))
            audit = dict(source_commit=p.SOURCE, source_tree=p.TREE, source_tree_recomputed=True,
                         baseline_binary_sha256=p.REFERENCE, baseline_manifest_sha256=c.REFERENCE_MANIFEST,
                         gpu_submit_counters=1, verified_replay_sha256=p.digest(record))
            c.replay(build, audit, 'cc', binary)
            for stale in (dict(source_tree_recomputed=1), dict(baseline_binary_sha256=binary),
                          dict(verified_replay_sha256=p.OLD), dict(gpu_submit_counters=True)):
                with self.assertRaises(ValueError):
                    c.replay(build, dict(audit, **stale), 'cc', binary)
            with self.assertRaises(ValueError):
                c.replay(build, audit, 'cc', p.REFERENCE)
            (replay/'linux_direct16').write_bytes(b'stale')
            with self.assertRaises(ValueError):
                c.replay(build, audit, 'cc', binary)

    @unittest.skipUnless(os.environ.get('G07_REFERENCE'), 'private G07 package absent')
    def test_reference(self):
        ref = c.binding(EVIDENCE, Path(os.environ['G07_REFERENCE']))
        self.assertEqual(len(ref['commands']), 156)
        self.assertEqual(ref['skrillex_tree'], p.TREE)

    @unittest.skipUnless(os.environ.get('STOCK07_PINS'), 'private candidate absent')
    def test_candidate(self):
        args = SimpleNamespace(reference=Path(os.environ['G07_REFERENCE']), evidence=EVIDENCE,
                               build=Path(os.environ['STOCK07_BUILD']), pins=Path(os.environ['STOCK07_PINS']),
                               pins_sha256=os.environ['STOCK07_PINS_SHA256'])
        pins, _ = c.verify(args)
        self.assertNotIn(pins['binary_sha256'], (p.REFERENCE, p.OLD))


if __name__ == '__main__':
    unittest.main()
