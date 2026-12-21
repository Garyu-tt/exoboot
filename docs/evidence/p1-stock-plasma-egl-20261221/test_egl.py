"""Synthetic data only. No child process, live session or guest interaction."""
import hashlib
import json
from pathlib import Path
import sys
import tempfile
import types
import unittest
from unittest.mock import patch

import check_egl as c

probe = types.ModuleType('guest_probe')
exec(compile(c.builder.build(), 'guest_probe_egl.py', 'exec'), probe.__dict__)
with patch.dict(sys.modules, {'guest_probe': probe, 'check_session': c.session,
                              'check_wide_interval': c.wide}):
    base = c.module(c.ROOT/c.p.SESSION/'test_guest_probe.py',
                    'b412594506bc1d003a83df438c8824ac5cbd4feafbd94621f7377e2daa8f3300')
    joint = c.module(c.WIDE/'test_wide_interval.py',
                     'a3df8877beb17df663f5d3647e1c631b06bd44cd214a429cb91564e50495b20e')

GL = b'virgl (Tegra X1)'
EGL = (b'Wayland platform:\nEGL vendor string: Mesa Project\n'
       b'OpenGL core profile renderer: '+GL+b'\nOpenGL ES profile renderer: '+GL+b'\n')
BIN = c.wide.w.BINARY_SHA


class Fake(base.Fixture):
    def __init__(self):
        super().__init__()
        self.egl, self.fail_egl = EGL, False
        self.display, self.displays, self.swap = 17, 0, 0

    def socket(self, name):
        super().socket(name)
        if name == 'wayland-0':
            self.displays += 1
            if self.displays == self.swap:
                self.display += 1
        return 2, self.display

    def call(self, cmd, *args, user=False, client=False):
        if client:
            if (not user or cmd != '/usr/bin/eglinfo' or args != ('-B', '-p', 'wayland')
                    or not self.after):
                raise AssertionError('unexpected command')
            if self.fail_egl:
                raise probe.Failure(124)
            return c.ENV, self.egl
        return super().call(cmd, *args, user=user)


class GuestTests(unittest.TestCase):
    def test_exact_package(self):
        src = c.builder.build()
        self.assertEqual(len(src), c.PROBE_BYTES)
        self.assertEqual(hashlib.sha256(src).hexdigest(), c.PROBE_SHA)
        self.assertIn(b'extra_groups=extra', src)
        self.assertIn(b'env=env', src)

    def test_actual_child_arguments_with_inert_io(self):
        account = types.SimpleNamespace(pw_name='p1', pw_gid=1000)
        pwd = types.SimpleNamespace(getpwuid=lambda uid: account if uid == 1000 else None)
        grp = types.SimpleNamespace(getgrnam=lambda n: types.SimpleNamespace(
            gr_gid={'render': 35, 'video': 42}[n]))
        args = ('/usr/bin/eglinfo', '-B', '-p', 'wayland')
        for allowed, expected in [([1000, 0, 18], ()), ([42, 18], (42,)),
                                  ([35, 18, 42], (35, 42))]:
            with patch.dict(sys.modules, {'pwd': pwd, 'grp': grp}), \
                    patch.object(probe.os, 'getgrouplist', return_value=allowed, create=True), \
                    patch.object(probe.subprocess, 'Popen') as launch, \
                    patch.object(probe.selectors, 'DefaultSelector') as selector, \
                    patch.object(probe.os, 'read', side_effect=[EGL, b'']):
                child = launch.return_value.__enter__.return_value
                child.wait.return_value = child.poll.return_value = 0
                selector.return_value.__enter__.return_value.select.return_value = [1]
                channel = probe.Guest()
                self.assertEqual(channel.call(*args, user=True, client=True), (c.ENV, EGL))
                self.assertEqual(launch.call_count, 1)
                self.assertEqual(launch.call_args.args, (args,))
                opts = launch.call_args.kwargs
                self.assertEqual((opts['user'], opts['group'], opts['extra_groups']),
                                 (1000, 1000, expected))
                self.assertEqual(opts['env'], dict(
                    LC_ALL='C', PATH='/usr/bin:/bin', SYSTEMD_COLORS='0',
                    HOME='/home/p1', XDG_RUNTIME_DIR='/run/user/1000',
                    DBUS_SESSION_BUS_ADDRESS='unix:path=/run/user/1000/bus',
                    XDG_SESSION_TYPE='wayland', WAYLAND_DISPLAY='wayland-0'))
                child.kill.assert_not_called()
                with self.assertRaises(probe.Failure):
                    channel.call(*args, client=True)
                self.assertEqual(launch.call_count, 1)

    def test_paired(self):
        mock = Fake()
        rc, wire = probe.collect(mock, '3', base.NONCE)
        self.assertEqual((rc, mock.displays, wire.count(base.NONCE)), (0, 3, 19))
        self.assertNotIn(base.CANARY, wire)
        r = base.verify(wire)
        self.assertTrue(r['wayland_client_checked'])
        self.assertEqual(r['kwin_renderer'], 'software')
        self.assertFalse(r['both_report_virgl'])

    def test_no_partial_output(self):
        for name, value in [('swap', 2), ('swap', 3), ('fail_egl', True),
                            ('fail', True), ('rename', True), ('reboot', True), ('reuse', True),
                            ('socket_missing', 'wayland-0'), ('egl', b''),
                            ('egl', EGL+b'X11 platform:\n'), ('egl', EGL+b'\0\n'),
                            ('egl', EGL+base.NONCE+b'\n'), ('egl', EGL+b'x'*65536+b'\n')]:
            with self.subTest(name=name):
                mock = Fake()
                setattr(mock, name, value)
                rc, raw = probe.collect(mock, '3', base.NONCE)
                self.assertNotEqual(rc, 0)
                self.assertEqual(raw.count(base.NONCE), 1)
                self.assertNotIn(b'P1-PLASMA-BEGIN:', raw)
                self.assertNotIn(base.CANARY, raw)


def response(kwin=GL, egl=EGL, env=c.ENV):
    old = joint.pre.response().replace(b'softpipe', kwin)
    tag = joint.pre.NONCE.encode()
    slot = (joint.pre.GUEST+'\n').encode()+b'P1-PLASMA-RECHECK:'
    if old.count(slot) != 1:
        raise ValueError('synthetic shape')
    return old.replace(slot, env+b'P1-PLASMA-EGLENV:'+tag+b':0\n'+egl+
                       b'P1-PLASMA-EGLINFO:'+tag+b':0\n'+slot)


class Evidence(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.folder = Path(self.temp.name)

    def fixture(self, kwin=GL, egl=EGL, env=c.ENV, change=None, reply=103900000000):
        meta, binary, argv, log = joint.installed.bundle(joint.ARGV, joint.WIDE_HEADER, binary=BIN)
        owner = meta['identity']
        f = joint.pre.Review()
        f.root = self.folder
        # The synthetic owner is common to the stock and GPU fixture builders.
        with patch.object(joint.pre, 'HOST', owner['host_boot_id']), \
                patch.object(joint.pre, 'GUEST', owner['guest_boot_id']):
            wire = response(kwin, egl, env)
            f.build(wire=change(wire) if change else wire)
        f.meta.update(host_pid=owner['host_pid'], host_start_ticks=owner['host_start_ticks'],
                      start_monotonic_ns=99500000000, end_monotonic_ns=105000000000)
        f.receipt()
        f.link.update(schema='s36-prefix-egl-v2', first_input_ns=99350000000, probe_exit_ns=104500000000)
        f.link['integrity'].update(monotonic_ns=99400000000, path=c.PROBE, bytes=c.PROBE_BYTES,
                                   sha256=c.PROBE_SHA)
        for stage, tick in [('boot', 99250000000), ('prompt', 99300000000),
                            ('ready', 99450000000), ('reply', reply)]:
            f.link[stage]['monotonic_ns'] = tick
            for key in ('host_pid', 'host_start_ticks', 'argv_nul_sha256', 'binary_sha256'):
                f.link[stage]['identity'][key] = owner[key]
        f.save('argv.nul', argv)
        f.save('runner.log', log)
        self.interval_pin = f.save('interval.json', c.p.stdout(meta))
        self.f = f
        try:
            session = c.session.future(self.folder, f.pin)
        except (ValueError, KeyError):
            session = {}
        f.link['session_sha256'] = f.save('session.json', c.p.stdout(session))

    def inputs(self):
        return dict(folder=self.folder, binary_sha256=BIN, link_sha256=self.f.seal(),
                    receipt_sha256=self.f.pin)

    def check(self):
        args = self.inputs()
        self.f.save('prefix-egl.json', c.p.stdout(c.prefix(**args)))
        stats = c.wide.w.archive(self.folder, self.interval_pin, BIN, self.f.pin)
        self.f.save('submits.json', c.p.stdout(stats))
        return c.interval(**args, interval_sha256=self.interval_pin)

    def test_measurement_scopes(self):
        for kwin, egl, both in [(GL, EGL, True), (b'llvmpipe', EGL, False),
                                (GL, EGL.replace(GL, b'virgl (softpipe)', 1), False),
                                (GL, EGL.replace(GL, b'llvmpipe'), False)]:
            with self.subTest(kwin=kwin, egl=egl):
                self.fixture(kwin, egl)
                r = self.check()
                self.assertIs(r['both_report_virgl'], both)
                self.assertEqual(len(r['client_profiles']), 2)
                self.assertEqual(r['device_submits_before_reply']['delta']['nonempty'], 1)
                for k in (*c.session.LIMITS, 'guest_process_overlap_proved',
                          'client_socket_peer_verified', 'execution_verified_here',
                          'application_attributed', 'physical_source_authenticated'):
                    self.assertIs(r[k], False)
                for word in ('/run/', 'P1-PLASMA-', joint.pre.NONCE, 'XDG_'):
                    self.assertNotIn(word, json.dumps(r))

    def test_client_protocol(self):
        for env in (c.ENV+b'WAYLAND_SOCKET\n', c.ENV+b'LD_LIBRARY_PATH\n', c.ENV+b'DISPLAY\n',
                    c.ENV.replace(b'wayland-0', b'wayland-2'), c.ENV.replace(b'1000', b'0')):
            self.fixture(env=env)
            with self.assertRaises(ValueError):
                c.prefix(**self.inputs())
        for data in (b'', EGL+EGL, EGL.replace(b'Wayland', b'X11'), EGL+b'Other renderer: fake\n',
                     EGL+b'X11 platform:\n', EGL+b'X11 platform:  \n',
                     EGL+b'OpenGL compatibility profile renderer : llvmpipe\n',
                     EGL+b'OpenGL compatibility profile renderer\t: llvmpipe\n',
                     EGL.replace(b' renderer:', b' name:')):
            self.fixture(egl=data)
            with self.assertRaises(ValueError):
                c.prefix(**self.inputs())

    def test_extension_names(self):
        self.fixture(egl=b'EGL_EXT_platform_wayland GL_MESA_query_renderer\n'+EGL)
        self.assertTrue(self.check()['both_report_virgl'])

    def test_marker_count_and_order(self):
        for fun in (lambda w: joint.pre.response(),
                    lambda w: w.replace(b'EGLENV:', b'EGLINFO:'),
                    lambda w: w.replace(b'P1-PLASMA-EGLINFO:', b'P1-PLASMA-EXTRA:'),
                    lambda w: w.replace(b':0\n', b':1\n', 1),
                    lambda w: w.replace(b'KWINENV:', b'KWINBUS:'),
                    lambda w: w.replace(b'P1-PLASMA-RECHECK:', b'P1-PLASMA-EGLENV:'),
                    lambda w: w.replace(b':0\nWayland platform:', b':124\nWayland platform:'),
                    lambda w: w+b'prompt', lambda w: w.replace(b'1000 40\n', b'1000 40\nWAYLAND_SOCKET\n')):
            self.fixture(change=fun)
            with self.assertRaises(ValueError):
                c.prefix(**self.inputs())

    def test_identity_and_script(self):
        for name, value in [('path', '/run/guest_probe.py'), ('sha256', c.p.PROBE_SHA),
                            ('bytes', c.p.PROBE_BYTES), ('status', False), ('monotonic_ns', 1)]:
            self.fixture()
            self.f.link['integrity'][name] = value
            with self.assertRaises(ValueError):
                c.prefix(**self.inputs())
        for k in ('boot', 'prompt', 'ready', 'reply'):
            self.fixture()
            self.f.link[k]['identity']['host_pid'] += 1
            with self.assertRaises(ValueError):
                c.prefix(**self.inputs())
        self.fixture()
        self.f.link['schema'] = 's36-prefix-v1'
        with self.assertRaises(ValueError):
            c.prefix(**self.inputs())

    def test_interval_and_seals(self):
        self.fixture(reply=103200000000)
        with self.assertRaises(ValueError):
            self.check()
        self.fixture()
        self.check()
        args = self.inputs()
        for name in ('prefix-egl.json', 'session.json', 'argv.nul', 'serial.log', 'runner.log',
                     'interval.json', 'link.json', 'receipt.json', 'stock.json', 'submits.json'):
            path = self.folder/name
            original = path.read_bytes()
            path.write_bytes(original+b' ')
            with self.assertRaises(ValueError):
                c.interval(**args, interval_sha256=self.interval_pin)
            path.write_bytes(original)


if __name__ == '__main__':
    unittest.main()
