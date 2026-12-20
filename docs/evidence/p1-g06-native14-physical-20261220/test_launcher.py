#!/usr/bin/env python3
"""Synthetic records and optional offline G04 receipts. No supervisor or physical access."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

import make_launcher as m

BOX = Path(os.environ['G06_BUSYBOX'])
LD = Path(os.environ['G06_MUSL'])


def pin(data):
    return {'bytes': len(data), 'sha256': m.digest(data)}


def sample():
    return {
        'schema': 'g06-native14-pins-v1', 'source': m.SOURCE, 'tree': m.TREE,
        'builder': m.BUILDER, 'libraries_unchanged': True, 'runtime': pin(b'fixture'),
        'controls': [{'name': k, 'binary': pin(('fixture' + k).encode()),
                      'run': v[0], 'status': 0, 'stdout': pin(v[1]),
                      'stderr': pin(b'')} for k, v in m.TESTS.items()],
    }


def render(record):
    data = json.dumps(record).encode()
    return m.generate(m.BASE.read_bytes(), data, m.digest(data)).decode('ascii')


# DrvFS lacks Linux ownership/mode semantics. Mock only host facts and
# permission fields, keeping sizes, SHA-256, canonical paths and argv checks.
MOCK = r'''
set -u
tool(){ "$LOADER" "$BOX" "$@"; }
bb(){
    case "$1" in
    id) echo 0;;
    uname) echo aarch64;;
    stat)
        case "$3" in
        %u:%a) echo "0:$MODE";;
        %u:%s) printf '0:'; tool stat -c %s "$4";;
        -c) echo "$MAGIC";;
        *) exit 98;;
        esac;;
    readlink|awk|sed|sha256sum|cat|tr|grep) tool "$@";;
    *) exit 99;;
    esac
}
B=bb
PRE=$PWD/old
U=$PWD/reuse
F=$PWD/refused
N=$PWD/control
D=$PWD/new
BOOT=6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6
'''


class G06(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        m.require(m.digest(BOX.read_bytes()) ==
                  '3ea1250fe9c1b8f11a9e5ca133d0c1b7820d0247566787d6c91ec02a8c19c21b', 'BusyBox')
        m.require(m.digest(LD.read_bytes()) ==
                  'cc3e02006173e4d7c11c5d37deded8749cfe7786f71a70a5c87fa6f509714647', 'musl')
        if 'G06_G05' in os.environ:
            base = Path(os.environ['G06_G05']).resolve() / 'launch_stock_gpu_g05.sh'
            mock = patch.object(m, 'BASE', base)
            mock.start()
            cls.addClassCleanup(mock.stop)
        cls.base = m.BASE.read_bytes()
        cls.live = render(sample())

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)

    def ash(self, script, syntax=False, input_data=b'', **env):
        return subprocess.run([LD, BOX, 'sh', '-nc' if syntax else '-c', script],
                              cwd=self.root, timeout=10, input=input_data, capture_output=True,
                              env={'PATH': '/usr/bin:/bin', 'BOX': str(BOX), 'LOADER': str(LD),
                                   'MODE': '700', 'MAGIC': '1021994', **env})

    def test_syntax_and_preview(self):
        preview = m.generate(self.base)
        for script in (self.base.decode(), preview.decode(), self.live):
            res = self.ash(script, syntax=True)
            self.assertEqual(res.returncode, 0, res.stderr)
            self.assertNotIn('\r', script)
        guard = preview.decode().split('set -u\n')[0]
        self.assertTrue(guard.endswith('exit 2\n'))
        res = self.ash(guard)
        self.assertEqual((res.returncode, res.stderr), (2, b'G06_REFUSED unresolved_contract\n'))
        self.assertNotIn('@', self.live.replace('$@', ''))
        self.assertNotIn('unresolved_contract', self.live)

    def test_invalid_contracts(self):
        raw = json.dumps(sample()).encode()
        for source, data, expected in ((self.base + b' ', None, None),
                                       (self.base, raw, None), (self.base, None, m.digest(raw)),
                                       (self.base, raw + b' ', m.digest(raw))):
            with self.assertRaises(ValueError):
                m.generate(source, data, expected)
        duplicate = b'{"tree":"x",' + raw[1:]
        with self.assertRaises(ValueError):
            m.generate(self.base, duplicate, m.digest(duplicate))
        for field, value in [('source', m.OLD_SOURCE), ('tree', m.OLD_TREE),
                             ('builder', 'x'), ('source', '0' * 40),
                             ('source', '1'*40), ('tree', '2'*40), ('builder', '3'*40),
                             ('runtime', {'bytes': 1, 'sha256': m.OLD_RUNNER}),
                             ('runtime', {'bytes': True, 'sha256': 'c' * 64}),
                             ('libraries_unchanged', False), ('libraries_unchanged', 1),
                             ('controls', []),
                             ('controls', sample()['controls'][:1]),
                             ('controls', sample()['controls'][:2]),
                             ('controls', [sample()['controls'][0]]*3),
                             ('schema', 'g05-native13-pins-v1'), ('x', 'unsafe')]:
            with self.subTest(field=field), self.assertRaises(ValueError):
                render({**sample(), field: value})
        for field, value in [('status', 127), ('status', False), ('stderr', pin(b'error')),
                             ('stdout', pin(b'')), ('stdout', pin(b'PASS\n')),
                             ('binary', {'bytes': 5, 'sha256': 'x'}),
                             ('name', '..'), ('run', 'run-2'), ('run', 'test-2'),
                             ('name', 'linux_direct16'), ('run', 'sub/dir'),
                             ('name', 'a$(id)'), ('run', 'x\nuname')]:
            data = sample()
            data['controls'][0][field] = value
            with self.subTest(field=field, value=value), self.assertRaises(ValueError):
                render(data)

    def test_cli_fails_closed(self):
        opts = [sys.executable, '-B', str(m.HERE/'make_launcher.py'), '--base', str(m.BASE)]
        old = m.BASE.parent/'g05-native13-physical-pins.json'
        for extra in (['--contract', str(old)], ['--contract-sha256', m.G05_PINS],
                      ['--contract', str(old), '--contract-sha256', m.G05_PINS]):
            res = subprocess.run(opts+extra, cwd=self.root, stdin=subprocess.DEVNULL,
                                 timeout=10, capture_output=True)
            self.assertNotEqual(res.returncode, 0)
            self.assertEqual(res.stdout, b'')
        res = subprocess.run(opts, cwd=self.root, stdin=subprocess.DEVNULL,
                             timeout=10, capture_output=True, check=True)
        self.assertEqual(res.stdout, m.generate(self.base))
        self.assertIn(b'preview=True', res.stderr)

    def test_control_binding(self):
        expected = {'bytes': 91, 'sha256': '98b36d17d8948ade12050ddfd49dbcc284734a67bab1851800b2521879976bf0'}
        third = sample()['controls'][2]
        self.assertEqual((third['name'], third['run'], third['stdout']),
                         ('x64-sse-half-store', 'half-store-01', expected))
        for field, value in [('status', False), ('status', 3), ('stderr', pin(b'err')),
                             ('run', 'tls-call-01'), ('stdout', pin(b'PASS\n')),
                             ('stdout', {**expected, 'bytes': 91.0}),
                             ('binary', sample()['runtime']),
                             ('binary', sample()['controls'][0]['binary']),
                             ('binary', {'bytes': 1, 'sha256': m.OLD_RUNNER})]:
            data = sample()
            data['controls'][2][field] = value
            with self.subTest(field=field, value=value), self.assertRaises(ValueError):
                render(data)
        good = sample()
        with patch.object(m, 'SOURCE', None), self.assertRaises(ValueError):
            render(good)
        self.assertIn('contract_sha256=' + m.digest(json.dumps(good).encode()), self.live)

    def test_prior_seals(self):
        g05 = self.root/'g05'
        g05.mkdir()
        (self.root/m.G04_DIR).mkdir()
        names = ['g05-closure.json', 'g05-native13-physical-pins.json', '../'+m.G04_DIR+'/g04-closure.json']
        for name in names:
            (g05/name).write_bytes((m.BASE.parent/name).read_bytes())
        self.assertEqual(m.generate(self.base), m.generate(self.base, evidence=g05))
        for name in names:
            item = g05 / name
            original = item.read_bytes()
            item.write_bytes(original + b' ')
            with self.assertRaises(ValueError):
                m.generate(self.base, evidence=g05)
            item.write_bytes(original)

    def test_per_control_eligibility(self):
        old = m.read_prior(m.BASE.parent)[0]
        prior = {c['name']: c for c in old['controls']}
        for mask in range(8):
            data = sample()
            for i, c in enumerate(data['controls']):
                if mask & (1 << i):
                    data['controls'][i] = prior[c['name']]
            data['controls'].reverse()
            text = render(data)
            self.assertEqual(self.ash(text, syntax=True).returncode, 0)
            self.assertEqual(m.digest(m.argv(text)), m.G06_ARGV)
            self.assertEqual('private_dir "$U" && ram_dir "$U"' in text, mask != 0)
            for i, name in enumerate(m.TESTS):
                root, other, tag = ('$U', '$N', 'native13') if mask & (1 << i) else ('$N', '$U', 'native14')
                run = m.TESTS[name][0]
                self.assertIn(f'control_{name}={tag}', text)
                for leaf in [name, run+'/run.status', run+'/run.stdout', run+'/run.stderr']:
                    self.assertIn(f'sealed "{root}/{leaf}" ', text)
                    self.assertNotIn(f'sealed "{other}/{leaf}" ', text)
            self.assertEqual(text.count('sealed "$R" '), 1)
            self.assertIn('R=$N/linux_direct16', text)
        for change in ('bytes', 'cross', 'runtime'):
            data = sample()
            rows = data['controls']
            rows[0]['binary'] = dict(prior[rows[0]['name']]['binary'])
            if change == 'bytes':
                rows[0]['binary']['bytes'] += 1
            elif change == 'cross':
                rows[1]['binary'] = rows[0]['binary']
                rows[0]['binary'] = sample()['controls'][0]['binary']
            else:
                data['runtime'] = prior[rows[2]['name']]['binary']
            with self.assertRaises(ValueError):
                render(data)

    @unittest.skipUnless('G06_PROOF' in os.environ, 'optional private G04 archive')
    def test_private_g04_proof(self):
        root = Path(os.environ['G06_PROOF'])
        files = m.read_prior(m.BASE.parent)[1]
        report = json.loads((m.BASE.parent.parent/m.G04_DIR/'g04-closure.json').read_bytes())
        for name in ('snapshot', 'requests'):
            self.assertEqual(m.digest((root/(name+'.json')).read_bytes()),
                             report['terminal_'+name+'_sha256'])
        for name, item in files.items():
            raw = (root/name).read_bytes()
            self.assertEqual((len(raw), m.digest(raw)), (item['size'], item['sha256']))
            self.assertIn(f'sealed "$PRE/{name}" {len(raw)} {m.digest(raw)}', self.live)
            if name in report['terminal_receipts']:
                self.assertEqual(raw, (root/(name+'.after')).read_bytes())
        for name, value in [('host-boot-id', m.BOOT), ('runner-pid', m.RUNNER), ('start.utc', m.START)]:
            for suffix in ('.before', '.after'):
                self.assertEqual((root/(name+suffix)).read_bytes(), f'{value}\n'.encode())
        for suffix in ('.before', '.after'):
            raw = (root/('runner-start.stat'+suffix)).read_bytes()
            self.assertEqual((len(raw), m.digest(raw)), m.G04_STAT)
            stat = raw.decode().split(') ')[1].split()
            self.assertEqual((int(stat[1]), int(stat[19])), (m.SUPERVISOR, m.TICK))

    def test_argv_and_inherited_inputs(self):
        before = m.argv(self.base.decode()).split(b'\0')
        after = m.argv(self.live)
        self.assertEqual(m.digest(after), m.G06_ARGV)
        mapping = {
            b'1536': b'1280', b'--profile16': b'--installed1280',
            b'/run/p0/p1-native13-physical-01/linux_direct16':
                b'/run/p0/p1-native14-physical-01/linux_direct16',
        }
        self.assertTrue(set(mapping) <= set(before))
        self.assertEqual(after, b'\0'.join(mapping.get(arg, arg) for arg in before))
        variables = self.live[self.live.index('B=/p0'):self.live.index('die()')]
        setup = self.live.split('runner() {\n')[1].split('    printf')[0]
        res = self.ash(variables + setup + r'''printf '%s\000' "$@"''')
        self.assertEqual((res.returncode, res.stdout), (0, after))
        self.assertEqual(m.digest(after), '186baaf276595883b63100c54bd0cad92c876f4c1a38c79781482626ba1241d3')
        self.assertIn(f'sealed "$S/argv.nul" {len(after)} {m.digest(after)}', self.live)
        keep = lambda s: s.split('    [ -x "$R" ]')[1].split('capacity()')[0]
        self.assertEqual(keep(self.live), keep(self.base.decode()))
        unchanged = lambda s: s.split('capacity()')[1].split('runner()')[0]
        self.assertEqual(unchanged(self.live), unchanged(self.base.decode()).replace(
            '1536 guest', '1280 guest').replace('+16 evidence,', '+16 evidence +16 extra,').replace(
            'required=1976*1024', 'required=1736*1024'))
        def previous(text):
            return text.split('previous() {')[1].split('\n}\n')[0]
        self.assertEqual(previous(self.live), previous(self.base.decode()))
        self.assertIn('previous && refused_g05 &&', self.live)
        self.assertIn(r'ram_mib=1280\nhosted_layout=installed1280', self.live)
        self.assertIn('I=/run/p0/p1-stock-gpu-g02-01/initrd.cpio', self.live)
        self.assertEqual(self.live.count('capacity /proc/meminfo || die memory'), 2)
        self.assertEqual(self.live.count('capacity "$S/'), 2)
        self.assertIn('sha256sum "$R" "$L" "$K" "$I" "$BASE" > "$S/final-inputs.sha256"', self.live)
        self.assertIn('p1-g06-completion-v1', self.live)
        self.assertIn('shared_libraries=native09_identical_native10_native11_native12_native13_native14_sha256sums',
                      self.live)
        for atom in ('WALL=24000', 'D=/run/p0/p1-stock-gpu-g06-01', 'S=$D/sample-g06',
                     'F=/run/p0/p1-stock-gpu-g05-01/sample-g05',
                     'U=/run/p0/p1-native13-physical-01', 'N=/run/p0/p1-native14-physical-01',
                     'PRE=/run/p0/p1-stock-gpu-g04-01/sample-g04', '"$c" -lt 802',
                     r'retired_limit=12000000000\nmax_calls=1650000\nprogress=8000000',
                     '|| die attempt_exists', '|| die repeated_supervisor', '|| die final_memory'):
            self.assertIn(atom, self.live)
        for atom in ('ARCH=', 'export-final', 'wget ', 'tar ', 'gzip ', 'httpd ', '--disk-cow',
                     'native12-physical-01', 'sample-g03', '26412', '26413', '26414', '--profile16', 'http://', m.OLD_RUNNER):
            self.assertNotIn(atom, self.live)

    def test_memory(self):
        fn = self.live[self.live.index('capacity()'):self.live.index('snapshot()')]
        limit = 1736 * 1024
        self.assertEqual(m.REQUIRED_MIB, 1280 + 8 + max(280, 24 + 256) + 128 + 8 + 16 + 16)
        for delta, swap, extra, rc in ((0, 0, '', 0), (1, 0, '', 0), (-1, 0, '', 3),
                                       (0, 1, '', 2), (0, 0, 'CmaFree: 0 kB\n', 2)):
            raw = f'MemFree: {limit+delta+8192} kB\nCmaFree: 8192 kB\nSwapTotal: {swap} kB\n{extra}'
            res = self.ash(MOCK + fn + 'capacity -', input_data=raw.encode())
            self.assertEqual(res.returncode, rc, (res.stdout, res.stderr))
            if rc == 0:
                self.assertIn(f'margin_KiB={delta}\n'.encode(), res.stdout)
        for bad in (b'', b'MemFree: 9999999 kB\nSwapTotal: 0 kB\n',
                    b'MemFree: 9999999 kB\nCmaFree: 0 kB\n',
                    b'MemFree: 200 kB\nCmaFree: 300 kB\nSwapTotal: 0 kB\n',
                    b'MemFree: 9999999 kB\nCmaFree: -1 kB\nSwapTotal: 0 kB\n',
                    b'MemFree: 9999999 MB\nCmaFree: 0 kB\nSwapTotal: 0 kB\n'):
            self.assertNotEqual(self.ash(MOCK + fn + 'capacity -', input_data=bad).returncode, 0)

    def refusal_files(self, text):
        root = self.root/'refused'
        (root/'supervisor-once').mkdir(parents=True)
        for name, value in {
            'host-boot-id': m.BOOT, 'launcher.sha256': m.G05,
            'supervisor-pid': '17631', 'launcher-pid': '17631',
            'supervisor.stderr': 'G05_REFUSED final_memory',
            'admission.memory': 'general_free_KiB=2023520 required_KiB=2023424 margin_KiB=96',
            'final-admission.memory': 'general_free_KiB=2023256 required_KiB=2023424 margin_KiB=-168',
        }.items():
            (root/name).write_bytes((value+'\n').encode())
        contract = self.base.split(b"    printf 'source=")[1].split(b"' >")[0]
        (root/'build-contract').write_bytes(b'source=' + contract.replace(b'\\n', b'\n'))
        (root/'launcher.sh').write_bytes(self.base)
        files = m.read_prior(m.BASE.parent)[2]['files']
        for name in ('supervisor.stat', 'final-admission.meminfo'):
            value = name.encode()
            (root/name).write_bytes(value)
            size, sha = files[name]['size'], files[name]['sha256']
            text = m.once(text, f'{size} {sha}', f'{len(value)} {m.digest(value)}')
        return text

    def test_refusal_proof(self):
        # Exercise only the G05 check to isolate each cause of refusal.
        text = self.live[self.live.index('die()'):self.live.index('identity()')]
        text = self.refusal_files(text.replace('/proc/', './proc/'))
        script = MOCK + text + 'refused_g05\n'
        self.assertEqual(self.ash(script).returncode, 0)
        (self.root/'proc').mkdir()
        owner = self.root/'proc/17631'
        owner.mkdir()
        self.assertNotEqual(self.ash(script).returncode, 0)
        owner.rmdir()
        root = self.root/'refused'
        for path in root.iterdir():
            if path.is_file():
                value = path.read_bytes()
                path.write_bytes(bytes([value[0] ^ 1]) + value[1:])
                self.assertNotEqual(self.ash(script).returncode, 0, path)
                path.write_bytes(value)
        must_be_absent = {'argv.nul', 'runner-pid', 'start.utc', 'serial.log', 'runner.log',
                          'capture-01', 'input', 'memory-samples.tsv', 'raw-status', 'completion.json'}
        self.assertTrue(must_be_absent <= set(m.NOT_STARTED))
        for name in m.NOT_STARTED:
            path = root/name
            path.touch()
            self.assertNotEqual(self.ash(script).returncode, 0, name)
            path.unlink()
        (root/'runner-pid').symlink_to('absent')
        self.assertNotEqual(self.ash(script).returncode, 0)

    def records(self, live=None):

        # Isolate all path references. Only definitions through identity and
        # starttime are loaded. The launcher body is never executed.
        source = self.live if live is None else live
        text = source[source.index('die()'):source.index('inputs()')]
        text = self.refusal_files(text)
        text += self.live[self.live.index('starttime()'):self.live.index('observe()')]
        text = text.replace('/proc/', './proc/')
        self.assertNotIn('runner()', text)
        for path in ('old', 'control', 'new', 'proc/sys/kernel/random'):
            (self.root / path).mkdir(parents=True)
        boot = b'6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6\n'
        (self.root / 'proc/sys/kernel/random/boot_id').write_bytes(boot)
        old = self.root / 'old'
        g04 = (m.BASE.parent.parent/m.G04_DIR/'launch_stock_gpu_g04.sh').read_bytes()
        for name, value in {'host-boot-id': boot, 'start.utc': b'2026-12-20T01:08:26Z\n',
                            'end.utc': b'2026-12-20T03:45:22Z\n', 'raw-status': b'3\n',
                            'completion.json': (b'{"schema":"p1-g04-completion-v1","runner_raw_status":3,'
                                                b'"xorg_claimed":false,"kde_claimed":false,"panel_claimed":false}\n'),
                            'runner-pid': b'6359\n', 'supervisor-pid': b'5753\n',
                            'launcher-pid': b'5753\n', 'memory-observer.pid': b'6366\n',
                            'runner-start.stat': b'6359 (test runner) S ' + b'0 ' * 18 + b'18172235\n',
                            'launcher.sh': g04, 'argv.nul': m.argv(g04.decode())}.items():
            (old / name).write_bytes(value)
        files = m.read_prior(m.BASE.parent)[1]
        stat = (old / 'runner-start.stat').read_bytes()
        text = m.once(text, '%d %s' % m.G04_STAT, f'{len(stat)} {m.digest(stat)}')
        for name in ('runner.log', 'serial.log', 'memory-samples.tsv'):
            value = name.encode()
            (old / name).write_bytes(value)
            size, sha = files[name]['size'], files[name]['sha256']
            text = m.once(text, f'{size} {sha}', f'{len(value)} {m.digest(value)}')
        for i, (path, out) in m.TESTS.items():
            test = self.root / 'control' / i
            test.write_bytes(('fixture' + i).encode())
            test.chmod(0o700)
            run = test.parent / path
            run.mkdir()
            (run / 'run.stdout').write_bytes(out)
            (run / 'run.stderr').write_bytes(b'')
            (run / 'run.status').write_bytes(b'0\n')
        return MOCK + text + 'identity\n'

    def test_control_roots(self):
        data = sample()
        old = m.read_prior(m.BASE.parent)[0]
        data['controls'][2] = old['controls'][2]
        script = self.records(render(data))
        # Keep a matching synthetic file at the wrong root only. No fallback.
        record = data['controls'][2]
        name, run = record['name'], record['run']
        binary = self.root/'control'/name
        script = m.once(script, m.file_pin(record['binary']), m.file_pin(pin(binary.read_bytes())))
        self.assertNotEqual(self.ash(script).returncode, 0)
        reuse = self.root/'reuse'
        reuse.mkdir()
        binary.rename(reuse/name)
        (self.root/'control'/run).rename(reuse/run)
        result = self.ash(script)
        self.assertEqual(result.returncode, 0, result.stderr)
        (reuse/run/'run.stderr').write_bytes(b'changed')
        self.assertNotEqual(self.ash(script).returncode, 0)

    def test_identity(self):
        script = self.records()
        res = self.ash(script)
        self.assertEqual(res.returncode, 0, res.stderr)
        self.assertEqual(self.ash(script, MAGIC='858458f6').returncode, 0)
        for value in ('ef53', '1021997', ''):
            self.assertNotEqual(self.ash(script, MAGIC=value).returncode, 0)
        self.assertNotEqual(self.ash(script, MODE='755').returncode, 0)
        for name in list(m.TERMINAL) + ['runner-pid', 'runner-start.stat', 'launcher.sh', 'argv.nul',
                                        'start.utc', 'host-boot-id', 'supervisor-pid',
                                        'launcher-pid', 'memory-observer.pid']:
            path = self.root / 'old' / name
            old = path.read_bytes()
            path.write_bytes(bytes([old[0] ^ 1]) + old[1:])
            self.assertNotEqual(self.ash(script).returncode, 0, name)
            path.write_bytes(old)
        for path in (self.root / 'control').rglob('*'):
            if path.is_file():
                old = path.read_bytes()
                path.write_bytes(old + b'!')
                self.assertNotEqual(self.ash(script).returncode, 0, path)
                path.write_bytes(old)
        for name in ('old/raw-status.tmp', 'proc/6359', 'proc/5753', 'proc/6366'):
            path = self.root / name
            path.touch()
            self.assertNotEqual(self.ash(script).returncode, 0, name)
            path.unlink()
        boot = self.root / 'proc/sys/kernel/random/boot_id'
        original = boot.read_bytes()
        boot.write_bytes(b'changed\n')
        self.assertNotEqual(self.ash(script).returncode, 0)
        boot.write_bytes(original)
        peer = self.root / 'proc/9999'
        peer.mkdir()
        (peer / 'cmdline').write_bytes(b'/lib/ld\0/test/linux_direct16\0')
        self.assertNotEqual(self.ash(script).returncode, 0)


if __name__ == '__main__':
    unittest.main()
