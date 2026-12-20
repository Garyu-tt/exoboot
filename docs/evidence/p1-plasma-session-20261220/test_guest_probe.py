"""Memory-only parser fixtures. Never instantiate Guest or run a command."""
import json
from pathlib import Path
import unittest
from unittest.mock import patch

import guest_probe as p


import check_session as c

EVIDENCE = Path(__file__).resolve().parents[1]

RAW = c.read(EVIDENCE / c.QEMU / 'serial.log',
             'a293995b4f867d48dbf70262c0a939b4b519d7fd63e2c5b5e1045f5ec7697313')
KWIN = RAW[RAW.index(b'KWin Support Information:'):].split(b'\x1b', 1)[0].replace(b'\r\n', b'\n')
NONCE = b'f' * 32
BOOT = b'00000000-0000-0000-0000-000000000000\n'
PREFIX = b'UNIT TEST ONLY, NOT A CAPTURE\n'
CANARY = b'PRIVATE-canary=discard-me'


class Fixture:
    def __init__(self):
        self.names = {
            'org.freedesktop.login1': (8, 'systemd-logind', 0),
            'org.freedesktop.systemd1': (22, 'systemd', 1000),
            'org.kde.KWin': (420, 'kwin_wayland', 1000),
            'org.kde.plasmashell': (490, 'plasmashell', 1000)}
        self.proc = {pid: (name, uid) for pid, name, uid in self.names.values()}
        self.data = [b'PATH='+CANARY, b'XDG_RUNTIME_DIR=/run/user/1000',
                     b'XDG_SESSION_TYPE=wayland', b'WAYLAND_DISPLAY=wayland-0',
                     b'XAUTHORITY='+CANARY+b'\nP1-PLASMA-END:'+NONCE]
        self.logind = (b'Name=p1\nSeat=seat0\nState=active\nActive=yes\nRemote=no\nClass=user\n'
                       b'User=1000\nType=wayland\nId=3\nLeader=2\n')
        self.ps = b' 420 kwin_wayland\n 490 plasmashell\n 70 dolphin\n 71 '+CANARY+b'\n'
        self.kwin = KWIN + b'private=' + CANARY + b'\n'
        self.fail = self.rename = self.reboot = self.reuse = self.conflict = False
        self.after = False
        self.socket_missing = None

    def read(self, path):
        if path == 'sys/kernel/random/boot_id':
            return BOOT.replace(b'0', b'1') if self.reboot and self.after else BOOT
        if path == '1/comm':
            return b'systemd\n'
        pid, kind = path.split('/')
        comm, uid = self.proc[int(pid)]
        if kind == 'stat':
            tick = b'10' if self.reuse and self.after else b'9'
            return b'%s (%s) S ' % (pid.encode(), comm.encode()) + b'0 '*18 + tick + b'\n'
        if kind == 'status':
            return b'Uid:\t%d\t%d\t%d\t%d\n' % (uid, uid, uid, uid)
        if kind == 'environ':
            return b'\0'.join(self.data) + b'\0'
        raise AssertionError('unexpected proc path')

    def socket(self, name):
        if name == self.socket_missing:
            raise p.Failure()

    def call(self, cmd, *args, user=False):
        if cmd == '/usr/bin/systemctl':
            assert args[-2] == 'is-active' and user == ('--user' in args)
            return b'active\n'
        if cmd == '/usr/bin/loginctl':
            assert not user and args[1:3] == ('show-session', '3')
            return self.logind
        if cmd == '/usr/bin/ps':
            assert not user and args == ('-u', '1000', '-o', 'pid=,comm=')
            return self.ps
        if cmd == '/usr/lib/qt5/bin/qdbus':
            assert user and args == (':1.420', '/KWin', 'supportInformation')
            if self.fail:
                raise p.Failure(124)
            self.after = True
            return self.kwin
        assert cmd == '/usr/bin/busctl' and '--auto-start=no' in args
        assert user == ('--user' in args)
        if 'get-property' in args:
            assert user and args[-4] == ':1.22' and args[-1] == 'Environment'
            return json.dumps(dict(type='as', data=[k.decode() for k in self.data])).encode()
        op, _, arg = args[-3:]
        if op == 'GetNameOwner':
            pid, _, uid = self.names[arg]
            assert user == (uid == 1000)
            if self.rename and self.after and pid == 420:
                pid = 490
            return b's ":1.%d"\n' % pid
        pid = int(arg.split('.')[1])
        if op == 'GetConnectionUnixProcessID':
            return b'u %d\n' % pid
        assert op == 'GetConnectionUnixUser'
        uid = self.proc[pid][1]
        return b'u %d\n' % (0 if self.conflict and pid == 490 else uid)


def verify(wire):
    return c.evidence(PREFIX + wire, dict(serial_prefix_bytes_before_input=len(PREFIX),
                      nonce=NONCE.decode(), guest_boot_id=BOOT.strip().decode(),
                      serial_prefix_sha256_before_input=c.digest(PREFIX)))


class Probe(unittest.TestCase):
    def setUp(self):
        guard = patch.object(p, 'Guest', side_effect=AssertionError('live I/O forbidden'))
        guard.start()
        self.addCleanup(guard.stop)

    def capture(self, obj):
        rc, wire = p.collect(obj, '3', NONCE)
        self.assertNotIn(CANARY, wire)
        return rc, wire

    def test_control_projection_and_current_verifier(self):
        rc, wire = self.capture(Fixture())
        self.assertEqual(rc, 0)
        report = verify(wire.replace(b'\n', b'\r\n'))
        self.assertTrue(report['dual_bus_owners_checked'])
        self.assertEqual(report['kwin_renderer'], 'software')
        self.assertEqual(report['app_processes'], ['dolphin'])
        self.assertFalse(report['wayland_client_checked'])
        self.assertFalse(report['hardware_acceleration_confirmed'])
        self.assertEqual(c.renderer_report.kwin(p.support(KWIN))['renderer'],
                         c.renderer_report.kwin(KWIN)['renderer'])
        self.assertLess(len(p.support(KWIN)), 512)
        self.assertNotIn(b'XAUTHORITY=', wire)
        self.assertNotIn(b'PATH=', wire)

    def test_renderer_is_only_a_candidate(self):
        soft = b'llvmpipe (LLVM 20.1.2, 256 bits)'
        for value, expected in (
                (b'virgl (NVIDIA Tegra X1 (rev B) (nvgpu)/integrated)', 'virgl_candidate'),
                (b'virgl (' + soft + b')', 'virgl_with_software_backend'),
                (b'NVIDIA Tegra X1 (rev B) (nvgpu)/integrated', 'unclassified')):
            obj = Fixture()
            obj.kwin = KWIN.replace(soft, value)
            rc, wire = self.capture(obj)
            self.assertEqual(rc, 0)
            out = verify(wire)
            self.assertEqual(out['kwin_renderer'], expected)
            self.assertFalse(out['both_report_virgl'])
            self.assertFalse(out['hardware_acceleration_confirmed'])

    def test_restarts_owner_changes_and_timeout(self):
        for field in ('rename', 'reboot', 'reuse', 'conflict', 'fail'):
            obj = Fixture()
            setattr(obj, field, True)
            rc, wire = self.capture(obj)
            self.assertEqual(rc, 124 if field == 'fail' else 65)
            self.assertNotIn(b'BEGIN', wire)
            with self.assertRaises(ValueError):
                verify(wire)

    def test_wrong_session_and_stale_ps(self):
        for key, value in (('logind', Fixture().logind.replace(b'wayland', b'x11')),
                           ('ps', b' 420 kwin_wayland\n 491 plasmashell\n'),
                           ('ps', Fixture().ps + b' 499 kwin_wayland\n'),
                           ('socket_missing', 'bus'), ('socket_missing', 'wayland-0')):
            obj = Fixture()
            setattr(obj, key, value)
            self.assertNotEqual(self.capture(obj)[0], 0)

    def test_invalid_fields_never_forwarded(self):
        for data in (KWIN + b'OpenGL renderer string: '+CANARY+b'\n',
                     KWIN.replace(b'llvmpipe (LLVM 20.1.2, 256 bits)', b'virgl ('+CANARY+b')'),
                     KWIN.replace(b'Active: true', b'Active: false')):
            obj = Fixture()
            obj.kwin = data
            self.assertNotEqual(self.capture(obj)[0], 0)
        obj = Fixture()
        obj.data[2] = b'XDG_SESSION_TYPE='+CANARY
        self.assertNotEqual(self.capture(obj)[0], 0)
        obj = Fixture()
        obj.data.append(b'FOO\nINJECTION='+CANARY)
        self.assertNotEqual(self.capture(obj)[0], 0)

    def test_override_presence_survives_without_values(self):
        obj = Fixture()
        obj.data.append(b'MESA_LOADER_DRIVER_OVERRIDE='+CANARY)
        rc, wire = self.capture(obj)
        self.assertEqual(rc, 0)
        self.assertIn(b'\nMESA_LOADER_DRIVER_OVERRIDE\n', wire)
        with self.assertRaises(ValueError):
            verify(wire)

    def test_reject_bad_inputs_before_io(self):
        for sid, nonce in [('3\n', NONCE), ('--help', NONCE), ('3', b'BAD')]:
            with self.assertRaises(p.Failure):
                p.collect(None, sid, nonce)


if __name__ == '__main__':
    unittest.main()
