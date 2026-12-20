#!/usr/bin/env python3
"""GPU submit opt-in, compiler and audit gates. Local synthetic records only."""
import argparse
import ast
import contextlib
import copy
import io
import json
from pathlib import Path
import shlex
import sys
import unittest
from unittest.mock import patch
from types import SimpleNamespace

import installed1280_builder_gates as prior

g = prior.gate
OPTIONS = ['--cpu-profile=experimental-amd64-v1', '--native-cache=dense-two-way',
           '--fixed-cache-diagnostics', '--with-installed1280', '--with-gpu-submits']
FLAGS = g.CPU_FLAGS + g.CACHE_FLAGS + [g.FLAG, g.INSTALLED_FLAG, g.SUBMIT_FLAG]
OFF = b'''virtio-gpu: standard negotiation, split header, actual-capset boundary PASS
virtio-gpu: legacy capset version zero and strict response bounds PASS
virtio-gpu: resource lifetime, transfer, query shadow and 64-bit fence PASS
virtio-gpu: address wrap, rings, host aliases, permissions, SG overlap and padding PASS
virtio-gpu: timeout consumes once, quarantines, retains backing through reset PASS
virtio-gpu: failed backend creation consumes once and requires reset PASS
virtio-gpu: config events, stock output-only cursor queue, descriptor rejection PASS
virtio-gpu regression: PASS (contract double; no physical/guest rendering claim)
'''
SYMBOL = b'  2501: 00000000004078d0    56 FUNC    GLOBAL DEFAULT    5 skr_virtio_gpu_submit_stats\n'


def parse(options, *, optimized=0):
    argv = ['builder', '--source', 'src', '--tree', 'a'*40, '--commit', 'b'*40, '--output-dir', 'out',
            '--source-bundle', 'pkg', '--source-bundle-sha256', 'd'*64, *options]
    nodes = prior.block('parser = ', 'diagnostics = None')
    program = compile(ast.Module(body=nodes, type_ignores=[]), 'builder', 'exec', optimize=optimized)
    ns = dict(sys=sys, argparse=argparse, Path=Path, __doc__='dry run')
    with patch('sys.argv', argv), contextlib.redirect_stderr(io.StringIO()):
        exec(program, ns)
    return ns['args']


class Selector(unittest.TestCase):
    def test_exact_explicit_option(self):
        self.assertIs(parse([]).with_gpu_submits, False)
        self.assertIs(parse(OPTIONS[:-1]).with_gpu_submits, False)
        self.assertIs(parse(OPTIONS).with_gpu_submits, True)
        split = ['--cpu-profile', 'experimental-amd64-v1', '--native-cache', 'dense-two-way']
        self.assertIs(parse(split+OPTIONS[2:]).with_gpu_submits, True)
        variants = [OPTIONS[:i]+OPTIONS[i+1:] for i in range(4)]
        variants += [OPTIONS+[key] for key in OPTIONS]
        variants += [OPTIONS[:-1]+[key] for key in ('--with-gpu', '--with-gpu-submits=0')]
        variants += [OPTIONS+['--with-gpu'], OPTIONS+['--cpu-p=experimental-amd64-v1'],
                     ['--cpu-profile=conservative', *OPTIONS[1:]], [OPTIONS[0], '--native-cache=direct', *OPTIONS[2:]]]
        for opts in variants:
            with self.subTest(opts=opts), self.assertRaises(SystemExit):
                parse(opts)
        for level in (1, 2):
            with self.assertRaises(SystemExit):
                parse(OPTIONS, optimized=level)

    def test_expanded_plan_and_native_objects(self):
        loop = next(n for n in prior.tree.body if isinstance(n, ast.For) and
                    'native-virgl-presenter' in ast.unparse(n.iter))
        for enabled in (False, True):
            calls = {}
            def run(name, args, **kw):
                calls[name] = args
            ns = dict(args=parse(OPTIONS if enabled else OPTIONS[:-1]), run=run, obj=Path('objects'),
                      flags=['cc'], objects=[], X=Path('native'), fixed_diagnostics=g,
                      common=['make'], M=Path('out'), makefile=SimpleNamespace(write_text=lambda data: None),
                      cpu_flags=g.CPU_FLAGS, cache_flags=g.CACHE_FLAGS, cpu_libraries=[])
            prior.evaluate([loop]+prior.block('installed_deps =', 'if args.fixed_cache_diagnostics:'), **ns)
            expected = FLAGS if enabled else FLAGS[:-1]
            self.assertIn('REPLAY_CPU_FLAGS='+' '.join(expected), calls.pop('build-integrated-runtime'))
            self.assertEqual(len(calls), 4)
            self.assertEqual({name for name, args in calls.items() if g.SUBMIT_FLAG in args},
                             {'compile-'+k for k in g.SUBMIT_OBJECTS} if enabled else set())

    def test_default_and_mixed_macro_refusals(self):
        guard = next(n for n in prior.tree.body if isinstance(n, ast.FunctionDef) and
                     n.name == 'guard_default_fixed_cache')
        guard = prior.evaluate([guard], CC='/cc', shlex=shlex)[guard.name]
        words = ['cc', *FLAGS, *dict.fromkeys(g.ABI_SOURCES+g.SUBMIT_SOURCES)]
        def check(argv, enabled=True):
            return g.compile_abi(argv, True, g.ABI_SOURCES, Path('/source'), gpu_submits=enabled)
        check(words)
        with self.assertRaises(RuntimeError):
            check(words, False)
        for flag in (g.SUBMIT_FLAG, '-D'+g.SUBMIT_MACRO, '-U'+g.SUBMIT_MACRO,
                     '-D'+g.SUBMIT_MACRO+'=0', '-Wp,'+g.SUBMIT_FLAG):
            with self.assertRaises(RuntimeError):
                guard(('/cc '+flag+' source/virtio_gpu.c -o out').encode())
            with self.assertRaises(RuntimeError):
                check(words+[flag])
        for item in [*g.SUBMIT_SOURCES, g.SUBMIT_FLAG]:
            with self.subTest(item=item), self.assertRaises(RuntimeError):
                check([w for w in words if w != item])
        for flag in ('-DSKR_DIAGNOSTIC_GPU_BACKING=1', '-imacros', '@other'):
            with self.assertRaises(RuntimeError):
                check(words+[flag])
        for name in g.CLI_OPTIONS:
            fixture = prior.prior.cli_fixture()
            fixture[name].stderr += g.SUBMIT_PREFIX + b'0\n'
            with self.assertRaises(RuntimeError):
                g.cli_outputs(fixture)

    def test_default_package_shape(self):
        nodes = [n for n in prior.tree.body if isinstance(n, ast.If) and
                 ast.unparse(n.test) == 'args.with_gpu_submits' and
                 ('features_compiled' in ast.unparse(n) or 'receipt[' in ast.unparse(n))]
        self.assertEqual(len(nodes),2)
        for enabled in (False,True):
            manifest = dict(build_arguments=dict(with_gpu_submits=enabled),features_compiled=[])
            receipt = {}
            prior.evaluate(nodes, args=SimpleNamespace(with_gpu_submits=enabled), fixed_diagnostics=g,
                           manifest=manifest, receipt=receipt)
            self.assertEqual(manifest['features_compiled'], [g.SUBMIT_FEATURE] if enabled else [])
            self.assertEqual(manifest['build_arguments'], {'with_gpu_submits':True} if enabled else {})
            self.assertEqual(receipt, manifest['build_arguments'])


class Recorded(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        # The installed1280 suite replaces every Git invocation with a fixture.
        f = prior.RecordedAudit
        f.setUpClass()
        cls.addClassCleanup(f.doClassCleanups)
        cls.addClassCleanup(f.tearDownClass)
        cls.f = f
        for filename in [*g.SUBMIT_FILES, g.INSTALLED_C, g.INSTALLED_C[:-1]+'h']:
            path = f.source / filename
            path.parent.mkdir(parents=True, exist_ok=True)
            if not path.exists():
                path.write_bytes(b'/* recorded source */')
        (f.source/g.SUBMIT_HEADERS[1]).write_text('#include "skrillex/virtio_gpu.h"\n')
        native = f.metadata['provenance']['native_source']
        for name in g.SUBMIT_OBJECTS:
            path = f.output/'native-source'/(name+'.c')
            path.write_text('#include "virtio_gpu_virgl.h"\n')
            next(e for e in native['files'] if e['path']==path.name)['sha256'] = g.file_sha(path)
            row = next(r for r in f.commands if r['name']=='compile-'+name)
            row['argv'][1:1] = [g.SUBMIT_FLAG, '-I'+str(f.source/'include'), '-I'+str(f.source/'tools/virgl')]
        words = [f.words[0], *prior.opts, g.SUBMIT_FLAG,
                 *(name for name in g.SUBMIT_SOURCES if name not in f.words), *f.words[1:]]
        row = next(r for r in f.commands if r['name']=='build-integrated-runtime')
        row['argv'] = ['make', 'REPLAY_CPU_FLAGS='+' '.join(FLAGS)]
        stream = f.output/'build-integrated-runtime.stdout'
        stream.write_text(shlex.join(words)+'\n')
        row['stdout_sha256'] = g.file_sha(stream)
        for path in (f.target,f.binary):
            path.write_bytes(b'non-executable fixture\0skr_virtio_gpu_submit_stats\0'+g.SUBMIT_PREFIX)
        f.metadata['runtime_binary_sha256'] = g.file_sha(f.binary)
        f.metadata.update(g.installed1280_inputs(words, True, f.source))
        f.metadata['provenance'] = g.provenance(f.output, f.source, f.compiler, f.commands, f.binary,
            f.libraries, f.objects, native, 'c'*64, [f.output/'libraries'], gpu_submits=True)
        def run(name, argv, **kw):
            stdout = {'native-virtio-gpu':OFF, 'gpu-submit-off':OFF, 'gpu-submit-on':g.SUBMIT_MARKER+OFF,
                      'gpu-submit-symbols':SYMBOL}.get(name,b'')
            if '-o' in argv:
                Path(argv[argv.index('-o')+1]).write_text(name)
            (f.output/(name+'.stdout')).write_bytes(stdout)
            (f.output/(name+'.stderr')).write_bytes(b'')
            f.commands.append(dict(name=name, argv=argv, cwd=str(f.source), exit_code=0,
                              stdout_sha256=g.digest(stdout),stderr_sha256=g.digest(b'')))
        run('native-virtio-gpu',['qemu-aarch64','-cpu','cortex-a57','recorded'])
        f.metadata['gpu_submits'] = g.build_submit_controls(run,f.output,f.source,f.compiler,f.binary,f.commands)
        cls.report = g.audit(f.output,f.source,f.commit,f.tree,f.metadata,f.commands,
                             installed1280=True,gpu_submits=True)
        f.metadata['audit'] = cls.report

    def test_gate_requires_exact_profile_and_inventory(self):
        f = self.f
        self.assertEqual(self.report['additional_command_count'], 17)
        self.assertEqual(self.report['expanded_compile']['gpu_submits'],f.metadata['gpu_submits'])
        for installed, gpu in [(True,False),(False,True),(False,False)]:
            with self.assertRaises(RuntimeError):
                g.audit_compile_inputs(f.output,f.source,f.metadata,f.commands,installed1280=installed,gpu_submits=gpu)
        for group,key,value in [('gpu_submits','enabled',1), ('gpu_submits','macro',g.SUBMIT_FLAG[:-1]+'0'),
                                ('gpu_submits','source_files',{}), ('gpu_submits','version',2)]:
            meta = copy.deepcopy(f.metadata)
            meta[group][key] = value
            with self.assertRaises(RuntimeError):
                g.audit_compile_inputs(f.output,f.source,meta,f.commands,installed1280=True,gpu_submits=True)

    def test_adapter_and_control_mutations(self):
        f = self.f
        for key in ('compile-replay-native-output','compile-native-virgl-presenter',
                    'compile-native-output-device','build-gpu-submit-on','build-integrated-runtime'):
            commands = copy.deepcopy(f.commands)
            argv = next(row for row in commands if row['name']==key)['argv']
            if g.SUBMIT_FLAG in argv:
                argv.remove(g.SUBMIT_FLAG)
            elif key=='build-integrated-runtime':
                argv.clear()
            else:
                argv.append(g.SUBMIT_FLAG)
            with self.subTest(command=key), self.assertRaises(RuntimeError):
                g.audit_compile_inputs(f.output,f.source,f.metadata,commands,installed1280=True,gpu_submits=True)
        for key, data in [('gpu-submit-on',OFF),('gpu-submit-on',g.SUBMIT_MARKER+OFF.replace(b'legacy',b'old')),
                          ('gpu-submit-symbols',SYMBOL.replace(b'GLOBAL',b'LOCAL')),
                          ('gpu-submit-symbols',SYMBOL*2)]:
            commands = copy.deepcopy(f.commands)
            row = next(r for r in commands if r['name']==key)
            path = f.output/(key+'.stdout')
            original = path.read_bytes()
            try:
                path.write_bytes(data)
                row['stdout_sha256'] = g.digest(data)
                with self.assertRaises(RuntimeError):
                    g.submit_controls(f.output,f.source,f.compiler,f.binary,commands)
            finally:
                path.write_bytes(original)

    def test_receipt_manifest_audit_binding(self):
        f = self.f
        def save(path, data):
            path.write_text(json.dumps(data))
        audit = f.output/'fixed-cache-diagnostics-audit.json'
        runtime = f.output/'runtime'
        save(f.output/'fixed-cache-diagnostics.json',f.metadata)
        save(audit,self.report)
        save(runtime/audit.name,self.report)
        core = dict(cpu_profile='experimental-amd64-v1', native_cache={'profile':'dense-two-way'},
                    fixed_cache_diagnostics=f.metadata,commands=f.commands,physical_execution=False,
                    installed1280_sources=f.metadata['installed1280_sources'])
        qualification = f.output/'qualification-receipt.json'
        save(qualification,dict(core,source_commit=f.commit,source_tree=f.tree,package_created=False,
             with_gpu_submits=True,binary_sha256=g.file_sha(f.binary),**{'pass':True}))
        g.audit_submit_binding(f.output,f.metadata,self.report,package=False)
        with self.assertRaises(RuntimeError):
            g.audit_submit_binding(f.output,f.metadata,self.report,package=True)
        qualification.unlink()
        manifest = dict(core, schema='p1-integrated-native-runtime-v2',
                  skrillex_commit=f.commit,skrillex_tree=f.tree,
                  build_arguments=dict(with_installed1280=True,fixed_cache_diagnostics=True,with_gpu_submits=True,
                                       cpu_profile='experimental-amd64-v1', native_cache='dense-two-way'),
                  features_compiled=[g.SUBMIT_FEATURE,'optional-fixed-cache-diagnostics-v2','optional-hosted-installed1280'],
                  files=[{'path':path,'sha256':g.file_sha(runtime/path)}
                         for path in ('bin/linux_direct16',audit.name)])
        for change in ['ok','flag','feature','audit','digest','argument','adapter','macro','binary','duplicate','stale']:
            m = copy.deepcopy(manifest)
            if change == 'flag': m['build_arguments']['with_gpu_submits'] = 1
            if change == 'argument': m['build_arguments']['with_installed1280'] = False
            if change == 'feature': m['features_compiled'].remove(g.SUBMIT_FEATURE)
            if change == 'duplicate': m['features_compiled'].append(g.SUBMIT_FEATURE)
            if change == 'audit': m['fixed_cache_diagnostics']['audit']['pass'] = False
            if change == 'adapter': m['installed1280_sources'] = {}
            if change == 'macro': m['fixed_cache_diagnostics']['gpu_submits']['macro'] = '-Dother'
            if change == 'binary': m['files'][0]['sha256'] = '0'*64
            path = runtime/'MANIFEST.json'
            save(path,m)
            save(f.output/'bundle-receipt.json',dict(with_gpu_submits=True,with_installed1280=True,
                 binary_sha256=g.file_sha(f.binary),manifest_sha256=g.file_sha(path) if change!='digest' else '0'*64))
            if change == 'stale': save(runtime/audit.name,dict(self.report,version=0))
            try:
                with self.subTest(change=change):
                    ctx = contextlib.nullcontext() if change=='ok' else self.assertRaises(RuntimeError)
                    with ctx:
                        g.audit_submit_binding(f.output,f.metadata,self.report,package=True)
            finally:
                save(runtime/audit.name,self.report)


if __name__ == '__main__':
    unittest.main(verbosity=2)
