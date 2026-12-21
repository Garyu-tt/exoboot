#!/usr/bin/env python3
"""Test actual opt-in parser/auditor with recorded stand-ins, never a compiler,
QEMU, runtime or guest. Git only creates a source-identity fixture. Also use -O.
"""
from pathlib import Path
import argparse
import ast
import contextlib
import copy
import importlib.util
import io
import shlex
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
BUILDER = ROOT / 'tools/p1/build_integrated_native_runtime_v2.py'
spec = importlib.util.spec_from_file_location('fixed_cache_diagnostics', ROOT / 'tools/p1/fixed_cache_diagnostics.py')
gate = importlib.util.module_from_spec(spec)
spec.loader.exec_module(gate)
CONTROL_STDERR = b'native replay total syncs=100\n'


def completed(stdout=b'', stderr=b'', status=0):
    return subprocess.CompletedProcess([], status, stdout, stderr)


def snapshot(number, final=False):
    calls, retired = (5, 15380) if final else (number, number * 4000)
    raw = (f'runtime-stats final={int(final)} mode=native elapsed-ns={number * 100} clock-valid=1 '
           f'retired={retired} calls={calls} rip=0000000000000c00 results={calls} '
           f'native-blocks={number * 2} cache-hits={number * 2} counter-overflow=0 status=3 accounting-fault=0')
    values = dict.fromkeys(gate.FIELDS, 0)
    values.update(lookups=number * 4, hit_prefix=number * 2, misses=number * 2, miss_empty=number * 2,
                  prefix_probes=number * 2, prefix_matches=number * 2, lift_attempts=number * 2,
                  emit_attempts=number * 2, emit_success=number * 2, emitter_calls=number * 2)
    fixed = (f'fixed-cache-stats version=2 final={int(final)} retired={retired} calls={calls} ' +
             ' '.join(f'{key}={values[key]}' for key in gate.FIELDS) + ' overflow=0')
    progress = f'progress retired={retired} calls={calls} rip=0000000000000c00'
    return (raw + '\n' + fixed + '\n').encode(), (progress + '\n').encode()


def cli_fixture():
    stdout, plain, progress = b'Z' * 3073 + b'cI', b'', b''
    for i in (1, 2, 3):
        stats, yielded = snapshot(i)
        plain += yielded
        progress += yielded + stats
    final, _ = snapshot(4, True)
    plain += b'stop=fixture\n'
    progress += b'stop=fixture\n' + final
    return {'plain': completed(stdout, plain, 3), 'progress': completed(stdout, progress, 3),
            'final': completed(stdout, final, 3), 'seeded': completed(stdout, final + b'sensitive-diagnostics=omitted\n', 3),
            'duplicate': completed(stderr=b'usage\n', status=2), 'invalid': completed(stderr=b'usage\n', status=2)}


class BuilderTests(unittest.TestCase):
    def test_actual_parser_and_early_refusals(self):
        tree = ast.parse(BUILDER.read_text())
        nodes = [node for node in tree.body if
                 (isinstance(node, ast.Assign) and isinstance(node.targets[0], ast.Name) and node.targets[0].id == 'parser') or
                 (isinstance(node, ast.Expr) and isinstance(node.value, ast.Call) and isinstance(node.value.func, ast.Attribute) and
                  isinstance(node.value.func.value, ast.Name) and node.value.func.value.id == 'parser')]
        namespace = {'argparse': argparse, 'Path': Path, '__doc__': 'recorded builder tests'}
        exec(compile(ast.Module(body=nodes, type_ignores=[]), str(BUILDER), 'exec'), namespace)
        parser = namespace['parser']
        required = ['--source', 'source', '--commit', 'a' * 40, '--tree', 'b' * 40,
                    '--source-bundle', 'source.bundle', '--source-bundle-sha256', 'c' * 64, '--output-dir', 'absent']
        self.assertFalse(parser.parse_args(required).fixed_cache_diagnostics)
        validation = next(node for node in tree.body if isinstance(node, ast.If) and
                          isinstance(node.test, ast.BoolOp) and 'args.fixed_cache_diagnostics' in ast.unparse(node.test))
        program = compile(ast.Module(body=[validation], type_ignores=[]), str(BUILDER), 'exec')
        for cpu in ('conservative', 'experimental-amd64-v1'):
            for cache in ('direct', 'two-way', 'dense-two-way'):
                args = parser.parse_args(required + ['--fixed-cache-diagnostics', '--cpu-profile', cpu, '--native-cache', cache])
                with self.subTest(cpu=cpu, cache=cache), contextlib.redirect_stderr(io.StringIO()):
                    if cpu == 'experimental-amd64-v1' and cache == 'dense-two-way':
                        exec(program, {'args': args, 'parser': parser})
                    else:
                        with self.assertRaises(SystemExit): exec(program, {'args': args, 'parser': parser})
        self.assertLess(tree.body.index(validation), next(i for i, node in enumerate(tree.body) if
                        isinstance(node, ast.Assign) and ast.unparse(node).startswith('S = args.source')))

    def test_default_expanded_command_guard(self):
        tree = ast.parse(BUILDER.read_text())
        node = next(n for n in tree.body if isinstance(n, ast.FunctionDef) and n.name == 'guard_default_fixed_cache')
        namespace = {'shlex': shlex, 'CC': Path('/cc')}
        exec(compile(ast.Module(body=[node], type_ignores=[]), str(BUILDER), 'exec'), namespace)
        check = namespace[node.name]
        check(b'/cc -include tests/x64_native_fixed_cache_config.h source/x64_run.c -o runtime\n')
        for flag in [gate.FLAG, '-D' + gate.MACRO, '-D' + gate.MACRO + '=0', '-U' + gate.MACRO,
                     '@hidden', '-imacros=hidden', '-Wp,-Dhidden', 'hidden.i', '-include hidden.h']:
            with self.subTest(flag=flag), self.assertRaises(RuntimeError):
                check(('/cc ' + flag + ' source/x64_run.c -o runtime\n').encode())
        with self.assertRaises(RuntimeError): check(b'')

    def test_flags_match_existing_builder_and_stay_out_of_common(self):
        tree = ast.parse(BUILDER.read_text())
        profile = next(n for n in tree.body if isinstance(n, ast.FunctionDef) and n.name == 'native_cache_profile')
        namespace = {}
        exec(compile(ast.Module(body=[profile], type_ignores=[]), str(BUILDER), 'exec'), namespace)
        self.assertEqual(gate.CACHE_FLAGS, namespace['native_cache_profile']('dense-two-way')['flags'])
        flags = next(n for n in tree.body if isinstance(n, ast.Assign) and
                     isinstance(n.targets[0], ast.Name) and n.targets[0].id == 'diagnostic_flags')
        for enabled in (False, True):
            namespace = {'args': argparse.Namespace(fixed_cache_diagnostics=enabled), 'fixed_diagnostics': gate}
            exec(compile(ast.Module(body=[flags], type_ignores=[]), str(BUILDER), 'exec'), namespace)
            self.assertEqual(namespace['diagnostic_flags'], [gate.FLAG] if enabled else [])
        self.assertIn('cpu_flags+cache_flags+diagnostic_flags', BUILDER.read_text())
        self.assertNotIn('diagnostic_flags', next(ast.unparse(n) for n in tree.body if
                         isinstance(n, ast.Assign) and isinstance(n.targets[0], ast.Name) and n.targets[0].id == 'common'))


class ProtocolTests(unittest.TestCase):
    def test_original_cli_assertions_and_v2(self):
        result = gate.cli_outputs(cli_fixture())
        self.assertTrue(result['default_progress_equivalence'])
        self.assertEqual(result['aggregates']['progress']['snapshots'], 4)
        self.assertEqual(len(gate.FIELDS), 28)

    def test_exact_native_markers_and_off_on_parity(self):
        numeric = completed(gate.NUMERIC_MARKER + b'\n')
        stdout = b'\n'.join(gate.NATIVE_MARKERS) + b'\n'
        gate.control_outputs(numeric, completed(stdout, CONTROL_STDERR), completed(stdout, CONTROL_STDERR))
        for marker in gate.NATIVE_MARKERS:
            for changed in (stdout.replace(marker + b'\n', b''), stdout + marker + b'\n',
                            stdout.replace(marker, marker + b' suffix')):
                with self.subTest(marker=marker), self.assertRaises(RuntimeError):
                    gate.control_outputs(numeric, completed(changed, CONTROL_STDERR), completed(changed, CONTROL_STDERR))
        for broken in (completed(stdout + b'changed', CONTROL_STDERR), completed(stdout, b'warning')):
            with self.assertRaises(RuntimeError): gate.control_outputs(numeric, completed(stdout, CONTROL_STDERR), broken)
        with self.assertRaises(RuntimeError):
            gate.control_outputs(completed(gate.NUMERIC_MARKER.replace(b'3 independent', b'28 independent')),
                                 completed(stdout, CONTROL_STDERR), completed(stdout, CONTROL_STDERR))

    def test_counter_schema_numeric_and_partition_refusals(self):
        original = cli_fixture()['progress'].stderr
        mutations = [
            original.replace(b'version=2', b'version=1'), original.replace(b'overflow=0\n', b'overflow=1\n'),
            original.replace(b'lookups=4 ', b'lookups=-1 '), original.replace(b'lookups=4 ', b'lookups=04 '),
            original.replace(b'lookups=4 ', b'lookups=18446744073709551616 '),
            original.replace(b'lookups=4 ', b'lookups=4 extra=0 '),
            original.replace(b'lookups=4 ', b'lookups=4 lookups=4 '),
            original.replace(b'lookups=4 ', b''), original.replace(b'lookups=4 ', b'lookups=5 '),
            original.replace(b'miss_empty=2 ', b'miss_empty=1 '),
            original.replace(b'prefix_probes=2 ', b'prefix_probes=1 '),
            original.replace(b'emit_success=2 ', b'emit_success=1 '),
            original.replace(b'emitter_calls=2 ', b'emitter_calls=3 '),
            original.replace(b'overflow_executions=0 ', b'overflow_executions=1 '),
            original.replace(b'lift_failures=0 ', b'lift_failures=100 '),
            original.replace(b'full_fetch_short=0 ', b'full_fetch_short=1 '),
            original.replace(b'fetch_ad_retries=0 ', b'fetch_ad_retries=1 '),
            original.replace(b'fixed-cache-stats version=2 final=0 retired=4000', b'fixed-cache-stats version=2 final=1 retired=4000'),
            original.replace(b'fixed-cache-stats version=2 final=0 retired=4000', b'fixed-cache-stats version=2 final=0 retired=3999'),
            original.replace(b'fixed-cache-stats ', b'gap\nfixed-cache-stats ', 1),
            original + snapshot(4, True)[0],
            original.replace(b'mode=native', b'mode=reference'), original.replace(b'accounting-fault=0', b'accounting-fault=1'),
            original.replace(b'clock-valid=1', b'clock-valid=0'), original.replace(b'elapsed-ns=300', b'elapsed-ns=1'),
        ]
        for index, mutated in enumerate(mutations):
            with self.subTest(case=index), self.assertRaises(RuntimeError): gate.aggregate_output(mutated)

    def test_original_cli_regressions_are_not_hidden(self):
        mutations = [('plain', 'stdout', b'changed'), ('plain', 'stderr', b'runtime-stats final=1\n'),
                     ('progress', 'stderr', b'incomplete'), ('final', 'stderr', snapshot(4, True)[0] * 2),
                     ('seeded', 'stderr', snapshot(4, True)[0]),
                     ('seeded', 'stderr', snapshot(4, True)[0] + b'sensitive-diagnostics=omitted rax=01\n'),
                     ('invalid', 'returncode', 3), ('duplicate', 'stdout', b'X')]
        for name, key, value in mutations:
            result = cli_fixture(); setattr(result[name], key, value)
            with self.subTest(name=name, key=key), self.assertRaises(RuntimeError): gate.cli_outputs(result)
        result = cli_fixture()
        for name in ('plain', 'progress'):
            result[name].stderr = result[name].stderr.replace(b' rip=0000000000000c00', b'')
        with self.assertRaises(RuntimeError): gate.cli_outputs(result)

    def test_uniform_compiler_macro_sources_and_opaque_inputs(self):
        source = Path('/recorded-source')
        words = ['/cc', *gate.CPU_FLAGS, *gate.CACHE_FLAGS, gate.FLAG, *gate.ABI_SOURCES, '-o', '/runtime']
        gate.compile_abi(words, True, gate.ABI_SOURCES, source)
        gate.compile_abi(words + [gate.CPU_FLAGS[0]], True, gate.ABI_SOURCES, source)
        mutations = [words + [gate.FLAG], [x for x in words if x != gate.FLAG]]
        for flag in gate.CPU_FLAGS + gate.CACHE_FLAGS:
            name = flag[2:].split('=')[0]
            mutations += [words + ['-U' + name], words + ['-D' + name + '=0']]
        for flag in ('-D' + gate.MACRO, '-D' + gate.MACRO + '=0', '-U' + gate.MACRO):
            mutations.append([flag if x == gate.FLAG else x for x in words])
        for path in gate.ABI_SOURCES:
            mutations.append([x for x in words if x != path])
            mutations.append([path + '.o' if x == path else x for x in words])
        for extra in ('@hidden', 'hidden.i', '-include=hidden', '-imacros=hidden', '-Wp,-Dhidden', '-specs=hidden'):
            mutations.append(words + [extra])
        mutations.append(words + ['-include', 'hidden.h'])
        for index, mutated in enumerate(mutations):
            with self.subTest(case=index), self.assertRaises(RuntimeError):
                gate.compile_abi(mutated, True, gate.ABI_SOURCES, source)


class FullAuditTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temporary = tempfile.TemporaryDirectory(prefix='fixed-cache-audit-recorded-')
        cls.root = Path(cls.temporary.name)
        cls.source, cls.output = cls.root / 'source', cls.root / 'output'
        cls.source.mkdir(); cls.output.mkdir()
        for name in set(gate.SOURCE_PATHS + gate.CORE_SOURCES + ['tools/linux/replay_net.c', 'tests/x64_native_fixed_cache_config.h',
                                           'tests/x64_native_fixed_cache_arena.c']):
            path = cls.source / name; path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text('/* Recorded stand-in, never compiled. */\n')
        (cls.source / gate.SOURCE_PATHS[0]).write_text('\n'.join('X(' + name + ')' for name in gate.FIELDS))
        def git(*args):
            return subprocess.check_output(['git', '-C', str(cls.source), *args], text=True, stderr=subprocess.DEVNULL).strip()
        git('init', '-q'); git('add', '.')
        git('-c', 'user.name=Recorded tests', '-c', 'user.email=recorded@example.invalid', 'commit', '-qm', 'recorded fixture')
        cls.commit, cls.tree = git('rev-parse', 'HEAD'), git('rev-parse', 'HEAD^{tree}')
        cls.compiler = cls.output / 'recorded-compiler'; cls.compiler.write_bytes(b'Not an executable compiler\n')
        cls.commands, cls.expected_cli = [], cli_fixture()
        def run(name, args, expected=0, cwd=cls.source, **unused):
            argv = list(map(str, args)); stdout, stderr, status = b'', b'', expected
            if '-o' in argv:
                target = Path(argv[argv.index('-o') + 1]); target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(('recorded binary, not executable: ' + name).encode())
            if name == 'fixed-cache-numeric': stdout = gate.NUMERIC_MARKER + b'\n'
            if name in ('fixed-cache-off', 'fixed-cache-on'):
                stdout, stderr = b'\n'.join(gate.NATIVE_MARKERS) + b'\n', CONTROL_STDERR
            if name.startswith('fixed-cache-cli-'):
                fixture = cls.expected_cli[name.removeprefix('fixed-cache-cli-')]
                stdout, stderr, status = fixture.stdout, fixture.stderr, fixture.returncode
            if name == 'build-integrated-runtime': stdout = (shlex.join(argv) + '\n').encode()
            for stream, data in [('stdout', stdout), ('stderr', stderr)]:
                (cls.output / (name + '.' + stream)).write_bytes(data)
            cls.commands.append({'name': name, 'argv': argv, 'cwd': str(cwd), 'exit_code': status,
                                 'stdout_sha256': gate.digest(stdout), 'stderr_sha256': gate.digest(stderr)})
            return subprocess.CompletedProcess(argv, status, stdout, stderr)
        cls.libraries = []
        for name in ['libskrillex-x87-softfloat.a', 'libskrillex-softfloat.a', 'libslirp.so.0', 'libvirglrenderer.so.1',
                     'libepoxy.so.0', 'libEGL.so.1', 'libGLESv2.so.2', 'libevdev.a', 'libzstd.a']:
            path = cls.output / 'libraries' / name; path.parent.mkdir(exist_ok=True)
            path.write_bytes(('recorded library: ' + name).encode()); cls.libraries.append(path)
        soname = cls.output / 'libraries/libslirp.so.0'
        soname.rename(soname.with_name('libslirp.so.0.4.0'))
        soname.symlink_to('libslirp.so.0.4.0')
        cls.metadata = gate.build_controls(run, cls.output, cls.source, cls.compiler, gate.CPU_FLAGS,
                                            cls.libraries[:2], gate.CORE_SOURCES)
        cls.objects, native_files = [], []
        compat = cls.output / 'native-drm-headers-compat.h'
        compat.write_bytes(b'#include <xf86drmMode.h>\n#undef bool\n#undef true\n#undef false\n')
        adapter_common = ['-O2', '-mcpu=cortex-a57', '-mno-outline-atomics', '-Wall', '-Wextra']
        for name in gate.OBJECT_NAMES:
            source = (cls.source / 'tools/linux/replay_net.c' if name == 'replay_net' else
                      cls.output / ('nvgldemo' if name.startswith('nvgldemo_') else 'native-source') / (name + '.c'))
            source.parent.mkdir(exist_ok=True)
            if name != 'replay_net': source.write_text('/* Recorded adapter source. */\n')
            if name == 'replay-native-output':
                source.write_text('#include "adapter-shared.h"\n')
                (source.parent / 'adapter-shared.h').write_text('/* Independent transitive header. */\n')
            if name in gate.OBJECT_NAMES[10:14]: native_files.append({'path': source.name, 'sha256': gate.file_sha(source)})
            obj = cls.output / 'objects' / (name + '.o')
            flags = adapter_common + (['-std=c11', '-Werror', '-Wpedantic'] if name == 'replay_net' else
                ['-std=gnu11', '-DEGL_NO_PLATFORM_SPECIFIC_TYPES=1', '-DGL_GLEXT_PROTOTYPES=1',
                 '-DEGL_EGLEXT_PROTOTYPES=1', '-DNVGLDEMO_HAS_DEVICE=1'])
            if name in gate.OBJECT_NAMES[10:14]: flags += ['-Werror']
            if name == 'nvgldemo_win_egldevice': flags += ['-include', compat]
            run('compile-host-net-scope' if name == 'replay_net' else 'compile-' + name,
                [cls.compiler, *flags, '-c', source, '-o', obj])
            cls.objects.append(obj)
        cls.target, cls.binary = cls.output / 'make/aarch64/linux_direct16', cls.output / 'runtime/bin/linux_direct16'
        cls.words = [str(cls.compiler), *gate.CPU_FLAGS, *gate.CACHE_FLAGS, gate.FLAG, '-include',
                     'tests/x64_native_fixed_cache_config.h', *gate.ABI_SOURCES,
                     *map(str, cls.objects), *map(str, cls.libraries), gate.CPU_FLAGS[0], '-ldl', '-lm',
                     '-Wl,--gc-sections', '-Wl,-rpath-link,' + str(cls.output / 'libraries'), '-o', str(cls.target)]
        run('build-integrated-runtime', cls.words)
        cls.binary.parent.mkdir(parents=True); cls.binary.write_bytes(cls.target.read_bytes())
        cls.metadata.update(gate.runtime_controls(run, cls.output, ['qemu-aarch64', '-cpu', 'cortex-a57'], cls.binary,
                                                   lambda **unused: bytearray(4096)))
        cls.metadata['provenance'] = gate.provenance(cls.output, cls.source, cls.compiler, cls.commands, cls.binary,
            cls.libraries, cls.objects, {'files': native_files, 'commit': 'a' * 40, 'tree': 'b' * 40}, 'c' * 64,
            [cls.output / 'libraries'])

    @classmethod
    def tearDownClass(cls): cls.temporary.cleanup()

    def test_complete_recorded_audit(self):
        result = gate.audit(self.output, self.source, self.commit, self.tree, self.metadata, self.commands)
        self.assertTrue(result['pass']); self.assertFalse(result['full_artifact_audit'])
        self.assertEqual(result['additional_command_count'], 12)

    def test_mutated_input_bytes_fail_closed(self):
        paths = [self.binary, self.target, self.compiler, self.libraries[0], self.libraries[-1], self.objects[0],
                 self.source / 'tools/linux/replay.c', self.output / 'fixed-cache-diagnostics/on',
                 self.output / 'fixed-cache-diagnostics/synthetic', self.output / 'fixed-cache-cli-progress.stderr',
                 self.output / 'build-integrated-runtime.stdout', self.output / 'native-source/native-virgl-presenter.c',
                 self.output / 'native-source/adapter-shared.h']
        for path in paths:
            original = path.read_bytes()
            try:
                path.write_bytes(original + b' changed')
                with self.subTest(path=path), self.assertRaises(RuntimeError):
                    gate.audit(self.output, self.source, self.commit, self.tree, self.metadata, self.commands)
            finally: path.write_bytes(original)

    def test_manifest_and_record_provenance_fail_closed(self):
        for mutation in ('macro', 'version', 'fields', 'object-inventory', 'library-inventory', 'source-pin', 'binary-pin'):
            meta = copy.deepcopy(self.metadata)
            if mutation == 'macro': meta['macro'] = '-D' + gate.MACRO + '=0'
            if mutation == 'version': meta['version'] = 1
            if mutation == 'fields': meta['fields'] = meta['fields'][:-1]
            if mutation == 'object-inventory': meta['provenance']['objects']['/renamed.o'] = 'a' * 64
            if mutation == 'library-inventory': meta['provenance']['link_libraries']['/renamed.a'] = 'a' * 64
            if mutation == 'source-pin': meta['provenance']['source_commit'] = '0' * 40
            if mutation == 'binary-pin': meta['runtime_binary_sha256'] = '0' * 64
            with self.subTest(mutation=mutation), self.assertRaises(RuntimeError):
                gate.audit(self.output, self.source, self.commit, self.tree, meta, self.commands)
        for mutation in ('missing', 'duplicate', 'status', 'different-cli', 'wrong-object-source', 'stream-hash'):
            commands = copy.deepcopy(self.commands)
            if mutation == 'missing': commands = [r for r in commands if r['name'] != 'fixed-cache-on']
            if mutation == 'duplicate': commands.append(commands[0])
            if mutation == 'status': next(r for r in commands if r['name'] == 'fixed-cache-on')['exit_code'] = 1
            if mutation == 'different-cli': next(r for r in commands if r['name'] == 'fixed-cache-cli-progress')['argv'][-1] = '--invalid'
            if mutation == 'wrong-object-source':
                record = next(r for r in commands if r['name'] == 'compile-replay-native-output')
                record['argv'][record['argv'].index('-c') + 1] = '/renamed.c'
            if mutation == 'stream-hash': next(r for r in commands if r['name'] == 'build-integrated-runtime')['stdout_sha256'] = '0' * 64
            with self.subTest(mutation=mutation), self.assertRaises(RuntimeError):
                gate.audit(self.output, self.source, self.commit, self.tree, self.metadata, commands)

    def test_hidden_linker_and_forced_header_inputs_refused_before_cli(self):
        path = self.output / 'build-integrated-runtime.stdout'
        original = path.read_bytes()
        variants = [self.words + ['-Wl,-rpath-link,' + str(self.output / 'libraries') + ',--whole-archive,/unknown/mixed.a,--no-whole-archive'],
                    self.words + ['-Wl,@hidden'], self.words + ['/unknown/renamed.bin']]
        for words in variants:
            commands, metadata = copy.deepcopy(self.commands), copy.deepcopy(self.metadata)
            raw = (shlex.join(words) + '\n').encode()
            metadata['provenance']['expanded_compile'] = words
            next(r for r in commands if r['name'] == 'build-integrated-runtime')['stdout_sha256'] = gate.digest(raw)
            try:
                path.write_bytes(raw)
                with self.subTest(words=words[-1]), self.assertRaises(RuntimeError):
                    gate.audit_compile_inputs(self.output, self.source, metadata, commands)
            finally: path.write_bytes(original)
        commands = copy.deepcopy(self.commands)
        next(r for r in commands if r['name'] == 'compile-replay-native-output')['argv'] += ['-include', '/unknown/abi.h']
        with self.assertRaises(RuntimeError): gate.audit_compile_inputs(self.output, self.source, self.metadata, commands)
        header = self.output / 'native-source/adapter-shared.h'
        original_header = header.read_bytes()
        try:
            header.write_bytes(b'#include "replay_stats.h"\n')
            with self.assertRaises(RuntimeError):
                gate.audit_compile_inputs(self.output, self.source, self.metadata, self.commands)
        finally: header.write_bytes(original_header)

    def test_pre_execution_copy_and_checkout_identity(self):
        original = self.binary.read_bytes()
        try:
            self.binary.write_bytes(original + b' substituted copy')
            with self.assertRaises(RuntimeError):
                gate.audit_compile_inputs(self.output, self.source, self.metadata, self.commands)
        finally: self.binary.write_bytes(original)
        for mutation in ('cwd', '-C/another-checkout', '--directory=/another-checkout'):
            commands = copy.deepcopy(self.commands)
            record = next(row for row in commands if row['name'] == 'build-integrated-runtime')
            if mutation == 'cwd': record['cwd'] = '/another-checkout'
            else: record['argv'].append(mutation)
            with self.subTest(mutation=mutation), self.assertRaises(RuntimeError):
                gate.audit_compile_inputs(self.output, self.source, self.metadata, commands)


if __name__ == '__main__': unittest.main(verbosity=2)
