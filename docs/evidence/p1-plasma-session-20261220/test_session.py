"""Parser regressions only. No generated run, receipt or evidence files."""
import json
from pathlib import Path
import unittest
from unittest.mock import patch

import check_session as c


ROOT = Path(__file__).resolve().parents[1]
Q = ROOT / c.QEMU
META = json.loads(c.read(Q / 'result.json', c.RESULT))
RAW = c.read(Q / 'serial.log', META['artifacts']['serial.log']['sha256'])


class Archive(unittest.TestCase):
    def test_control_and_s33(self):
        result = c.historical(ROOT)
        qemu = result['qemu_control_03']
        self.assertEqual((qemu['artifacts_checked'], qemu['ordered_markers']), (10, 9))
        self.assertEqual(qemu['kwin_renderer'], 'software')
        self.assertIsNone(qemu['logind_show_session_type'])
        self.assertIsNone(qemu['process_override_audit'])
        self.assertEqual(result['s33']['raw_status'], 3)
        self.assertFalse(result['s33']['kde_proved'])
        self.assertFalse(result['hardware_acceleration_confirmed'])
        output = json.dumps(result)
        for secret in [META['nonce'], 'DBUS_SESSION_BUS_ADDRESS', '/home/', 'XDG_RUNTIME_DIR']:
            self.assertNotIn(secret, output)

    def test_archive_cannot_be_submitted_as_new_session(self):
        with self.assertRaises(ValueError):
            c.evidence(RAW, META)
        with self.assertRaises(ValueError):
            c.read(Q / 'serial.log', '0' * 64)

    def test_old_output_echo_duplication_and_wrong_status(self):
        nonce = META['nonce'].encode()
        marker = b'P1-PLASMA-SUPPORT:' + nonce + b':0\r\n'
        for new in (b'echo ' + marker, marker + marker, marker[:-3] + b'1\r\n',
                    marker.replace(nonce, b'0' * 32)):
            self.assertIn(marker, RAW)
            with self.assertRaises(ValueError):
                c.control(RAW.replace(marker, new), META)
        with self.assertRaises(ValueError):
            c.control(b'!' + RAW[1:], META)
        with self.assertRaises(ValueError):
            c.control(RAW[:-300], META)

    def test_wrong_seat_process_or_session(self):
        for source in (b'1000 p1   seat0 tty1', b'kwin_wayland    /usr/bin/',
                       b'plasmashell     /usr/bin/', b'XDG_SESSION_TYPE='):
            self.assertIn(source, RAW)
            with self.assertRaises(ValueError):
                c.control(RAW.replace(source, b'__', 1), META)


class Fields(unittest.TestCase):
    """Deliberately synthetic fields, never serialised as run evidence."""

    def setUp(self):
        self.logind = (b'Id=test\nName=p1\nUser=1000\nType=wayland\nClass=user\nRemote=no\n'
                       b'Seat=seat0\nState=active\nActive=yes\nLeader=2\n')
        self.env = (b'1000\nPATH\nXDG_RUNTIME_DIR=/run/user/1000\nXDG_SESSION_TYPE=wayland\n'
                    b'WAYLAND_DISPLAY=wayland-0\nQT_QPA_PLATFORMTHEME\n')

    def test_logind(self):
        c.logind(self.logind)
        for key in (b'Name', b'User', b'Type', b'Class', b'Remote', b'Active', b'Seat', b'State'):
            with self.assertRaises(ValueError):
                c.logind(self.logind.replace(key+b'=', key+b'=wrong'))
        with self.assertRaises(ValueError):
            c.logind(self.logind + b'Type=x11\n')

    def test_environment_names_only(self):
        c.environment(self.env)
        for bad in (b'LIBGL_ALWAYS_SOFTWARE', b'MESA_LOADER_DRIVER_OVERRIDE', b'DRI_PRIME',
                    b'GALLIUM_DRIVER', b'KWIN_COMPOSE', b'LD_PRELOAD', b'QT_QUICK_BACKEND',
                    b'VIRGL_DEBUG', b'PATH', b'PRIVATE=redacted', b'__EGL_VENDOR_LIBRARY_DIRS'):
            with self.assertRaises(ValueError):
                c.environment(self.env + bad + b'\n')
        with self.assertRaises(ValueError):
            c.environment(self.env.replace(b'1000', b'0', 1))

    def evaluate(self, status=None, change=None):
        # Feed parser fragments in memory. KWin itself is the real llvmpipe control.
        _, archived = c.interval(RAW, META)
        log = archived[7].split(b'PID COMMAND         COMMAND\n', 1)[1].split(b'Module ', 1)[0]
        self.assertEqual(c.user_processes(log)['kwin_wayland'], [420])
        parts = dict(PID1=b'systemd\n', SDDM=b'active\n', LOGIND=self.logind, LOGIN1=b'u 2\n',
                     TARGET=b'active\n', SOCKET=b'', PS=log, KWINBUS=b'u 420\n', SHELLBUS=b'u 490\n',
                     MANAGER=self.env, KWINENV=self.env.replace(b'1000', b'1000 420', 1),
                     SHELLENV=self.env.replace(b'1000', b'1000 490', 1),
                     SUPPORT=archived[4].partition(b'\x1b')[0])
        bid = '00000000-0000-0000-0000-000000000000'
        parts['BOOT'] = parts['RECHECK'] = (bid + '\n').encode()
        tags = c.CORE + (c.CLIENT if status else []) + ['RECHECK']
        parts.update(change or {})
        rows = [('BEGIN', '')] + [(k, (status or {}).get(k, '0')) for k in tags] + [('END', '')]
        with patch.object(c, 'interval', return_value=(rows, [parts.get(k, b'') for k in tags] + [b''])):
            return c.evidence(b'', {'guest_boot_id': bid, 'nonce': 'test-only'})

    def test_no_client_or_failed_client(self):
        for result in (self.evaluate(), self.evaluate({'EGLINFO': '124'})):
            self.assertTrue(result['session_checks_passed'])
            self.assertFalse(result['wayland_client_checked'])
            self.assertFalse(result['both_report_virgl'])
            self.assertFalse(result['hardware_acceleration_confirmed'])
        self.assertEqual(self.evaluate({'EGLINFO': '124'})['statuses']['EGLINFO'], 124)

    def test_ownership_run_and_overrides(self):
        for change in (dict(KWINBUS=b'u 490\n'), dict(LOGIN1=b'u 420\n'), dict(SHELLBUS=b''),
                       dict(RECHECK=b''), dict(SDDM=b'inactive\n'), dict(SHELLENV=self.env),
                       dict(MANAGER=self.env+b'LD_LIBRARY_PATH\n')):
            with self.assertRaises(ValueError):
                self.evaluate(change=change)
        for tag in c.CORE + ['RECHECK']:
            with self.assertRaises(ValueError):
                self.evaluate({tag: '1'})

    def test_eglinfo_independent_of_compositor(self):
        egl = b'Wayland platform:\nEGL vendor string: test\nOpenGL ES profile renderer: virgl (test)\n'
        result = self.evaluate({'EGLINFO': '0'}, dict(EGLENV=self.env, EGLINFO=egl))
        self.assertTrue(result['wayland_client_checked'])
        self.assertEqual(result['client_profiles']['OpenGL ES profile'], 'virgl_candidate')
        self.assertFalse(result['both_report_virgl'])
        with self.assertRaises(ValueError):
            self.evaluate({'EGLINFO': '0'}, dict(EGLENV=self.env+b'GALLIUM_DRIVER\n', EGLINFO=egl))


if __name__ == '__main__':
    unittest.main()
