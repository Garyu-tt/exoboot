#!/usr/bin/env python3
"""Exercise actual builder and ABI policy with synthetic records. No compiler, Git or QEMU."""
import argparse
import ast
import contextlib
import copy
import hashlib
import io
import os
from pathlib import Path
import shlex
import subprocess
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

import fixed_cache_diagnostic_builder_gates as prior

gate = prior.gate
tree = ast.parse(prior.BUILDER.read_text())
baseline_mk = '4a66e91fa00b1d0011e8427c086a77d5a117b903f16656f1b5b23a5fdf6c9efd'
opts = ['-DSKR_X64_SYSTEM_CANONICAL_PAIR', '-DSKR_REPLAY_GPU_VIRGL', '-DSKR_REPLAY_HOST_OUTPUT',
        '-DSKR_REPLAY_KERNEL_ZSTD', gate.INSTALLED_FLAG, gate.INSTALLED_C]


def evaluate(nodes, **namespace):
    exec(compile(ast.Module(body=nodes, type_ignores=[]), str(prior.BUILDER), 'exec'), namespace)
    return namespace


def block(start, end):
    rows = tree.body
    at = next(i for i, n in enumerate(rows) if ast.unparse(n).startswith(start))
    stop = next(i for i, n in enumerate(rows) if i > at and ast.unparse(n).startswith(end))
    return rows[at:stop]


class Plans(unittest.TestCase):
    def test_parser(self):
        required = ['--source', 'src', '--tree', 'a'*40, '--commit', 'b'*40, '--output-dir', 'out',
                    '--source-bundle', 'pkg', '--source-bundle-sha256', 'd'*64]
        nodes = block('parser = ', 'if args.fixed_cache_diagnostics and')
        def check(extra):
            argv = ['builder'] + required + extra
            with patch('sys.argv', argv), contextlib.redirect_stderr(io.StringIO()):
                return evaluate(nodes, argparse=argparse, Path=Path, sys=SimpleNamespace(argv=argv),
                                __doc__='dry')['args'].with_installed1280
        self.assertFalse(check([]))
        self.assertTrue(check(['--with-installed1280']))
        for wrong in (['--with-installed1280']*2, ['--with-inst'], ['--installed1280']):
            with self.assertRaises(SystemExit):
                check(wrong)

    def test_default_and_selected_make(self):
        for on in (False, True):
            for diagnostic in (False, True):
                calls = []
                class Output:
                    def write_text(self, data):
                        self.text = data
                makefile = Output()
                def run(name, args, **kw):
                    calls.append((name, args))
                flags = gate.CPU_FLAGS + gate.CACHE_FLAGS + ([gate.FLAG] if diagnostic else [])
                evaluate(block('installed_deps =', 'if args.fixed_cache_diagnostics:'),
                         args=SimpleNamespace(with_installed1280=on, fixed_cache_diagnostics=diagnostic),
                         run=run, common=['make'], M=Path('output'), makefile=makefile,
                         fixed_diagnostics=gate, cpu_flags=gate.CPU_FLAGS, cache_flags=gate.CACHE_FLAGS,
                         cpu_libraries=[], objects=[])
                self.assertEqual(len(calls), 1)
                self.assertEqual(calls[0][0], 'build-integrated-runtime')
                self.assertEqual(makefile.text.count('$(INSTALLED1280) '), int(on))
                original = makefile.text.replace('$(INSTALLED1280) ', '')
                self.assertEqual(gate.digest(original.encode()), baseline_mk)
                expected = flags + ([gate.INSTALLED_FLAG] if on else [])
                self.assertIn('REPLAY_CPU_FLAGS='+' '.join(expected), calls[0][1])
                self.assertEqual(str(calls[0][1][-1]), 'output/aarch64/linux_direct16')

    def test_existing_builder_assertions_required(self):
        guard = next(n for n in tree.body if isinstance(n, ast.If) and
                     ast.unparse(n.test) == 'args.with_installed1280 and (not __debug__)')
        for enabled in (False, True):
            for level in (0, 1, 2):
                parser = SimpleNamespace(error=lambda message: self.fail(message))
                program = compile(ast.Module(body=[guard],type_ignores=[]), 'guard', 'exec', optimize=level)
                expected = self.assertRaises(AssertionError) if enabled and level else contextlib.nullcontext()
                with expected:
                    exec(program, dict(args=SimpleNamespace(with_installed1280=enabled),parser=parser))

    def test_default_manifest_and_receipt(self):
        nodes = [n for n in tree.body if isinstance(n, ast.If) and
                 ast.unparse(n.test) == 'args.with_installed1280' and
                 ('features_compiled' in ast.unparse(n) or 'receipt[' in ast.unparse(n))]
        self.assertEqual(len(nodes), 2)
        for enabled in (False, True):
            manifest = {'build_arguments': {'with_installed1280': enabled}, 'features_compiled': []}
            receipt = {}
            evaluate(nodes, manifest=manifest, receipt=receipt, args=SimpleNamespace(with_installed1280=enabled),
                     installed_manifest={'installed1280_sources': {'adapter': 'hash'}})
            if enabled:
                self.assertTrue(receipt['with_installed1280'])
                self.assertEqual(manifest['features_compiled'], ['optional-hosted-installed1280'])
                self.assertIn('installed1280_sources', manifest)
            else:
                self.assertEqual(manifest, {'build_arguments': {}, 'features_compiled': []})
                self.assertEqual(receipt, {})

    def test_compiler_refusals(self):
        fn = next(n for n in tree.body if isinstance(n, ast.FunctionDef) and n.name == 'guard_default_fixed_cache')
        guard = evaluate([fn], CC='/cc', shlex=shlex)[fn.name]
        self.assertEqual(gate.installed1280_inputs([], False, Path('.')), {})
        for word in (gate.INSTALLED_FLAG, gate.INSTALLED_C, '-DSKR_REPLAY_INSTALLED1280=0',
                     '-USKR_REPLAY_INSTALLED1280'):
            with self.assertRaises(RuntimeError):
                gate.installed1280_inputs([word], False, Path('.'))
            with self.assertRaises(RuntimeError):
                guard(('/cc '+word+' -o out').encode())
        for entry in opts:
            for words in ([x for x in opts if x != entry], opts+[entry]):
                with self.assertRaises(RuntimeError):
                    gate.installed1280_inputs(words, True, Path('.'))

    def test_synthetic_control_plan(self):
        nodes = [n for n in tree.body if isinstance(n, ast.FunctionDef) and n.name in ('qualify_installed','qualify_installed1280')]
        usage = (b'SKRILLEX_EXPERIMENTAL_AMD64_V1\nUsage: runtime [--installed1280] '
                 b'[--gpu-virgl=gl|gles] [--gpu-output=HOST_OPTIONS] [--native-kernel-zstd] '
                 b'[--disk-zstd=BASE] [--disk-cow=FILE --disk-cow-limit-mib=N]\nnative replay total syncs=0\n')
        for mutation in ('none', 'missing-cap', 'stale-layout', 'cow-before-refusal', 'changed-base',
                         'wrong-output', 'truncated-usage'):
            with self.subTest(mutation=mutation), tempfile.TemporaryDirectory() as tmp:
                folder = Path(tmp)
                kernel, base, raw, cow = [folder / x for x in ('k', 'z', 'r', 'installed.cow')]
                for path in (kernel, base, raw):
                    path.write_bytes(b'X')
                def file_sha(path):
                    if path.name == 'installed-initrd':
                        self.assertEqual(path.stat().st_size, 38792704)
                        return 'synthetic extent'
                    return hashlib.sha256(path.read_bytes()).hexdigest()
                calls = []
                def run(name, args, rc, timeout):
                    calls.append(name)
                    self.assertEqual(args[0], 'qemu-fixture')
                    self.assertEqual(timeout, 60)
                    if rc == 2:
                        if mutation == 'cow-before-refusal':
                            cow.write_bytes(b'!')
                        response = usage[:-2] if mutation == 'truncated-usage' else usage
                        return prior.completed(stderr=response, status=rc)
                    self.assertEqual(rc, 3)
                    self.assertEqual(args[3:6], ['1280', '200', 'native'])
                    self.assertIn('--installed1280', args)
                    self.assertIn('--graphics-boot-budget', args)
                    self.assertIn('--disk-cow-limit-mib=128', args)
                    self.assertNotIn('--profile16', args)
                    self.assertFalse(any(x.startswith('--gpu-') for x in map(str, args)))
                    if mutation == 'changed-base':
                        base.write_bytes(b'!')
                    cow.write_bytes(b'header')
                    stderr = (b'hosted-layout=installed1280 installer-capable=0 ram-mib=1280 mapped=1342177280 '
                              b'e820-ram=1341784064 kernel=1 initrd=38792704 initrd-at=4df01000\n'
                              b'virtio-blk mode=rw bytes=1024\nvirtio-blk backend=zstd overlay-cap=134217728 '
                              b'original-sha256=' + file_sha(raw).encode() + b'\n' +
                              b'native-kernel-zstd load=...\n'*4 + b'stop=guest halted\n')
                    if mutation == 'missing-cap':
                        stderr = stderr.replace(b'134217728 ', b'1 ')
                    if mutation == 'stale-layout':
                        stderr = stderr.replace(b'4df01000', b'5df01000')
                    return prior.completed(b'EZIBCD\0' if mutation == 'wrong-output' else b'EvIBCD\0', stderr, rc)
                qualify = evaluate(nodes, os=os, file_sha=file_sha)['qualify_installed1280']
                args = (run, ['qemu-fixture'], kernel, folder, base, raw, file_sha(raw), usage)
                if mutation == 'none':
                    receipt = qualify(*args)
                    self.assertFalse(receipt['gpu_opened'])
                    self.assertEqual(len(set(calls)), 9)
                else:
                    with self.assertRaises(RuntimeError):
                        qualify(*args)


class RecordedAudit(prior.FullAuditTests):
    @classmethod
    def setUpClass(cls):
        def fake_git(command, **kwargs):
            if command[:3] != ['git', '-C', str(cls.source)]:
                raise RuntimeError('unexpected process')
            tail = command[3:]
            if tail[:1] == ['rev-parse']:
                return ('a' if tail[-1] == 'HEAD' else 'b')*40
            if tail == ['ls-files', '-z']:
                return '\0'.join(p.relative_to(cls.source).as_posix() for p in cls.source.rglob('*') if p.is_file())
            if tail[0] in ('init', 'add', '-c', 'status'):
                return ''
            raise RuntimeError('unexpected fixture command')
        stop = patch.object(subprocess, 'check_output', side_effect=fake_git)
        stop.start()
        cls.addClassCleanup(stop.stop)
        super().setUpClass()

    def test_selected_audit(self):
        for filename in (gate.INSTALLED_C, gate.INSTALLED_C[:-1]+'h'):
            (self.source / filename).write_bytes(b'/* stand-in */')
        command = copy.deepcopy(self.commands)
        metadata = copy.deepcopy(self.metadata)
        words = self.words[:1]+opts+self.words[1:]
        meta = metadata['provenance']
        meta['expanded_compile'] = words
        meta['compiled_sources'][str(self.source / gate.INSTALLED_C)] = gate.file_sha(self.source / gate.INSTALLED_C)
        metadata.update(gate.installed1280_inputs(words, True, self.source))
        stream = self.output / 'build-integrated-runtime.stdout'
        original = stream.read_bytes()
        try:
            stream.write_text(shlex.join(words)+'\n')
            next(row for row in command if row['name']=='build-integrated-runtime')['stdout_sha256'] = gate.file_sha(stream)
            params = (self.output, self.source, self.commit, self.tree, metadata, command)
            with self.assertRaises(RuntimeError):
                gate.audit(*params)
            result = gate.audit(*params, installed1280=True)
            self.assertTrue(result['pass'])
            self.assertEqual(result['expanded_compile']['installed1280_sources'], metadata['installed1280_sources'])
            (self.source / (gate.INSTALLED_C[:-1]+'h')).write_text('changed')
            with self.assertRaises(RuntimeError):
                gate.audit(*params, installed1280=True)
        finally:
            stream.write_bytes(original)


if __name__ == '__main__':
    unittest.main(verbosity=2)
