"""Synthetic logic tests in memory. Integration tests read the two local source trees if present."""
from copy import deepcopy
import io
import json
from pathlib import Path
import re
import unittest
from unittest.mock import patch

import check_submits as c


NS = 10**9
BIN = c.sha(b'synthetic future test only')
ARGV = b'\0'.join(x.encode() for x in (
    '/test/ld-linux-aarch64.so.1 --inhibit-cache --library-path /test/lib /test/linux_direct16 '
    'kernel initrd 1536 12000000000 native --graphics-boot-budget --max-calls=1650000 --progress=8000000 '
    '--profile16 --serial-stdin --rtc-host --native-kernel-zstd --rng-seed-host --runtime-stats '
    '--code-fingerprint --disk-zstd=/test/base --gpu-virgl=gl --gpu-output=720x1280:90').split()) + b'\0'
ID = dict(host_pid=1234, host_start_ticks=200, host_boot_id='11111111-2222-4333-8444-555555555555',
          guest_boot_id='33333333-2222-4333-8444-555555555555', start_utc='2026-01-01T00:00:00Z',
          binary_sha256=BIN, argv_nul_sha256=c.sha(ARGV), runner_dev=5, runner_ino=99)
PLASMA = {k: ID[k] for k in ('host_pid', 'host_start_ticks', 'host_boot_id', 'guest_boot_id')}
PLASMA.update(schema='p1-plasma-probe-v1', start_monotonic_ns=99*NS+NS//2, end_monotonic_ns=105*NS)
PLASMA.update(nonce='1'*32, serial_prefix_bytes_before_input=8,
              serial_sha256=c.sha(b'expected transcript'), serial_prefix_sha256_before_input=c.sha(b'expected'))


def startup():
    sha = c.sha(b'fixture')
    lines = [
        'graphics-boot-budget retired-limit=12000000000 call-limit=1650000 requested=12000000000 max-calls=1650000',
        f'native-kernel-zstd library=1.5.7 bzimage-bytes=111 bzimage-sha256={sha}',
        f'native-kernel-zstd payload-offset=1 payload-bytes=110 payload-sha256={sha} frame-bytes=106 trailer-bytes=4',
        f'native-kernel-zstd elf-bytes=399 elf-sha256={sha} fixed-base=0000000001000000 entry=0000000001000090 loads=4',
        'profile=16 ram-mib=1536 kernel=111 initrd=22',
        *(f'native-kernel-zstd load={i} file-offset={i} physical=0000000001000000 file-bytes=1 memory-bytes=1 flags=6'
          for i in range(4)),
        'rtc-host utc=2026-01-01T00:00:00Z unix=1767225600',
        'virtio-blk mode=ro bytes=1024 virtio_mmio.device=512@0xf0000000:5',
        f'virtio-blk backend=zstd compressed-bytes=50 overlay-file-bytes=0 overlay-cap=0 metadata-workspace-bytes=1 original-sha256={sha}',
        c.OPEN, c.CAPTURE.format(1234),
        *(json.dumps(dict(host_gpu=k, value=v or 'EGL_KHR_image'), separators=(',', ':')) for k, v in c.GPU_ID),
        '{"host_gpu":"context_create","major":4,"minor":6,"shared":false,"compat":false,"success":true,"egl_error":12288}',
        c.ATTACH, 'rng-seed-host setup-type=9 bytes=32 source=getrandom guest-consumption=unverified sensitive-diagnostics=omitted',
        'native syncs=10000 last_size=372',
    ]
    return ('\n'.join(lines)+'\n').encode()


def sample(n, completed=None, nonempty=None, size=None, resets=1, retired=None, status=6):
    r, calls, rip = retired or 8000000*n, n*1000, 'ffffffff81000201'
    f = dict.fromkeys(c.FIXED, 0)
    f.update(lookups=100*n, hit_prefix=80*n, hit_full=10*n, misses=10*n, miss_empty=10*n,
             prefix_probes=80*n, prefix_matches=80*n, lift_attempts=10*n, emit_attempts=10*n,
             emit_success=10*n, emitter_calls=10*n, full_fetches=20*n)
    fx = ' '.join(f'{k}={v}' for k, v in f.items())
    completed = 2*n if completed is None else completed
    nonempty = n if nonempty is None else nonempty
    size = 8*n if size is None else size
    return (f'progress retired={r} calls={calls} rip={rip}\n'
            f'runtime-stats final=0 mode=native elapsed-ns={n*NS} clock-valid=1 retired={r} calls={calls} rip={rip} '
            f'results={calls} native-blocks={100*n} cache-hits={90*n} counter-overflow=0 status={status} accounting-fault=0\n'
            f'fixed-cache-stats version=2 final=0 retired={r} calls={calls} {fx} overflow=0\n'
            f'gpu-submit-stats version=1 final=0 retired={r} calls={calls} completed={completed} nonempty={nonempty} '
            f'payload-bytes={size} resets={resets} overflow=0\n').encode()


LEFT = startup() + sample(1)
TAIL = b''.join(sample(j) for j in range(2, 6))


def event(ns, size):
    return dict(identity=deepcopy(ID), state='LIVE', proc_state='R', raw_status=None, end_utc=None,
                monotonic_ns=ns, runner_bytes=size)


def bundle(left=LEFT, tail=TAIL):
    log = left + tail
    def mark(prefix, sec):
        return dict(before=event(sec*NS+NS//10, len(prefix)), after=event(sec*NS+NS//5, len(prefix)),
                    prefix_bytes=len(prefix), prefix_sha256=c.sha(prefix))
    plain = b''.join(r for r in log.splitlines(True) if r.startswith((b'runtime-stats ', b'fixed-cache-stats ')))
    return dict(schema='p1-submit-interval-v1', identity=deepcopy(ID), left=mark(left, 100),
                right=mark(log, 104), runtime_fixed_sha256=c.sha(plain)), log


class TestPair(unittest.TestCase):
    def run_pair(self, left=LEFT, tail=TAIL, plasma=None):
        m, log = bundle(left, tail)
        return c.inspect(m, BIN, ARGV, log, plasma)

    def rejected(self, left=LEFT, tail=TAIL, plasma=None):
        with self.assertRaises(ValueError):
            self.run_pair(left, tail, plasma)

    def test_device_only_and_nested_receipt(self):
        r = self.run_pair()
        self.assertEqual(r['pair']['delta'], {'completed': 8, 'nonempty': 4, 'payload-bytes': 32, 'resets': 0})
        self.assertEqual(r['live_groups_checked'], 5)
        self.assertNotIn('inside_receipt_time_bounds', r)
        for k in c.NO_CLAIMS:
            self.assertIs(r[k], False)
        self.assertNotIn('ffffffff81000201', json.dumps(r))
        self.assertNotIn(ID['host_boot_id'], json.dumps(r))
        r = self.run_pair(plasma=PLASMA)
        self.assertEqual(r['inside_receipt_time_bounds']['delta']['nonempty'], 2)

    def test_ordinary_pair(self):
        self.assertEqual(self.run_pair(tail=sample(2, status=12))['pair']['progress_intervals'], 1)
        self.run_pair(tail=sample(2, retired=16008191))
        self.run_pair(tail=sample(2, completed=3, nonempty=1, size=8)+sample(3))
        self.run_pair(left=startup()+sample(1, nonempty=0, size=0), tail=sample(2))
        self.run_pair(left=startup()+sample(1, resets=0)+sample(2), tail=sample(3))

    def test_live_and_identity(self):
        for side in ('left', 'right'):
            for stage in ('before', 'after'):
                for k, v in [('state', 'FINAL'), ('proc_state', 'Z'), ('proc_state', 'T'),
                             ('raw_status', 0), ('end_utc', ''), ('monotonic_ns', True)]:
                    with self.subTest(side=side, stage=stage, field=k):
                        m, log = bundle()
                        m[side][stage][k] = v
                        with self.assertRaises(ValueError):
                            c.inspect(m, BIN, ARGV, log)
                for k, val in ID.items():
                    m, log = bundle()
                    m[side][stage]['identity'][k] = val+1 if type(val) is int else 'a'+val[1:]
                    with self.subTest(side=side, stage=stage, identity=k), self.assertRaises(ValueError):
                        c.inspect(m, BIN, ARGV, log)
        m, log = bundle()
        m['right']['before']['monotonic_ns'] = m['left']['after']['monotonic_ns']
        with self.assertRaises(ValueError):
            c.inspect(m, BIN, ARGV, log)
        for side, stage, diff in [('left', 'before', 1), ('right', 'after', -1), ('left', 'after', 100000)]:
            m, log = bundle()
            m[side][stage]['runner_bytes'] += diff
            with self.assertRaises(ValueError):
                c.inspect(m, BIN, ARGV, log)

    def test_calibration_and_receipt(self):
        for field, value in [('host_pid', 33), ('host_start_ticks', 4), ('guest_boot_id', ID['host_boot_id']),
                             ('host_boot_id', 'wrong'), ('schema', 'wrong'), ('start_monotonic_ns', 103*NS),
                             ('nonce', ''), ('serial_sha256', None), ('serial_prefix_bytes_before_input', False),
                             ('end_monotonic_ns', 101*NS), ('end_monotonic_ns', True)]:
            with self.subTest(field=field):
                self.rejected(plasma=dict(PLASMA, **{field:value}))
        self.rejected(tail=sample(2), plasma=PLASMA)
        # All positive progress is outside the provable inner time bounds.
        tail = sample(2) + sample(3) + sample(4, nonempty=3, size=24) + sample(5, nonempty=3, size=24)
        self.run_pair(tail=tail)
        self.rejected(tail=tail, plasma=PLASMA)
        m, log = bundle()
        m['right']['before']['monotonic_ns'] = 101*NS
        m['right']['after']['monotonic_ns'] = 101*NS+1
        with self.assertRaises(ValueError):
            c.inspect(m, BIN, ARGV, log)

    def test_legacy_desktop_input_shape(self):
        argv = ARGV
        meta = []
        for i, index in enumerate((3, 6)):
            path = f'/dev/input/event{index}'.encode()
            argv += b'--input-evdev\0' + path + b'\0'
            row = dict(event='input_native_capabilities', index=i, path_hex=path.hex(),
                       name_hex='01', serial_hex='', bustype=1, vendor=2, product=3, version=4,
                       properties='', events={'1':'03'}, abs=[])
            meta += [json.dumps(row), f'input-evdev index={i} device-id=18 mmio=f000{4+i}000 irq={10+i}']
        head = startup().decode().splitlines()[:-2]
        config = c.arguments(argv)
        c.startup(head + meta, 1234, config)
        for wrong in [meta[:-1], meta[::-1], [*meta[:3], meta[1]],
                      [meta[0].replace('01', 'zz'), *meta[1:]], [*meta, *meta]]:
            with self.assertRaises(ValueError):
                c.startup(head + wrong, 1234, config)
        for wrong in [argv.replace(b'event6', b'event3'), argv.replace(b'event3', b'event03'),
                      ARGV + b'--input-evdev\0', argv + b'--input-evdev\0/dev/input/event9\0']:
            with self.assertRaises(ValueError):
                c.arguments(wrong)

    def test_argv_and_pins(self):
        for before, after in [(b'--progress=8000000', b'--progress=8191'), (b'native\0', b'reference\0'),
                              (b'--runtime-stats', b'--gpu-virgl=gl'), (b'--gpu-virgl=gl', b'--gpu-virgl=gles'),
                              (b'--code-fingerprint', b'--gpu-software-test'), (b'--max-calls=1650000', b'--max-calls=1650001')]:
            with self.subTest(before=before), self.assertRaises(ValueError):
                c.arguments(ARGV.replace(before, after))
        for binary in c.LEGACY:
            with self.assertRaises(ValueError):
                c.identity(dict(ID, binary_sha256=binary), binary)
        m, log = bundle()
        for argv, data, pin in [(ARGV+b'\0', log, BIN), (ARGV, b'W'+log[1:], BIN), (ARGV, log, c.sha(b'wrong'))]:
            with self.assertRaises(ValueError):
                c.inspect(m, pin, argv, data)
        for name in ('left', 'right', 'runtime_fixed_sha256'):
            m, log = bundle()
            if name in ('left', 'right'):
                m[name]['prefix_sha256'] = c.sha(b'wrong')
            else:
                m[name] = c.sha(b'wrong')
            with self.assertRaises(ValueError):
                c.inspect(m, BIN, ARGV, log)

    def test_terminal_backend_and_reset(self):
        for row in (b'stop=guest instruction budget exhausted', b'gpu-virgl close-ok=1',
                    b'gpu-virgl quarantined=1 backend-error=1 failures=1', b'native-presenter error stage=dma',
                    b'{"host_gpu":"error"}', b'{"host_gpu":"context_create","success":false}',
                    c.ATTACH.encode(), c.OPEN.encode(), b'guest-code-fingerprint x', b'fault-x',
                    b'native-presenter frame=9 producer=9 consumer=9 resource=0 cursor=0 readback=0 kind=clear cause=reset resource_frames=8 cursor_frames=0 clear_frames=1'):
            with self.subTest(row=row):
                self.rejected(tail=TAIL+row+b'\n')
        for old, new in [(b'software-renderer=0', b'software-renderer=1'), (b'software-test=0', b'software-test=1'),
                         (b'borrowed-display=1', b'borrowed-display=0'), (b'gl_renderer', b'gl_vendor'),
                         (b'pid=1234', b'pid=5678'), (b'"success":true', b'"success":false'),
                         (b'EGL_NV_device_cuda', b'EGL_MESA_device_software'),
                         (c.RENDERER.encode(), b'llvmpipe'), (b'api=gl', b'api=gles'),
                         (b'@0xf0003000:9', b'@0xf0003000:8')]:
            self.assertIn(old, LEFT)
            with self.subTest(old=old):
                self.rejected(left=LEFT.replace(old, new))
        self.rejected(tail=sample(2, resets=2))
        self.rejected(tail=sample(2, resets=0))
        self.rejected(tail=sample(2, resets=2)+sample(3))

    def test_gap_and_incomplete(self):
        rows = sample(2).splitlines(True)
        for j in range(4):
            self.rejected(tail=b''.join(rows[:j]+rows[j+1:]))
            self.rejected(tail=b''.join(rows[:j]+rows[j:]+[rows[j]]))
        for tail in (b'', sample(3), sample(2)*2, sample(2)+sample(4), TAIL[:-1], TAIL+b'partial',
                     sample(2, retired=16008192), sample(2, retired=15999999),
                     TAIL.replace(b'\n', b'\r\n'), TAIL.replace(b'\n', b'\0\n'),
                     sample(2).replace(b'progress ', b'echo progress '),
                     b''.join(rows[:2]+[b'native syncs=20000 last_size=2\n']+rows[2:])):
            self.rejected(tail=tail)
        self.rejected(LEFT[:-3], LEFT[-3:]+TAIL)
        self.rejected(LEFT+rows[0], b''.join(rows[1:]))
        self.rejected(startup()+sample(2), sample(3))

    def test_join_schema_and_cache(self):
        for old, new in [(b'final=0', b'final=1'), (b'version=2', b'version=1'), (b'version=1', b'version=2'),
                         (b'calls=2000', b'calls=2001'), (b'retired=16000000', b'retired=16000001'),
                         (b'rip=ffffffff81000201', b'rip=ffffffff81000202'), (b'status=6', b'status=7'),
                         (b'results=2000', b'results=2001'), (b'elapsed-ns=2000000000', b'elapsed-ns=1000000000'),
                         (b'counter-overflow=0', b'counter-overflow=1'), (b'accounting-fault=0', b'accounting-fault=1'),
                         (b'clock-valid=1', b'clock-valid=0'), (b'emit_success=20', b'emit_success=21'),
                         (b'overflow_executions=0', b'overflow_executions=2'), (b'lookups=200', b'lookups=199'),
                         (b'cache-hits=180', b'cache-hits=1'), (b' overflow=0', b' overflow=1'),
                         (b'resets=1', b'resets=1 resets=1'), (b'resets=1', b'resets=01'), (b'resets=1', b'resets=-1'),
                         (b'completed=4', b'completed=18446744073709551616'), (b'calls=2000', b' calls=2000')]:
            b = sample(2)
            self.assertIn(old, b)
            with self.subTest(old=old):
                self.rejected(tail=b.replace(old, new, 1))
        self.rejected(tail=sample(2).replace(b'resets=1 overflow=0', b'resets=1 overflow=1'))
        self.rejected(tail=sample(2).replace(b'calls=2000 completed=', b'calls=2001 completed='))
        self.rejected(tail=sample(2).replace(b'calls=2000 lookups=', b'calls=2001 lookups='))
        self.rejected(tail=sample(2).replace(b'calls=2000', b'calls=1001').replace(b'results=2000', b'results=1001'))

    def test_delta(self):
        for kwargs in [dict(nonempty=1, size=8), dict(nonempty=1), dict(nonempty=0, size=0),
                       dict(completed=2, nonempty=2), dict(completed=1), dict(size=4), dict(size=8),
                       dict(size=10), dict(size=14), dict(size=1048584), dict(nonempty=5)]:
            with self.subTest(kwargs=kwargs):
                self.rejected(tail=sample(2, **kwargs))
        self.rejected(tail=sample(2, size=1000)+sample(3))
        self.rejected(tail=sample(2, size=12, completed=4, nonempty=4)+sample(3))
        self.run_pair(tail=sample(2, completed=3, nonempty=2, size=12))

    def test_archive_in_memory(self):
        m, log = bundle()
        raw = json.dumps(m).encode()
        receipt = json.dumps(PLASMA).encode()
        files = {'interval.json':raw, 'runner.log':log, 'argv.nul':ARGV, 'receipt.json':receipt}
        class File:
            def __init__(self, name=None):
                self.name = name
            def __truediv__(self, name):
                return File(name)
            def is_dir(self):
                return self.name is None
            def is_file(self):
                return self.name in files
            def is_symlink(self):
                return False
            def stat(self):
                self.st_size = len(files[self.name])
                return self
            def open(self, mode):
                if mode != 'rb':
                    raise AssertionError('attempted write')
                return io.BytesIO(files[self.name])
        c.archive(File(), c.sha(raw), BIN, c.sha(receipt))
        for expected, pin in [(0, c.sha(raw)), (1, c.sha(b'wrong'))]:
            args = ['check_submits', '.', '--interval-sha256', pin, '--binary-sha256', BIN,
                    '--plasma-receipt-sha256', c.sha(receipt)]
            out, err = io.StringIO(), io.StringIO()
            with patch.object(c, 'Path', lambda _: File()), patch.object(c.sys, 'argv', args), \
                 patch.object(c.sys, 'stdout', out), patch.object(c.sys, 'stderr', err):
                self.assertEqual(c.main(), expected)
            if expected:
                self.assertFalse(out.getvalue())
                self.assertIn('Rejected.', err.getvalue())
            else:
                self.assertFalse(err.getvalue())
                self.assertEqual(json.loads(out.getvalue())['pair']['delta']['nonempty'], 4)
        with self.assertRaises(ValueError):
            c.archive(File(), c.sha(b'bad'), BIN)
        with self.assertRaises(ValueError):
            c.archive(File(), c.sha(raw), BIN, c.sha(b'bad'))
        with self.assertRaises(ValueError):
            c.parse(b'{"x":{"a":1,"a":2}}')
        with patch.object(File, 'is_symlink', return_value=True), self.assertRaises(ValueError):
            c.archive(File(), c.sha(raw), BIN)


EVIDENCE = Path(__file__).resolve().parents[1]
ROOT = EVIDENCE.parent.parent.parent


class LocalSources(unittest.TestCase):
    @unittest.skipUnless((ROOT/'skrillex/include/skrillex/x64_fixed_cache_stats.h').is_file(), 'source sibling absent')
    def test_schema_source(self):
        sk = ROOT/'skrillex'
        header = (sk/'include/skrillex/x64_fixed_cache_stats.h').read_text()
        self.assertEqual(c.FIXED, re.findall(r'X\((\w+)\)', header))
        self.assertIn('SKR_LINUX_REPLAY_SLICE UINT64_C(8192)', (sk/'tools/linux/replay_budget.h').read_text())
        text = (sk/'tools/linux/replay.c').read_text()
        self.assertLess(text.index('runtime-stats final='), text.index('fixed-cache-stats version=2'))
        self.assertLess(text.index('fixed-cache-stats version=2'), text.index('gpu-submit-stats version=1'))
        for tag, fields in [('progress retired=', c.PROGRESS), ('runtime-stats final=', c.RUNTIME),
                            ('gpu-submit-stats version=', c.KEYS + c.GPU + ['overflow'])]:
            fmt = text[text.index(tag):].split(r'\n"', 1)[0]
            self.assertEqual(re.findall(r' ([a-z-]+)=', fmt), fields)

    def test_archived_s31_backend_but_no_submissions(self):
        path = EVIDENCE / 'p1-stock-compressed-s31-20261218/final-01/snapshot/sample-31/runner.log'
        raw = c.read(path, 8 << 20, 'd7c33c156abbdead8f32d436e4faf8f097f99b30486a37c618580c3ffe482ba2')
        lines = raw.decode('ascii').splitlines()
        c.backend(lines[lines.index(c.OPEN):lines.index(c.ATTACH)+1], None)
        self.assertNotIn(b'gpu-submit-stats ', raw)
        self.assertEqual(raw.count(b'runtime-stats '), 806)
        total = count = 0
        for i, line in enumerate(lines):
            if line.startswith('progress '):
                p = c.fields(line, 'progress', c.PROGRESS)
                r = c.fields(lines[i+1], 'runtime-stats', c.RUNTIME)
                self.assertTrue(p.items() <= r.items())
                self.assertTrue(4000000 <= r['retired'] - total < 4000000 + c.SLICE)
                total = r['retired']
                count += 1
        self.assertEqual(count, 806)
        start = next(i for i, line in enumerate(lines) if line.startswith('progress '))
        with self.assertRaises(ValueError):
            c.group(lines[start:start+4], {}, (4000000, 8000000000, 1100000))


if __name__ == '__main__':
    unittest.main()
