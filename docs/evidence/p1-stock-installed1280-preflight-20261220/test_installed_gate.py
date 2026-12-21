"""Offline tests with pinned x86-64 BusyBox/musl. Never read a live meminfo."""
import hashlib
import os
import json
from pathlib import Path
import subprocess
import tempfile
import unittest

from stock_preflight import compare_saved

HERE = Path(__file__).resolve().parent
BOX = Path(os.environ.get('G06_BUSYBOX', 'busybox')).resolve()
LD = Path(os.environ.get('G06_MUSL', 'ld-musl-x86_64.so.1')).resolve()
RULE = HERE/'stock_installed1280.awk'
REPORT = HERE/'report.json'
PINS = {
    BOX: '3ea1250fe9c1b8f11a9e5ca133d0c1b7820d0247566787d6c91ec02a8c19c21b',
    LD: 'cc3e02006173e4d7c11c5d37deded8749cfe7786f71a70a5c87fa6f509714647',
    REPORT: 'd3174033c0f48f7b98fafa0ea32731f7cb86aa57e1e26398de59572930c8b4c7',
}
POLICY = dict(base_bytes=682305938, base_blocks=1332632, guest_mib=1280,
              cow_cap_mib=128, backend_mib=8, startup_runtime_bytes=293601280,
              steady_runtime_bytes=25165824, gpu_shadow_mib=256, host_reserve_mib=128,
              capture_reserve_mib=8, evidence_reserve_mib=16, mapping_margin_mib=16,
              transfer_reserve_mib=32)


def fixture(general=1908736, cma=515072):
    # All fields synthetic. Only general headroom in the summary test is historical.
    return (f'MemTotal: 4000000 kB\nMemFree: {general+cma} kB\n'
            'MemAvailable: 3000000 kB\nCached: 100000 kB\nSwapCached: 0 kB\n'
            'Active(anon): 0 kB\nNFS_Unstable: 0 kB\nSwapTotal: 0 kB\nSwapFree: 0 kB\n'
            'VmallocTotal: 257698037760 kB\nHugePages_Total: 0\nHugePages_Free: 0\n'
            'HugePages_Rsvd: 0\nHugePages_Surp: 0\nHugepagesize: 2048 kB\n'
            f'CmaTotal: 515072 kB\nCmaFree: {cma} kB\n').encode()


def settings(data, phase='poststage'):
    return dict(POLICY, phase=phase, snapshot_bytes=len(data), snapshot_lines=data.count(b'\n'),
                transfer_allocation_bytes=4866048 if phase == 'prestage' else 0)


def exec_bb(args, data):
    return subprocess.run([LD, BOX, *args], input=data, capture_output=True,
                          env={'LC_ALL': 'C'}, cwd=HERE, timeout=5)


class InstalledGate(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if not (os.environ.get('G06_BUSYBOX') and os.environ.get('G06_MUSL')):
            raise unittest.SkipTest('set G06_BUSYBOX and G06_MUSL for the offline x86-64 control')
        for path, digest in PINS.items():
            if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
                raise ValueError('review changed input ' + path.name)

    def evaluate(self, data, expected, options=None, trailing=()):
        args = ['awk']
        for key, value in (settings(data) if options is None else options).items():
            args.extend(['-v', f'{key}={value}'])
        proc = exec_bb([*args, '-f', RULE, *trailing], data)
        self.assertEqual(proc.stderr, b'')
        self.assertEqual(proc.returncode, expected, proc.stdout)
        self.assertEqual(proc.stdout.count(b'\n'), 1)
        tokens = proc.stdout.decode('ascii').strip().split(' ')
        self.assertEqual(tokens[0], 'stock_installed1280_v1')
        out = dict(part.split('=') for part in tokens[1:])
        self.assertEqual(len(out), len(tokens)-1)
        self.assertEqual(out['launch_authorized'], '0')
        self.assertEqual(out['status'], {0:'fits', 2:'invalid', 3:'refused'}[expected])
        if expected == 2:
            self.assertEqual(set(out), {'launch_authorized', 'status', 'reason'})
        return out

    def test_exact_boundaries_against_python(self):
        for phase, floor in [('prestage', 1941504), ('poststage', 1908736)]:
            for gap in (-floor, -4096, -4, 0, 4, 131072):
                for cma in (0, 515072):
                    with self.subTest(phase=phase, gap=gap, cma=cma):
                        data = fixture(floor+gap, cma)
                        out = self.evaluate(data, 3 if gap < 0 else 0, settings(data, phase))
                        x = compare_saved(phase, floor+gap+cma, cma, 0, base_blocks=1332632,
                                          transfer_files=[668536] if phase == 'prestage' else [])
                        self.assertEqual(int(out['required_kib']), floor)
                        self.assertEqual(int(out['margin_kib']), x['margin_kib'])
                        self.assertEqual(int(out['general_free_kib']), x['general_free_kib'])
                        self.assertEqual(int(out['cmafree_kib']), cma)
                        self.assertEqual(int(out['transfer_kib']), 32768 if phase == 'prestage' else 0)

    def test_historical_totals_are_only_sensitivity(self):
        h = json.loads(REPORT.read_bytes())['historical_general_free_kib']
        self.assertEqual(len(h), 8)
        for label, amount in h.items():
            for phase, floor in [('prestage', 1941504), ('poststage', 1908736)]:
                with self.subTest(label=label, phase=phase):
                    data = fixture(amount)
                    out = self.evaluate(data, 0, settings(data, phase))
                    self.assertEqual(int(out['margin_kib']), amount-floor)

    def test_all_parameters_required(self):
        data = fixture()
        args = settings(data)
        for key in args:
            with self.subTest(missing=key):
                self.evaluate(data, 2, {k:v for k, v in args.items() if k != key})
                self.evaluate(data, 2, dict(args, **{key:''}))
        for key, value in POLICY.items():
            for wrong in (value-1, value+1, '0'+str(value), f'{value}.0'):
                with self.subTest(changed=key, wrong=wrong):
                    self.evaluate(data, 2, dict(args, **{key:wrong}))
        self.evaluate(data, 2, dict(args, phase='launch'))
        self.evaluate(data, 2, trailing=['guest_mib=0'])

    def test_stage_extent(self):
        data = fixture(1941504)
        for size in (0, 1, 4194304, 4198401, 33554433, 33558528, '32MiB', '4e6', ' ', -1):
            with self.subTest(size=size):
                self.evaluate(data, 2, dict(settings(data,'prestage'), transfer_allocation_bytes=size))
        for size in (4198400, 4866048, 21536768, 33554432):
            out = self.evaluate(data, 0, dict(settings(data,'prestage'), transfer_allocation_bytes=size))
            self.assertEqual(int(out['transfer_allocation_bytes']), size)
            self.evaluate(data, 2, dict(settings(data), transfer_allocation_bytes=size))

    def test_empty_incomplete_and_duplicate(self):
        data = fixture()
        self.evaluate(b'', 2)
        self.evaluate(b'', 2, settings(data))
        self.evaluate(data+data, 2)
        for key in (b'MemTotal', b'MemFree', b'CmaTotal', b'CmaFree', b'SwapTotal', b'SwapFree', b'SwapCached'):
            line = next(line for line in data.splitlines(True) if line.startswith(key+b':'))
            with self.subTest(key=key):
                self.evaluate(data.replace(line,b''), 2)
                self.evaluate(data+line, 2)
                self.evaluate(data+line.lower(), 2)
        self.evaluate(data + b'Cached: 0 kB\n', 2)
        self.evaluate(data + b'MemAvailable: 1 kB\n', 2)

    def test_swap_and_totals(self):
        data = fixture()
        for key in (b'SwapTotal', b'SwapFree', b'SwapCached'):
            with self.subTest(key=key):
                self.evaluate(data.replace(key+b': 0',key+b': 4'), 2)
        for old, new in ((b'4000000',b'4194308'),(b'4000000',b'1000000'),(b'4000000',b'0'),
                         (b'2423808',b'2423807'),(b'2423808',b'512000'),(b'515072',b'0'),
                         (b'CmaFree: 515072',b'CmaFree: 515076')):
            with self.subTest(value=new):
                self.assertIn(old, data)
                self.evaluate(data.replace(old,new), 2)
        self.evaluate(fixture(3600000,0), 2)

    def test_meminfo_grammar_and_binary_breaks(self):
        data = fixture()
        for row in (b'',b' ',b'Bad',b'  MemFree: 2423808 kB',b'MemFree:1 kB',b'bad key: 1 kB',
                    b'MemFree: +2423808 kB',b'MemFree: 02423808 kB',b'MemFree: 2423808 kB ',
                    b'MemFree: 2423808',b'MemFree: 2423808 kb',b'MemFree: 2423808 kB extra',
                    b'MemFree: 2423808.0 kB',b'MemFree: 1e6 kB',b'MemFree: 1 kB\r',
                    b'MemFree: 100000000000000000 kB',b'MemFree: 2423808\x80 kB'):
            with self.subTest(row=row):
                self.evaluate(data.replace(b'MemFree: 2423808 kB',row), 2)
        self.evaluate(data.replace(b'Cached: 100000 kB',b'Cached: 100000'), 2)
        self.evaluate(data.replace(b'HugePages_Free: 0',b'HugePages_Free: 0 kB'), 2)
        for bad in (data[:-1], data.replace(b'\n',b'\0',1), data+b'\0', data+b'\n',
                    data.replace(b'\n',b'\r\n'), data.replace(b'0 kB',b'0\0 kB',1)):
            self.evaluate(bad, 2)
        self.evaluate(data.replace(b': ', b':\t   '), 0)

    def test_extent_and_busybox_wc(self):
        data = fixture()
        for key, flag in [('snapshot_lines','-l'),('snapshot_bytes','-c')]:
            wc = exec_bb(['wc',flag], data)
            self.assertEqual(wc.returncode, 0)
            value = int(wc.stdout)
            self.assertEqual(value, settings(data)[key])
            for wrong in (value-1, value+1, 0, -1, 65537, 'NaN'):
                self.evaluate(data, 2, dict(settings(data), **{key:wrong}))
        self.evaluate(data+b'Unused: '+b' '*65536+b'4 kB\n', 2)

    def test_documented_shell_contract(self):
        manual = (HERE/'BUSYBOX.md').read_text(encoding='utf-8')
        self.assertIn(hashlib.sha256(RULE.read_bytes()).hexdigest(), manual)
        self.assertIn(f'{RULE.stat().st_size:,} bytes', manual)
        code = manual.split('```sh\n',1)[1].split('\n```',1)[0]
        harness = ('loader=$1; box=$2; shift 2\nbb() { "$loader" "$box" "$@"; }\n'
                   + code + '\nstock_capacity "$@"\n')
        for phase, size, free, status in (('prestage',4866048,1941504,0), ('poststage',0,1908736,0),
                                          ('prestage',4866048,1941500,3), ('poststage',0,1908732,3),
                                          ('poststage',4866048,1941504,2), ('prestage',0,1941504,2)):
            with self.subTest(phase=phase, size=size, free=free), tempfile.NamedTemporaryFile(dir=HERE) as f:
                f.write(fixture(free))
                f.flush()
                p = exec_bb(['sh', '-c', harness, 'offline', LD, BOX, RULE, f.name, phase,
                             '682305938', '1332632', str(size)], b'')
                self.assertEqual(p.stderr, b'')
                self.assertEqual(p.returncode, status, p.stdout)
                self.assertIn(b'launch_authorized=0', p.stdout)
                self.assertIn({0:b'status=fits', 2:b'status=invalid', 3:b'status=refused'}[status], p.stdout)


if __name__ == '__main__':
    unittest.main()
