#!/usr/bin/env python3
"""Synthetic 1216 MiB builder and submit audit checks. No external processes."""
import ast
import contextlib
import io
import os
from pathlib import Path
import shlex
import subprocess
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

import gpu_submit_builder_gates as gpu

old, gate = gpu.prior, gpu.g
NEW, OLD = '--with-installed1216', '--with-installed1280'
OPTIONS = [NEW if arg == OLD else arg for arg in gpu.OPTIONS]
FLAG = '-DSKR_REPLAY_INSTALLED1216=1'
COMMON = 'tools/linux/replay_installed.h'
HEADER = 'tools/linux/replay_installed1216.h'
SOURCES = (gate.INSTALLED_C, HEADER, COMMON)
LAYOUT = ('hosted-layout=installed1216 installer-capable=0 ram-mib=1216 mapped=1275068416 '
          'e820-ram=1274675200 kernel=1 initrd=38792704 initrd-at=49f01000')
CONTROL = dict(synthetic_initrd_sha256='a6a4bf314d4045fccc4fae1ac17505f041918bfa6b1f53cca04c20f4fe6af351',
               layout=LAYOUT, cow_bytes=6, gpu_opened=False, whole_guest_boot=False, physical_execution=False)


def functions(*names, **namespace):
    nodes = [n for n in old.tree.body if isinstance(n, ast.FunctionDef) and n.name in names]
    return old.evaluate(nodes, **namespace)


class Plans(unittest.TestCase):
    def setUp(self):
        deny = patch.object(subprocess, 'Popen', side_effect=AssertionError('unexpected process'))
        deny.start()
        self.addCleanup(deny.stop)

    def test_exact_selector_and_gpu_requirements(self):
        for args in ([], [OLD], [NEW], OPTIONS, OPTIONS[:-1], gpu.OPTIONS,
                     ['--cpu-profile', 'experimental-amd64-v1', '--native-cache', 'dense-two-way', *OPTIONS[2:]]):
            selection = gpu.parse(args)
            self.assertIs(selection.with_installed1216, NEW in args)
            self.assertIs(selection.with_installed1280, OLD in args)
            self.assertIs(selection.with_gpu_submits, '--with-gpu-submits' in args)
        bad = [[NEW, OLD], [OLD, NEW], [NEW, NEW], ['--installed1216'], [NEW+'=0'], [NEW[:-1]],
               [NEW, NEW[:-1]], OPTIONS+[OLD], OPTIONS+[NEW[:-1]], OPTIONS+['--with-gpu'],
               ['--cpu-profile=conservative', *OPTIONS[1:]], [OPTIONS[0], '--native-cache=direct', *OPTIONS[2:]]]
        bad += [OPTIONS[:i]+OPTIONS[i+1:] for i in range(4)] + [OPTIONS+[x] for x in OPTIONS]
        for args in bad:
            with self.subTest(args=args), self.assertRaises(SystemExit):
                gpu.parse(args)
        for args in ([NEW], OPTIONS):
            for level in (1, 2):
                with self.assertRaises(SystemExit):
                    gpu.parse(args, optimized=level)

    def test_auditor_selector_before_file_access(self):
        def parse(args):
            argv = ['audit', '--output-dir', 'out', '--source', 'src', '--tree', 'a'*40, '--commit', 'b'*40]
            with patch('sys.argv', argv+args), contextlib.redirect_stderr(io.StringIO()), \
                    contextlib.redirect_stdout(io.StringIO()), patch.object(gate, 'load_record', return_value={}) as load, \
                    patch.object(gate, 'audit', return_value={}) as audit, patch.object(gate, 'audit_submit_binding'):
                try:
                    gate.main()
                except SystemExit:
                    load.assert_not_called()
                    raise
                return audit.call_args.kwargs
        submit = '--with-gpu-submits'
        for args in ([NEW], [NEW, submit]):
            selected = parse(args)
            self.assertIs(selected['installed1216'], True)
            self.assertIs(selected['installed1280'], False)
            self.assertIs(selected['gpu_submits'], submit in args)
        for args in ([NEW, OLD], [NEW, OLD, submit], [submit], [NEW, NEW], [NEW[:-1]],
                     [NEW, NEW[:-1]], [NEW, submit, submit], [NEW, '--with-gpu']):
            with self.subTest(args=args), self.assertRaises(SystemExit):
                parse(args)

    def test_make_and_usage(self):
        self.assertEqual(gate.INSTALLED1216_FLAG, FLAG)
        checks = [n for n in old.tree.body if isinstance(n, ast.If) and
                  'usage.stderr.count' in ast.unparse(n.test) and 'installed' in ast.unparse(n.test)]
        for args in ([NEW], OPTIONS[:-1], OPTIONS):
            parsed = gpu.parse(args)
            plan = {}
            old.evaluate(old.block('installed_deps =', 'if args.fixed_cache_diagnostics:'), args=parsed,
                         run=lambda name, argv, **kw: plan.update({name: argv}), common=['make'], M=Path('output'),
                         makefile=SimpleNamespace(write_text=lambda text: plan.update(makefile=text)),
                         fixed_diagnostics=gate, cpu_flags=gate.CPU_FLAGS if len(args)>1 else [],
                         cache_flags=gate.CACHE_FLAGS if len(args)>1 else [], cpu_libraries=[], objects=[])
            self.assertEqual(plan['makefile'].count('$(INSTALLED1216) '), 1)
            self.assertEqual(gate.digest(plan['makefile'].replace('$(INSTALLED1216) ', '').encode()), old.baseline_mk)
            expected = (gate.CPU_FLAGS+gate.CACHE_FLAGS+[gate.FLAG] if len(args)>1 else [])+[FLAG]
            if parsed.with_gpu_submits:
                expected.append(gate.SUBMIT_FLAG)
            words = plan['build-integrated-runtime']
            self.assertEqual([x for x in words if str(x).startswith('REPLAY_CPU_FLAGS=')],
                             ['REPLAY_CPU_FLAGS='+' '.join(expected)])
            for line in (b'[--installed1216]', b'', b'[--installed1280]', b'[--installed1216]'*2,
                         b'[--installed1216] [--installed1280]'):
                ctx = contextlib.nullcontext() if line == b'[--installed1216]' else self.assertRaises(RuntimeError)
                with self.subTest(line=line), ctx:
                    old.evaluate(checks, args=parsed, usage=SimpleNamespace(stderr=line))

    def test_manifest_and_receipt_shape(self):
        nodes = [n for n in old.tree.body if isinstance(n, ast.If) and
                 ast.unparse(n.test) in ('args.with_installed1216', 'args.with_installed1280') and
                 ('features_compiled' in ast.unparse(n) or 'receipt[' in ast.unparse(n))]
        for enabled in (None, '1280', '1216'):
            chosen = {} if not enabled else {'with_installed'+enabled: True}
            sources = {} if not enabled else {'installed'+enabled+'_sources': {'adapter': 'hash'}}
            args = dict(with_installed1280=enabled == '1280', with_installed1216=enabled == '1216')
            manifest = dict(build_arguments=args.copy(), features_compiled=[])
            receipt = {}
            old.evaluate(nodes, manifest=manifest, receipt=receipt, args=SimpleNamespace(**args),
                         installed_manifest=sources)
            self.assertEqual(receipt, chosen)
            feature = ['optional-hosted-installed'+enabled] if enabled else []
            self.assertEqual(manifest, dict(build_arguments=chosen, features_compiled=feature, **sources))

    def test_qualification_receipt_uses_selected_control(self):
        # Evaluate the real dispatch and save() nodes. Nothing following the save runs.
        dispatch = [n for n in old.tree.body if isinstance(n, ast.If) and
                    any(ast.unparse(n.test) == 'args.with_installed'+x and
                        'qualify_installed'+x in ast.unparse(n) for x in ('1216', '1280'))]
        save = next(n for n in old.tree.body if isinstance(n, ast.If) and
                    ast.unparse(n.test) == 'not args.package').body[0]
        for options in ([], [OLD], [NEW], OPTIONS):
            args = gpu.parse(options)
            layout = '1216' if NEW in options else '1280' if OLD in options else None
            result = {}
            source = {} if not layout else {'installed'+layout+'_sources': {'adapter': 'hash'}}
            data = SimpleNamespace(read_bytes=lambda: b'fixture')
            old.evaluate(dispatch+[save], args=args, installed_manifest=source,
                         qualify_installed1280=lambda *x: 'old', qualify_installed1216=lambda *x: CONTROL,
                         kernel=None, binary=data, CC=data, CXX=data, run=None, qemu=[], base=None, raw=None,
                         block_cli=None, packed={'original_sha256': 'x'}, usage=SimpleNamespace(stderr=b'usage'),
                         save=lambda filename, payload: result.update({filename:payload}), sha=gate.digest,
                         COMMIT='a'*40, TREE='b'*40, xmanifest={}, commands=[], cpu_flags=[], cache_identity={},
                         continuation_gates=[], artifact_verification={}, native_source_mode='fixture',
                         native_digest='x', diagnostic_manifest={})
            receipt = result['qualification-receipt.json']
            expected = {} if not layout else {'installed'+layout+'_sources': {'adapter': 'hash'},
                        'installed'+layout+'_control': CONTROL if layout == '1216' else 'old'}
            if layout == '1216':
                expected['with_installed1216'] = True
            self.assertEqual({k:v for k,v in receipt.items() if 'installed' in k}, expected)
            self.assertIs(receipt.get('with_gpu_submits'), True if options == OPTIONS else None)
            self.assertIs(receipt['physical_execution'], False)

    def test_inventory_and_cross_profile_rejections(self):
        guard = functions('guard_default_fixed_cache', CC='/cc', shlex=shlex)['guard_default_fixed_cache']
        words = [FLAG if x == gate.INSTALLED_FLAG else x for x in old.opts]
        with tempfile.TemporaryDirectory() as name:
            src = Path(name)
            (src/COMMON).parent.mkdir(parents=True)
            legacy = [gate.INSTALLED_C, gate.INSTALLED_C[:-1]+'h']
            def pins(paths):
                return {p: gate.file_sha(src/p) for p in paths}
            for path in legacy:
                (src/path).write_text(path)
            self.assertEqual(gate.installed_inputs([], False, False, src), {})
            self.assertEqual(gate.installed_inputs(old.opts, True, False, src), {'installed1280_sources':pins(legacy)})
            (src/HEADER).write_text(HEADER)
            with self.assertRaises(RuntimeError):
                gate.installed_inputs(words, False, True, src)
            with self.assertRaises(RuntimeError):
                gate.installed_inputs(old.opts, True, False, src)
            (src/COMMON).write_text(COMMON)
            self.assertEqual(gate.installed_inputs(old.opts, True, False, src),
                             {'installed1280_sources':pins(legacy+[COMMON])})
            self.assertEqual(gate.installed_inputs(words, False, True, src), {'installed1216_sources':pins(SOURCES)})
            for a, b in ((True, True), (False, False), (True, False), (False, 1), (0, True)):
                with self.assertRaises(RuntimeError):
                    gate.installed_inputs(words, a, b, src)
            for extra in (FLAG, FLAG[:-1]+'0', '-USKR_REPLAY_INSTALLED1216', gate.INSTALLED_C,
                          'tools/linux/replay_installed1216.c'):
                with self.assertRaises(RuntimeError):
                    guard(('/cc '+extra+' -o out').encode())
            wrong = [words[:i]+words[i+1:] for i in range(len(words))]
            wrong += [words+[x] for x in words+[gate.INSTALLED_FLAG, '-USKR_REPLAY_INSTALLED1280',
                                               FLAG[:-1]+'0', '-USKR_REPLAY_INSTALLED1216']]
            for args in wrong:
                with self.subTest(args=args), self.assertRaises(RuntimeError):
                    gate.installed_inputs(args, False, True, src)
            for path in SOURCES:
                (src/path).unlink()
                with self.assertRaises(RuntimeError):
                    gate.installed_inputs(words, False, True, src)
                (src/path).write_text(path)

    def test_synthetic_layout_and_refusals(self):
        usage = (b'Usage: runtime [--installed1216] [--gpu-virgl=gl|gles] [--gpu-output=HOST_OPTIONS] '
                 b'[--native-kernel-zstd] [--disk-zstd=BASE] [--disk-cow=FILE --disk-cow-limit-mib=N]\n')
        for problem in ('ok', 'missing-option', 'wrong-usage', 'premature-cow', 'stale-ram', 'stale-mapping',
                        'stale-e820', 'stale-initrd', 'duplicate-layout', 'cow-cap', 'no-cow', 'base', 'stdout'):
            with self.subTest(problem=problem), tempfile.TemporaryDirectory() as name:
                folder = Path(name)
                kernel, base, raw, cow = [folder/p for p in ('k', 'z', 'r', 'installed.cow')]
                for path in kernel, base, raw:
                    path.write_bytes(b'X')
                def file_sha(path):
                    if path.name != 'installed-initrd' or problem == 'ok':
                        return gate.file_sha(path)
                    self.assertEqual(path.stat().st_size, 38792704)
                    return CONTROL['synthetic_initrd_sha256']
                calls = {}
                def run(name, args, rc, timeout):
                    self.assertEqual(timeout, 60)
                    self.assertTrue(name.startswith('native-installed1216-'))
                    self.assertNotIn(name, calls)
                    calls[name] = args
                    if rc == 2:
                        if problem == 'premature-cow':
                            cow.write_bytes(b'!')
                        return old.prior.completed(stderr=usage[:-1] if problem == 'wrong-usage' else usage, status=2)
                    self.assertEqual((name, rc), ('native-installed1216-zstd-cow', 3))
                    self.assertEqual(args[3:6], ['1216', '200', 'native'])
                    self.assertEqual(args.count('--installed1216'), 1)
                    for item in ('--disk-zstd='+str(base), '--disk-cow='+str(cow), '--disk-cow-limit-mib=128',
                                 '--graphics-boot-budget', '--native-kernel-zstd'):
                        self.assertIn(item, args)
                    self.assertFalse(any(str(x).startswith(('--gpu-', '--installed1280', '--profile16')) for x in args))
                    if problem != 'no-cow':
                        cow.write_bytes(b'header')
                    if problem == 'base':
                        base.write_bytes(b'!')
                    layout = {'stale-ram': LAYOUT.replace('ram-mib=1216', 'ram-mib=1280'),
                              'stale-mapping': LAYOUT.replace('1275068416', '1342177280'),
                              'stale-e820': LAYOUT.replace('1274675200', '1341784064'),
                              'stale-initrd': LAYOUT.replace('49f01000', '4df01000'),
                              'duplicate-layout': LAYOUT+'\n'+LAYOUT}.get(problem, LAYOUT)
                    stderr = (layout+'\nvirtio-blk mode=rw bytes=1024\nvirtio-blk backend=zstd overlay-cap=134217728 '
                              'original-sha256='+file_sha(raw)+'\n'+'native-kernel-zstd load=...\n'*4+'stop=guest halted\n')
                    if problem == 'cow-cap':
                        stderr = stderr.replace('134217728 ', '134217727 ')
                    return old.prior.completed(b'bad' if problem == 'stdout' else b'EvIBCD\0', stderr.encode(), rc)
                fn = functions('qualify_installed1216', 'qualify_installed', os=os, file_sha=file_sha)
                args = (run, ['fixture'], kernel, folder, base, raw, file_sha(raw),
                        usage.replace(b'[--gpu-output=HOST_OPTIONS]', b'') if problem == 'missing-option' else usage)
                if problem != 'ok':
                    with self.assertRaises(RuntimeError):
                        fn['qualify_installed1216'](*args)
                    continue
                self.assertEqual(fn['qualify_installed1216'](*args), CONTROL)
                expected = ('missing duplicate mixed ram no-initrd raw-rw uncapped unbound-output '
                            'foreign-layout foreign-ram zstd-cow').split()
                self.assertEqual(set(calls), {'native-installed1216-'+name for name in expected})
                foreign = calls['native-installed1216-foreign-layout']
                self.assertEqual(foreign[3], '1216')
                self.assertIn('--installed1280', foreign)
                self.assertNotIn('--installed1216', foreign)
                self.assertIn('--installed1216', calls['native-installed1216-foreign-ram'])
                self.assertEqual(calls['native-installed1216-foreign-ram'][3], '1280')


if __name__ == '__main__':
    unittest.main(verbosity=2)
