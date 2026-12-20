#!/usr/bin/env python3
"""Offline Linux guard tests. Replaced signals, procfs, USB, logs and runtime."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess as sp
import tempfile
import unittest

import g04_binding as b
from test_collect_g04_capture import PINS, SERIAL, RUNNER, PPM, REQUEST, fixture

HERE = Path(__file__).resolve().parent
PAYLOADS = Path(os.environ.get('G04_PAYLOAD_DIR', HERE.parent/'g04'/'sealed'))
ARM = os.environ.get('G04_ARM_BUSYBOX')
STATUS = ('SigCgt:\t0000000000000800\nSigBlk:\t0000000000000000\n'
          'SigIgn:\t0000000000000000\nSigPnd:\t0000000000000000\n'
          'ShdPnd:\t0000000000000000\n')


@unittest.skipUnless(os.name == 'posix', 'requires Linux')
class Offline(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        d = self.d = Path(tmp.name).resolve()
        s = self.s = d/'sample-g04'
        h = self.h = d/'live-http-01'
        c = self.c = s/'capture-01'
        self.a = s/'capture-request-01'
        for f in (s, h, c):
            f.mkdir(mode=0o700)
        self.r = d/'proc'/'27122'
        self.server = d/'proc'/'27152'
        self.r.mkdir(parents=True)
        self.server.mkdir()
        (d/'proc/sys/kernel/random').mkdir(parents=True)
        for f, data in (
            (d/'proc/sys/kernel/random/boot_id', PINS['host_boot_id']),
            (s/'host-boot-id', PINS['host_boot_id']), (s/'start.utc', PINS['start_utc']),
            (s/'runner-pid', '27122'), (h/'server.pid', '27152'),
            (h/'httpd.conf', 'A:172.31.0.1\nD:*'),
            (self.server/'stat', '27152 (demo server) R '+'0 '*18+'23450999 1'),
            (s/'runner-start.stat', '27122 (mock) R '+'0 '*18+'23450111 1'),
            (self.r/'stat', '27122 (mock PID) R '+'0 '*18+'23450111 1'),
        ):
            f.write_text(data+'\n')
        (self.r/'status').write_text(STATUS)
        (d/'loader').write_bytes(b'test-loader')
        (d/'runtime').write_bytes(b'test-runtime')
        (s/'launcher.sh').write_bytes(b'test-launcher')
        (s/'argv.nul').write_bytes(b'test-argv')
        (self.r/'cmdline').write_bytes(b'test-argv')
        (self.r/'exe').symlink_to(d/'loader')
        (s/'runner.log').write_bytes(RUNNER.split(b'native-presenter capture=requested')[0])
        (s/'serial.log').write_bytes(SERIAL)
        for phase, pin in b.PAYLOADS.items():
            raw = (PAYLOADS/(phase+'.txt')).read_bytes()
            self.assertEqual(b.sha(raw), pin)
            folder = s/(phase+'-delivery-once')
            folder.mkdir(mode=0o700)
            (folder/'payload.txt').write_bytes(raw)
            (folder/'writer.status').write_bytes(b'0\n')
        self.original = set(h.iterdir())
        self.signals = d/'signals'
        self.busy = '/usr/bin/env'
        if ARM:
            self.assertEqual(b.sha(Path(ARM).read_bytes()), b.BUSYBOX_SHA)
            qemu = shutil.which('qemu-aarch64')
            self.assertTrue(qemu)
            busy = d/'busybox'
            busy.write_bytes(Path(ARM).read_bytes())
            busy.chmod(0o500)
            shim = d/'shim'
            shim.write_text('#!/bin/sh\nexec '+shlex.join([qemu, str(busy)])+' "$@"\n')
            shim.chmod(0o500)
            self.busy = str(shim)

    def invoke(self, phase, expected=2, base='3', replace='', **env):
        source = b.render(PINS)[phase+'_g04_capture_once.sh'].decode('ascii')
        rawcheck = sp.run([self.busy, 'sh', '-n'], input=source.encode(), capture_output=True,
                          timeout=20)
        self.assertEqual(rawcheck.returncode, 0, rawcheck.stderr)
        uid = str(os.getuid())
        source = source.replace('B=/p0/busybox', 'B="$1"; shift')
        source = source.replace('D=/run/p0/p1-stock-gpu-g04-01', 'D="$1"; shift')
        source = source.replace('/proc/', '$D/proc/').replace(b.RUNTIME, '$D/runtime')
        source = source.replace(b.LOADER_SHA, b.sha(b'test-loader')).replace(b.LOADER, '$D/loader')
        source = source.replace(' = 0:700 ', f' = {uid}:700 ').replace(' = 0:1 ', f' = {uid}:1 ')
        # Both the existence probe and the actual signal are stubbed in the
        # source before interpretation. No PID from the fixture is accessed.
        source = source.replace('kill -0 "$P"', ':').replace('kill -USR2 "$P"',
                           'printf "%s\\n" "$P" >>"$D/signals"; (exit "$SIGNAL_RC")')
        if replace:
            source = source.replace('# Check the signal disposition', replace+'\n# Check the signal disposition')
        self.assertNotIn('kill ', source)
        self.assertNotIn('/run/p0/', source)
        self.assertNotIn('"/proc/', source)
        args = [base, 'ROOT_OBSERVED_XORG_CLIENT'] if phase == 'request' else ['COMPLETED_G04_ONLY']
        result = sp.run([self.busy, 'sh', '-c', source, 'test', self.busy, str(self.d), *args],
                        capture_output=True, timeout=90, cwd=self.d,
                        env={'PATH': '/usr/bin:/bin', 'LC_ALL': 'C', 'SIGNAL_RC': '0', **env})
        self.assertEqual(result.returncode, expected, (result.stderr, result.stdout))
        return result.stdout

    def request_refusal(self, **kwargs):
        self.invoke('request', **kwargs)
        self.assertFalse(self.a.exists())
        self.assertFalse(self.signals.exists())

    def completed(self):
        self.a.mkdir(mode=0o700)
        (self.a/'signal-status.txt').write_bytes(b'0\n')
        (self.a/'preclient-producer.txt').write_bytes(b'3\n')
        (self.a/'request.txt').write_bytes(REQUEST)
        (self.a/'owner.before.cmdline').write_bytes(b'never publish')
        (self.s/'client.auth').write_bytes(b'never publish')
        (self.c/'frame.json').write_bytes(fixture()['meta_raw'])
        (self.c/'frame.ppm').write_bytes(PPM)
        (self.s/'runner.log').write_bytes(RUNNER)

    def export_refusal(self):
        self.invoke('export')
        self.assertEqual(set(self.h.iterdir()), self.original)
        self.assertFalse((self.s/'capture-export-once').exists())
        self.assertFalse(self.signals.exists())

    def test_request_success_and_never_repeat(self):
        result = self.invoke('request', 0)
        self.assertIn(b'G04_CAPTURE_SIGNAL_STATUS status=0', result)
        self.assertEqual((self.a/'request.txt').read_bytes(), REQUEST)
        self.assertEqual((self.a/'signal-status.txt').read_bytes(), b'0\n')
        self.assertEqual((self.a/'preclient-producer.txt').read_bytes(), b'3\n')
        self.invoke('request')
        self.assertEqual(self.signals.read_bytes(), b'27122\n')

    def test_failed_signal_keeps_reservation(self):
        self.invoke('request', 1, SIGNAL_RC='1')
        self.invoke('request')
        self.assertEqual((self.a/'signal-status.txt').read_bytes(), b'1\n')
        self.assertEqual(self.signals.read_bytes(), b'27122\n')

    def test_owner_changed_after_reservation(self):
        self.invoke('request', replace='printf x > "$D/proc/$P/cmdline"')
        self.assertTrue(self.a.exists())
        self.assertFalse(self.signals.exists())

    def test_wrong_owner_and_seals(self):
        for path in (self.d/'runtime', self.d/'loader', self.d/'proc/sys/kernel/random/boot_id',
                     self.s/'launcher.sh', self.s/'argv.nul', self.r/'cmdline', self.r/'stat',
                     self.s/'start.utc', self.s/'runner-pid', self.s/'runner-start.stat',
                     self.server/'stat', self.h/'httpd.conf', self.h/'server.pid',
                     self.s/'clients-delivery-once/writer.status', self.s/'xsetup-delivery-once/payload.txt'):
            data = path.read_bytes()
            with self.subTest(path=path):
                path.write_bytes(b'!'+data)
                self.request_refusal()
                path.write_bytes(data)
        (self.s/'raw-status.tmp').write_bytes(b'3\n')
        self.request_refusal()

    def test_missing_blocked_pending_signal(self):
        for old, new in (('0800', '0000'), ('SigCgt:', 'Other:'),
                         ('SigBlk:', 'SigBlk:\t0000000000000800\nSigBlk:'),
                         ('SigIgn:\t0000000000000000', 'SigIgn:\t0000000000000800'),
                         ('SigPnd:\t0000000000000000', 'SigPnd:\t0000000000000800'),
                         ('ShdPnd:\t0000000000000000', 'ShdPnd:\t0000000000000800')):
            (self.r/'status').write_text(STATUS.replace(old, new))
            self.request_refusal()

    def test_wrong_baseline_and_existing_capture(self):
        for value in ('0', '03', '2', '4', '999', '99999999999'):
            self.request_refusal(base=value)
        (self.c/'frame.ppm').symlink_to(self.d/'absent')
        self.request_refusal()

    def test_duplicate_or_wrong_presenter(self):
        path = self.s/'runner.log'
        data = path.read_bytes()
        for row in (b'native-presenter capture=requested after_frame=3',
                    b'native-presenter error stage=present',
                    b'stop=3', data.splitlines()[-1]):
            path.write_bytes(data+row+b'\n')
            self.request_refusal()
        path.write_bytes(data.replace(b'pid=27122', b'pid=30000'))
        self.request_refusal()

    def test_guest_order_client_echo_and_truncation(self):
        for bad in (SERIAL[:-1], SERIAL+b'G02_XORG_REFUSED\n', SERIAL+b'G03_CARD_RESUME\n',
                    SERIAL.replace(b'G04_XORG_SEALED', b'echo G04_XORG_SEALED'),
                    SERIAL.replace(b'/run/g04/xorg.sh: OK', b'/run/g04/xorg.sh: ERR', 1),
                    SERIAL.replace(b'G02_XORG_CLIENT_DISPATCHED', b'echo G02_XORG_CLIENT_DISPATCHED'),
                    SERIAL.replace(b'G02_STATUS_READY', b'echo G02_STATUS_READY'),
                    SERIAL.replace(b'display=:0', b'display=:65536'),
                    SERIAL.replace(b'vt=2', b'vt=1'),
                    SERIAL.replace(b'authenticated_xdpyinfo=0', b'authenticated_xdpyinfo=1')):
            (self.s/'serial.log').write_bytes(bad)
            self.request_refusal()

    def test_export_exactly_five(self):
        self.completed()
        result = self.invoke('export', 0)
        self.assertTrue(result.endswith(b'G04_EXPORT_LINKED_5\n'))
        files = {'frame.json': self.c/'frame.json', 'frame.ppm': self.c/'frame.ppm',
                 'capture-request.txt': self.a/'request.txt', 'capture-status.txt': self.a/'signal-status.txt',
                 'preclient-producer.txt': self.a/'preclient-producer.txt'}
        self.assertEqual({p.name for p in set(self.h.iterdir())-self.original}, set(files))
        for name, src in files.items():
            self.assertTrue(src.samefile(self.h/name))
            self.assertFalse((self.h/name).is_symlink())
            self.assertIn((b.sha(src.read_bytes())+'  '+str(self.h/name)+'\n').encode(), result)
        self.invoke('export')
        self.assertFalse(self.signals.exists())

    def test_export_changed_inputs(self):
        self.completed()
        for path in (self.s/'runner.log', self.s/'serial.log', self.h/'httpd.conf',
                     self.a/'request.txt', self.a/'signal-status.txt', self.a/'preclient-producer.txt',
                     self.c/'frame.json', self.c/'frame.ppm', self.d/'runtime', self.server/'stat'):
            original = path.read_bytes()
            with self.subTest(path=path):
                path.write_bytes(b'invalid\n')
                self.export_refusal()
                path.write_bytes(original)

    def test_export_no_link_sources_or_collisions(self):
        self.completed()
        f = self.c/'frame.json'
        f.rename(self.c/'copy')
        f.symlink_to(self.c/'copy')
        self.export_refusal()
        f.unlink()
        (self.c/'copy').rename(f)
        dest = self.h/'frame.ppm'
        dest.symlink_to(self.d/'absent')
        self.original.add(dest)
        self.export_refusal()
        self.assertTrue(dest.is_symlink())


if __name__ == '__main__':
    unittest.main()
