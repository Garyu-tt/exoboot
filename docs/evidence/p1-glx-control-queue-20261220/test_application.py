"""Artificial records in memory only. Never run or collect an application."""
from copy import deepcopy
import io
import json
from pathlib import Path
import unittest

import review_application as r
import test_submits as fixture
from review_stock import PINS, MODULE, GLES, review_module

NS = 10**9
ENV = ('1000\nPATH\nXDG_RUNTIME_DIR=/run/user/1000\nXDG_SESSION_TYPE=wayland\n'
       'WAYLAND_DISPLAY=wayland-0\nDISPLAY\nXAUTHORITY\n')
BEFORE = (b'GL_RENDERER   = virgl\nGL_VERSION    = 4.5 (Compatibility Profile) Mesa 25.2.8\n'
          b'GL_VENDOR     = Mesa\nGL_EXTENSIONS = GL_ARB_sync GL_ARB_fragment_shader \nVisualID 33, 0x21\n')
AFTER = BEFORE + b'30 frames in 5.0 seconds =  6.000 FPS\n'


class Archive:
    """Only permit read-only access to the named synthetic bytes."""
    def __init__(self, data, name=None):
        self.data = data
        self.name = name

    def __truediv__(self, name):
        return Archive(self.data, name)

    def is_dir(self):
        return self.name is None

    def is_file(self):
        return self.name in self.data

    def is_symlink(self):
        return False

    def stat(self):
        self.st_size = len(self.data[self.name])
        return self

    def open(self, mode):
        if mode != 'rb':
            raise AssertionError('attempted write')
        return io.BytesIO(self.data[self.name])


def plasma():
    meta = deepcopy(fixture.PLASMA)
    meta.update(start_monotonic_ns=101*NS, end_monotonic_ns=105*NS)
    prefix = b'mock input\n'
    session = dict(BOOT=meta['guest_boot_id']+'\n', PID1='systemd\n', SDDM='active\n',
                   LOGIND='Id=1\nName=p1\nUser=1000\nType=wayland\nClass=user\nRemote=no\n'
                          'Seat=seat0\nState=active\nActive=yes\nLeader=2\n',
                   LOGIN1='u 5\n', TARGET='active\n', SOCKET='', PS='420 kwin_wayland\n490 plasmashell\n',
                   KWINBUS='u 420\n', SHELLBUS='u 490\n', MANAGER=ENV,
                   KWINENV=ENV.replace('1000\nPATH', '1000 420\nPATH'),
                   SHELLENV=ENV.replace('1000\nPATH', '1000 490\nPATH'),
                   SUPPORT='KWin Support Information:\nKWin version: 5.27\nOperation Mode: Xwayland\n'
                           'Output backend\n==============\nName: DRM\nActive: true\nCompositing is active\n'
                           'Compositing Type: OpenGL\nOpenGL platform interface: EGL\nMesa version: 25.2.8\n'
                           'OpenGL renderer string: virgl\nOpenGL vendor string: Mesa\n',
                   RECHECK=meta['guest_boot_id']+'\n')
    marker = lambda tag: 'P1-PLASMA-' + tag + ':' + meta['nonce']
    wire = marker('BEGIN')+'\n'
    for name in r.session.CORE + ['RECHECK']:
        wire += session[name]+marker(name)+':0\n'
    data = prefix + (wire+marker('END')+'\n').encode()
    meta.update(serial_sha256=r.sha(data), serial_prefix_sha256_before_input=r.sha(prefix),
                serial_prefix_bytes_before_input=len(prefix))
    return meta, data


def trace():
    def row(j, who, tag, command, seq, ctx, fence):
        return (f'  {who} [000] ...1. 20.000{j:03}: virtio_gpu_cmd_{tag}: vdev=1 vq=0 name=control '
                f'type=0x{command:x} flags=0x{int(bool(fence))} fence_id={fence} ctx_id={ctx} num_free=241 seqno={seq}')
    done = 'kworker/0:2-8 (    8)'
    # Two distinct application threads interleaved with KWin and a resource flush.
    return [
        row(1, 'glxgears-200 (  200)', 'queue', 0x207, 42, 3, 83),
        row(2, 'kwin_wayland-420 (  420)', 'queue', 0x207, 43, 9, 84),
        row(3, done, 'response', 0x1100, 42, 3, 83),
        row(4, done, 'response', 0x1100, 43, 9, 84),
        row(5, 'kworker-9 (    9)', 'queue', 0x104, 44, 0, 0),
        row(6, done, 'response', 0x1100, 44, 0, 0),
        row(7, 'glxgear:gl-201 (  200)', 'queue', 0x207, 45, 3, 85),
        row(8, done, 'response', 0x1100, 45, 3, 85),
    ]


def body(rows):
    return ('\n'.join(rows)+'\n').encode()


def build(empty=1):
    m, data = plasma()
    env = ENV.replace('1000\nPATH', '1000 200\nPATH').encode()
    before = dict(guest_boot_id=m['guest_boot_id'], guest_ns=19*NS, pid=200, start_ticks=800,
                  tasks={'200': 800, '201': 801}, uid=1000, exe_sha256=r.MAPPED[r.EXE],
                  mapped_sha256=deepcopy(r.MAPPED), argv=['/usr/bin/glxgears', '-info'],
                  render_dev='226:128', driver='virtio_gpu', virtio_index=1, mmio='f0003000',
                  stdout_inode=1777, stdout_bytes=len(BEFORE), stdout_sha256=r.sha(BEFORE))
    after = deepcopy(before)
    after.update(guest_ns=21*NS, stdout_bytes=len(AFTER), stdout_sha256=r.sha(AFTER))
    raw = body(trace())
    tail = b''.join(fixture.sample(n, nonempty=2*n-1-empty, size=8*n) for n in range(2, 11))
    boot = fixture.LEFT.replace(b'bzimage-bytes=111 bzimage-sha256=' + r.sha(b'fixture').encode(),
                                f'bzimage-bytes={r.KERNEL_BYTES} bzimage-sha256={r.KERNEL_SHA}'.encode())
    boot = boot.replace(b'kernel=111 initrd=22', b'kernel=15128968 initrd=38792704')
    boot = boot.replace(b'ro bytes=1024 ', b'ro bytes=3221225472 ')
    boot = boot.replace(b'original-sha256='+r.sha(b'fixture').encode(), b'original-sha256='+r.BASE.encode())
    interval, log = fixture.bundle(left=boot, tail=tail)
    interval['right']['before']['monotonic_ns'] = 109*NS
    interval['right']['after']['monotonic_ns'] = 110*NS
    files = {'receipt.json': json.dumps(m).encode(), 'serial.log': data, 'application.env': env,
             'application.stdout': AFTER, 'application.stderr': b'', 'control.trace': raw, 'runner.log': log,
             'interval.json': json.dumps(interval).encode(), 'argv.nul': fixture.ARGV}
    a = dict(schema='p1-glx-control-queue-v1', owner={k: m[k] for k in r.OWNER},
             plasma_receipt_sha256=r.sha(files['receipt.json']), host_start_ns=100*NS + NS//2,
             host_end_ns=106*NS, ext4_sha256=r.BASE, kernel=r.K, module_sha256=r.MOD_SHA,
             before=before, after=after, environment_sha256=r.sha(env), stderr_sha256=r.sha(b''),
             trace=dict(clock='mono', entries=8, written=8, overrun=0, dropped=0, commit_overrun=0,
                        sha256=r.sha(raw)))
    return a, files


def evaluate(a, files, full=False):
    data = json.dumps(a).encode()
    args = (r.sha(files['interval.json']), fixture.BIN) if full else ()
    return r.verify(Archive(dict(files, **{'application.json': data})), r.sha(data), r.sha(files['receipt.json']), *args)


class TestStock(unittest.TestCase):
    def test_recorded_static_results(self):
        s = json.loads((Path(__file__).parent / 'stock.json').read_text())
        self.assertEqual(s['sha256'], PINS)
        self.assertIn(MODULE, PINS)
        self.assertIn(GLES, PINS)
        self.assertEqual(s['module']['sha256'], r.MOD_SHA)
        self.assertEqual(s['kernel_sha256'], r.KERNEL_SHA)
        self.assertFalse(s['guest_execution'])
        self.assertFalse(s['acceleration_confirmed'])
        with self.assertRaises(ValueError):
            review_module(b'virtio_gpu_cmd_queue\0virtio_gpu_cmd_response\0')


class TestApplication(unittest.TestCase):
    def test_guest_trace_without_host_telemetry(self):
        report = evaluate(*build())
        self.assertEqual((report['control_pairs'], report['successful_submits'], report['subject_fenced_submits']),
                         (4, 3, 2))
        self.assertIsNone(report['enclosing_host_check'])
        self.assertEqual(report['new_frame_reports'], 1)
        self.assertTrue(report['kwin_and_glx_report_virgl'])
        for key in ('panel_update_verified', 'xwayland_peer_verified', 'hardware_acceleration_confirmed',
                    'physical_session_verified', 'native_wayland_client_proved', 'specific_draw_verified'):
            self.assertIs(report[key], False)
        for value in ('XAUTHORITY', 'WAYLAND_DISPLAY', 'kworker', 'GL_EXTENSIONS', fixture.ID['guest_boot_id']):
            self.assertNotIn(value, json.dumps(report))

    def test_outer_bound_counts_only_guaranteed_nonempty_requests(self):
        for empty in (0, 1):
            report = evaluate(*build(empty), full=True)
            self.assertEqual(report['enclosing_host_check']['subject_nonempty_min'], 2-empty)
            self.assertFalse(report['hardware_acceleration_confirmed'])
        with self.assertRaises(ValueError):
            evaluate(*build(2), full=True)

    def test_guest_thread_and_stock_pins(self):
        for key, value in [('pid', 201), ('uid', 0), ('uid', 1000.0), ('start_ticks', 801), ('tasks', {'200': 800}),
                           ('guest_boot_id', fixture.ID['host_boot_id']), ('exe_sha256', PINS[GLES]),
                           ('mapped_sha256', {}), ('render_dev', '226:0'), ('driver', 'other'), ('virtio_index', 2),
                           ('mmio', 'f0004000'), ('argv', ['/usr/bin/glxgears']), ('guest_ns', 20*NS)]:
            with self.subTest(key=key), self.assertRaises((ValueError, KeyError)):
                a, files = build()
                a['after'][key] = value
                evaluate(a, files)
        a, files = build()
        for k in ('before', 'after'):
            a[k]['tasks']['201'] = True
        with self.assertRaises(ValueError):
            evaluate(a, files)
        a, files = build()
        a['owner']['host_pid'] += 1
        with self.assertRaises(ValueError):
            evaluate(a, files)
        a, files = build()
        for k in ('before', 'after'):
            a[k]['tasks']['420'] = 810
        with self.assertRaises(ValueError):
            evaluate(a, files)

    def test_plasma_pid_table(self):
        def sample(extra, login=b'u 5\n'):
            a, files = build()
            raw = files['serial.log'].replace(b'490 plasmashell\n', b'490 plasmashell\n'+extra, 1)
            files['serial.log'] = raw.replace(b'u 5\n', login, 1)
            meta = json.loads(files['receipt.json'])
            meta['serial_sha256'] = r.sha(files['serial.log'])
            files['receipt.json'] = json.dumps(meta).encode()
            a['plasma_receipt_sha256'] = r.sha(files['receipt.json'])
            return a, files

        a, files = sample(b'  72 dolphin\n73 dolphin\n 74 konsole\n75 helper\n')
        session = r.session.future(Archive(files), a['plasma_receipt_sha256'])
        self.assertEqual(session['app_processes'], ['dolphin', 'konsole'])
        self.assertTrue(evaluate(a, files, full=True)['kwin_and_glx_report_virgl'])
        for extra in (b'420 dolphin\n', b' 490\tkonsole\n', b'420 helper\n',
                      b'75 dolphin\n75 dolphin\n', b'1 konsole\n', b' 5 dolphin\n',
                      b'0420 helper\n', b'0 konsole\n', b'junk\n', b''):
            a, files = sample(extra, b'u 5\n' if extra else b'u 1\n')
            with self.subTest(extra=extra), self.assertRaises(ValueError):
                r.session.future(Archive(files), a['plasma_receipt_sha256'])
            with self.subTest(extra=extra), self.assertRaises(ValueError):
                evaluate(a, files, full=True)

    def test_queue_rejections_with_resealed_trace(self):
        for n, old, new in [
            (0, 'glxgears-200', 'glxgears-420'), (0, '(  200)', '(  420)'), (6, '201 (', '202 ('),
            (2, '0x1100', '0x1200'), (2, '0x1100', '0x1101'), (2, '0x1100', '0x207'),
            (2, 'seqno=42', 'seqno=43'), (3, 'ctx_id=9', 'ctx_id=3'), (6, 'seqno=45', 'seqno=46'),
            (7, 'fence_id=85', 'fence_id=84'), (6, 'flags=0x1', 'flags=0x0'),
            (7, 'vq=0', 'vq=1'), (7, 'vdev=1', 'vdev=2'), (7, '20.000008', '22.000000'),
            (1, '20.000002', '20.000000'), (6, 'num_free=241', 'num_free=257'),
            (2, 'name=control', 'name=cursor'), (7, 'seqno=45', 'seqno=4294967296')]:
            rows = trace()
            self.assertIn(old, rows[n])
            rows[n] = rows[n].replace(old, new)
            with self.subTest(n=n, old=old, new=new), self.assertRaises(ValueError):
                self.with_trace(rows)
        rows = [v.replace('ctx_id=9', 'ctx_id=3') for v in trace()]
        changed = trace()
        changed[4] = changed[4].replace('0x104', '0x201').replace('ctx_id=0', 'ctx_id=3')
        switched = trace()
        switched[6:] = [s.replace('ctx_id=3', 'ctx_id=7') for s in switched[6:]]
        for altered in (rows, changed, switched, trace()[:-1], trace()[1:], trace()[:4]+trace()[6:],
                        trace()[:4]*2, trace() + ['CPU:0 [LOST 1 EVENTS]']):
            with self.assertRaises(ValueError):
                self.with_trace(altered)

    def with_trace(self, rows):
        a, files = build()
        files['control.trace'] = body(rows)
        a['trace'].update(entries=len(rows), written=len(rows), sha256=r.sha(files['control.trace']))
        evaluate(a, files)

    def test_loss_and_truncation(self):
        for k, v in [('dropped', 1), ('overrun', 1), ('commit_overrun', 1), ('entries', 7),
                     ('written', 9), ('clock', 'local'), ('entries', True)]:
            a, files = build()
            a['trace'][k] = v
            with self.assertRaises(ValueError):
                evaluate(a, files)
        a, files = build()
        files['control.trace'] = files['control.trace'][:-1]
        a['trace']['sha256'] = r.sha(files['control.trace'])
        with self.assertRaises(ValueError):
            evaluate(a, files)

    def test_stock_stdout_and_environment(self):
        for old, new in [(b'virgl', b'llvmpipe'), (b'virgl', b'virgl (llvmpipe)'), (b'virgl', b'virgl-test'),
                         (b'GL_RENDERER', b'EGL_VENDOR'), (b'virgl', b'virgl\nGL_RENDERER   = virgl'),
                         (b'6.000', b'9.500'), (b'30 frames', b'0 frames'), (b'0x21', b'0x20')]:
            a, files = build()
            a['before'].update(stdout_bytes=len(BEFORE.replace(old,new)), stdout_sha256=r.sha(BEFORE.replace(old,new)))
            files['application.stdout'] = AFTER.replace(old,new)
            a['after'].update(stdout_bytes=len(files['application.stdout']), stdout_sha256=r.sha(files['application.stdout']))
            with self.subTest(new=new), self.assertRaises(ValueError):
                evaluate(a, files)
        for name in (b'MESA_LOADER_DRIVER_OVERRIDE', b'LD_PRELOAD', b'GLX_VENDOR_LIBRARY_NAME', b'PRIVATE=x'):
            a, files = build()
            files['application.env'] += name+b'\n'
            a['environment_sha256'] = r.sha(files['application.env'])
            with self.assertRaises(ValueError):
                evaluate(a, files)
        a, files = build()
        files['application.stderr'] = b'error\n'
        a['stderr_sha256'] = r.sha(files['application.stderr'])
        with self.assertRaises(ValueError):
            evaluate(a, files)

    def test_mismatch_and_clock_uncertainty(self):
        for k, v in [('host_start_ns', 100*NS), ('host_end_ns', 108*NS), ('host_end_ns', 105*NS),
                     ('host_start_ns', 101*NS), ('module_sha256', r.sha(b'unrelated')),
                     ('ext4_sha256', r.sha(b'different')), ('kernel', 'unsupported')]:
            a, files = build()
            a[k] = v
            with self.subTest(k=k), self.assertRaises(ValueError):
                evaluate(a, files, True)
        a, files = build()
        files['runner.log'] = files['runner.log'].replace(b'gpu-submit-stats', b'missing')
        with self.assertRaises(ValueError):
            evaluate(a, files, True)
        a, files = build()
        files['serial.log'] = files['serial.log'].replace(b'virgl', b'llvmpipe')
        receipt = json.loads(files['receipt.json'])
        receipt['serial_sha256'] = r.sha(files['serial.log'])
        files['receipt.json'] = json.dumps(receipt).encode()
        a['plasma_receipt_sha256'] = r.sha(files['receipt.json'])
        with self.assertRaises(ValueError):
            evaluate(a, files)

    def test_runner_stock_provenance_after_resealing(self):
        for old in (r.KERNEL_SHA.encode(), r.BASE.encode(), b'3221225472'):
            a, files = build()
            interval = json.loads(files['interval.json'])
            log = files['runner.log'].replace(old, b'1' * len(old))
            for name in ('left', 'right'):
                limit = interval[name]['prefix_bytes']
                interval[name]['prefix_sha256'] = r.sha(log[:limit])
            files.update({'runner.log': log, 'interval.json': json.dumps(interval).encode()})
            with self.assertRaises(ValueError):
                evaluate(a, files, True)


if __name__ == '__main__':
    unittest.main()
