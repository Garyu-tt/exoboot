"""Only synthetic local inputs. No network, child process, device or command delivery."""
import contextlib
import io
import os
import json
import sys
import tempfile
from unittest.mock import patch
from pathlib import Path
import unittest

import verify_g06_xorg as v

BEGIN = b'G02_STATUS_BEGIN\r\n'
END = b'G02_STATUS_END\r\n'
POS = BEGIN + b'0\r\n' + v.READY + b'\r\n' + END
PROMPT = v.boot.PROMPT + v.QUERY
# An offline echo fixture, never evaluated by a shell.
ECHO = (b'Q=' + v.capture.X11.encode() + b'; echo G02_STATUS_BEGIN; /bin/busybox cat '
        b'"$Q/display.txt" "$Q/Xorg.exit" 2>/dev/null; /bin/busybox tail -n 30 "$Q/Xorg.log" '
        b'"$Q/Xorg.stderr" 2>/dev/null; if [ -s "$Q/display.txt" ] && [ ! -e "$Q/Xorg.exit" ] '
        b'&& [ -r "/proc/$(/bin/busybox cat "$Q/Xorg.pid")/stat" ]; then '
        b"printf 'G02_STATUS_%s nonce=%s\\n' READY " + v.capture.NONCE.encode() +
        b'; fi; echo G02_STATUS_END\r\n')


class Status(unittest.TestCase):
    def test_numeric_alone_is_insufficient(self):
        for body in (b'', b'1\r\n', b'0\r\n', b'0\r\n1\r\n', b'X.Org X Server\r\n'):
            self.assertFalse(v.response(BEGIN + body + END))
        self.assertTrue(v.response(POS))

    def test_incomplete_or_conflicting(self):
        cases = [POS[:-1], POS[1:], POS+POS, POS.replace(b'0\r\n', b''),
                 POS.replace(v.READY, v.READY+b'1'), POS.replace(b'0\r\n', b'65536\r\n'),
                 POS.replace(b'0\r\n', b'0\r\n1\r\n'), POS.replace(END, BEGIN+END),
                 POS.replace(END, v.READY+b'\r\n'+END), POS.replace(END, b'G03_X\r\n'+END),
                 POS.replace(b'0\r\n', b'0\r\nG02_XORG_EXIT\r\n'),
                 POS.replace(b'0\r\n', b'0\r\nG02_XORG_REFUSED\r\n')]
        for i, data in enumerate(cases):
            with self.subTest(case=i), self.assertRaises(ValueError):
                v.response(data)

    def test_echo_wrap_and_malformed_response(self):
        for i in (1, 23, 80, 234):
            self.assertEqual(v.echo(ECHO[:i]+b'\r\r\n'+ECHO[i:]+POS, 'status'), POS)
        with self.assertRaises(ValueError):
            v.echo(ECHO[1:]+POS, 'status')
        with self.assertRaises(ValueError):
            v.response(v.echo(ECHO+POS.replace(b'0\r\n', b'0\r\r\n'), 'status'))


b, r, c = v.boot, v.ready, v.capture
TEMPLATE = Path(__file__).with_name('proof.template.json')
MOUNT = ('[  123.000012] EXT4-fs (vda): mounted filesystem '
         '8f40a6a7-43c6-40df-8fe1-000000000002 ro without journal. Quota mode: none.')


def lines(rows):
    return ''.join(x+'\r\n' for x in rows).encode()


def first():
    rows = ['Linux version 6.8.0-151-generic test', 'P1GPU-BEGIN:'+c.FIXTURE]
    for stage in ('release', 'uname', 'module-hashes', 'dma-buf-insmod', 'gpu-insmod'):
        rows.extend(f'P1GPU-PROBE:{c.FIXTURE} stage={stage} {phase}' for phase in ('begin', 'exit=0'))
    rows.extend(['P1GPU-DEVICE:'+c.FIXTURE+' path='+c.DEVICE_ROWS[0][4:]+
                 ' driver=../../bus/virtio/drivers/virtio_gpu features=101', b.DRIVER, 'renderD128'])
    key = 'P1GPU-SYSFS:/sys/class/drm/'
    rows.extend([key+'card0-Virtual-1/device/uevent', key+'card0/device/uevent',
                 key+'card0-Virtual-1/status', 'connected', key+'card0-Virtual-1/modes', '1280x720',
                 'P1GPU-DMESG-BEGIN:'+c.FIXTURE, 'P1GPU-DMESG-END:'+c.FIXTURE,
                 'P1GPU-DRIVER-PASS:'+c.FIXTURE,
                 'P1GPU-SCOPE:driver-load-only guest-rendering-and-presentation-unqualified',
                 'P1GPU-END:'+c.FIXTURE])
    return lines(rows)+PROMPT


def stream(name, data):
    return lines([f'G02_XORG_HELP_STREAM stream={name} bytes={len(data)}',
                  b.digest(data)+'  '+c.GUEST_ROOT+'/Xorg-help.'+name,
                  data.decode(), 'G02_XORG_HELP_STREAM_END stream='+name])


def stat(n):
    return (f'runtime-stats final=0 mode=native elapsed-ns={n*99} clock-valid=1 retired={n*1234} '
            f'calls={n} results={n} counter-overflow=0 accounting-fault=0\n').encode()


class Chain(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.config = self.root/'test.json'
        self.cfg = json.loads(TEMPLATE.read_bytes())
        self.cfg.update(supervisor_pid=500001, observer_identity_sha256=b.digest(b'unit identity'),
                        binding=dict(runner_pid=500002, runner_starttime=1800000001,
                                     server_pid=500003, server_starttime=1800000002, http_port=26414,
                                     start_utc='2100-01-01T00:00:00Z',
                                     host_boot_id='6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6',
                                     argv_nul_sha256=b.binding.ARGV,
                                     native14_sha256=b.digest(b'unit build'),
                                     launcher_sha256=b.digest(b'unit launcher')))
        self.save()
        self.runner = ''.join(x.format(pid=500002)+'\n' for x in b.PROFILE).encode() + stat(1)
        cmd = {}
        for role, name in [('readiness', 'readiness'), ('setup', 'xsetup'), ('start', 'xorg-start')]:
            if 'G06_PAYLOAD_DIR' in os.environ:
                data = (Path(os.environ['G06_PAYLOAD_DIR'])/(name+'.txt')).read_bytes()
                self.assertEqual((len(data), b.digest(data)), v.ECHOES[role])
            else:
                data = ('fixture only '+name+'\n').encode()
                self.patch(patch.dict(v.ECHOES, {role: (len(data), b.digest(data))}))
            cmd[role] = data[:7]+b'\r\r\n'+data[7:-1]+b'\r\n'
        stderr = b'u'*6666
        self.patch(patch.object(c, 'HELP_STDERR', b.digest(stderr)))
        self.prompt = first()
        self.started = self.prompt + cmd['readiness'] + lines([
            *r.FIXTURE, r.BEGIN, *c.DEVICE_ROWS, 'output=card0-Virtual-1', 'connected', '1280x720', MOUNT])
        self.ready = (self.started+lines(c.ELF_ROWS)+stream('stdout', b'')+stream('stderr', stderr)+
                      lines(r.STREAMS[-2:])+PROMPT)
        self.manifests = (self.ready+cmd['setup']+b'G06_XORG_SEALED\r\n'+PROMPT+
                          cmd['start']+lines(c.SEAL_ROWS))
        self.dispatch = self.manifests+v.DISPATCH+b'\r\n'+PROMPT
        self.pending = self.dispatch+ECHO+BEGIN+b'0\r\n'+END+PROMPT
        self.ok = self.pending+ECHO+POS+PROMPT
        self.sizes = dict(prompt=len(self.prompt), readiness=len(self.ready))

    def patch(self, obj):
        obj.start()
        self.addCleanup(obj.stop)

    def save(self):
        self.config.write_text(json.dumps(self.cfg))

    def fixture(self, n, serial, runner=None, memory=b'unit\ttest\n', **changes):
        path = self.root/f'proof-21000101T0000{n:02}.000000Z'
        path.mkdir()
        p = self.cfg['binding']
        endpoints = {'host-boot-id': p['host_boot_id'], 'start.utc': p['start_utc'],
                     'runner-pid': str(p['runner_pid']),
                     'runner-start.stat': '500002 (a) b) R 500001 '+'0 '*17+'1800000001'}
        for suffix in ('.before', '.after'):
            for name, value in endpoints.items():
                (path/(name+suffix)).write_bytes((value+'\n').encode())
        rec = {}
        for name, data in [('serial.log', serial), ('runner.log', runner or self.runner),
                           ('memory-samples.tsv', memory)]:
            (path/name).write_bytes(data)
            rec[name] = dict(size=len(data), sha256=b.digest(data))
        info = dict(identity={k:p[k] for k in b.binding.IDENTITY}, base_url=b.BASE,
                    observed_utc=f'2100-01-01T00:00:{n:02}.000000+00:00', files=rec,
                    finished_utc=f'2100-01-01T00:00:{n:02}.100000+00:00',
                    identity_sha256=self.cfg['observer_identity_sha256'], snapshot_atomic=False,
                    expected_boot_header=True, physical_frame_claimed=False,
                    process_liveness_claimed=False, terminal_checkpoint=False,
                    terminal_records=dict(raw_status=None, end_utc=None, both_observed=False))
        info.update(changes)
        (path/'snapshot.json').write_text(json.dumps(info))
        return path

    def anchor(self, n, key, verify, *args):
        path = self.fixture(n, getattr(self, key if key != 'readiness' else 'ready'))
        report = verify(path, self.config, *args)
        self.assertEqual(report['anchor']['stage'], key)
        self.cfg['anchors'][key] = report['anchor']
        self.save()
        return path

    def test_setup_before_start(self):
        import verify_g06_setup as setup
        self.anchor(1, 'prompt', b.verify, True)
        self.anchor(2, 'readiness', r.verify)
        seal = b'G06_XORG_SEALED\r\n'
        data = self.manifests[:self.manifests.index(seal) + len(seal)] + b.PROMPT
        for n, tail in enumerate((b'', v.QUERY), 3):
            report = setup.verify(self.fixture(n, data + tail), self.config)
            self.assertTrue(report['setup_sealed'])
            self.assertEqual(report['earlier_checkpoints'], ['prompt', 'readiness'])
            self.assertFalse(report['supervisor_dispatched'] or report['ready_marker'])
            self.assertEqual(report['manifest_entries'], 0)
        for n, bad in enumerate((self.ready, data[:-1], data.replace(seal, b''),
                                 data.replace(seal, seal*2), data.replace(seal, b'G05_XORG_SEALED\r\n'),
                                 data + v.QUERY*2, self.manifests, self.dispatch,
                                 self.ready + b'X' + data[len(self.ready)+1:]), 5):
            with self.subTest(n=n), self.assertRaises(ValueError):
                setup.verify(self.fixture(n, bad), self.config)

    def test_installed_layout_and_binding(self):
        self.assertEqual(b.binding.ARGV, b.ARGV)
        self.assertEqual(b.binding.RUNTIME, '/run/p0/p1-native14-physical-01/linux_direct16')
        self.assertEqual(b.binding.SAMPLE, '/run/p0/p1-stock-gpu-g06-01/sample-g06')
        self.assertEqual(c.NONCE, b.binding.NONCE)
        self.assertEqual(c.NONCE, '6c57cf7f59064cb4abebe2a13b736726')
        self.assertEqual(v.ECHOES['status'],
                         (420, 'c60335a66be7f1766d654d81f137f0a67f5382f6f559676a2d64d4f1d2740ecd'))
        self.assertNotIn(c.NONCE.encode(), b.STALE)
        self.assertIn('/run/g06/xorg.sh: OK', c.SEAL_ROWS)
        self.assertEqual(b.PROFILE[2], f'hosted-layout=installed1280 installer-capable=0 ram-mib=1280 '
                         f'mapped={1280 << 20} e820-ram={(1280 << 20)-0x60000} kernel=15128968 '
                         f'initrd=9015808 initrd-at={(((1280+4) << 20)-9015808) & ~4095:08x}')

    def test_complete_replay(self):
        self.anchor(1, 'prompt', b.verify, True)
        self.anchor(2, 'started', r.verify, True)
        self.anchor(3, 'readiness', r.verify)
        self.anchor(4, 'manifests', v.verify, 'manifests')
        for n, (phase, serial) in enumerate([('dispatch', self.dispatch), ('pending', self.pending),
                                             ('ready', self.ok)], 5):
            out = v.verify(self.fixture(n, serial, self.runner+stat(2)), self.config, phase)
            self.assertEqual(out['earlier_checkpoints'], list(b.STAGES))
            self.assertEqual(out['completed_polls'], n-5)
            self.assertEqual(out['hosted_layout'], 'installed1280')
            self.assertEqual(out['ram_mib'], 1280)
            self.assertIs(out['installer_capable'], False)
            self.assertEqual(out['ready_marker'], phase == 'ready')
            for k in ('guest_3d_confirmed', 'frame_claimed', 'authenticated_client_verified',
                      'live_owner_checked', 'snapshot_atomic'):
                self.assertIs(out[k], False)
            self.assertNotIn(c.NONCE, json.dumps(out))

    def test_short_phases_are_optional(self):
        self.anchor(1, 'prompt', b.verify, True)
        self.anchor(2, 'readiness', r.verify)
        path = self.fixture(3, self.ok)
        self.assertEqual(v.verify(path, self.config, 'ready')['earlier_checkpoints'],
                         ['prompt', 'readiness'])
        for key in ('prompt', 'readiness'):
            with patch.dict(self.cfg['anchors'], {key: None}):
                self.save()
                with self.assertRaises(ValueError):
                    v.verify(path, self.config, 'ready')

    def test_template_and_config(self):
        with self.assertRaises(ValueError):
            b.configuration(TEMPLATE)
        for key, value in [('supervisor_pid', True), ('observer_identity_sha256', b.OLD_ID),
                           ('supervisor_pid', 500002), ('extra', 1)]:
            with patch.dict(self.cfg, {key:value}), self.assertRaises(ValueError):
                self.save()
                b.configuration(self.config)
        for key, value in [('runner_pid', 6359), ('runner_starttime', 18172235),
                           ('http_port', 26412), ('http_port', 26413), ('argv_nul_sha256', b.digest(b'other')),
                           ('start_utc', '2026-12-20T03:45:22Z'),
                           ('start_utc', '2026-12-20T04:25:22Z')]:
            with patch.dict(self.cfg['binding'], {key:value}), self.assertRaises(ValueError):
                self.save()
                b.configuration(self.config)
        self.config.write_text('{"schema":"unit",'+json.dumps(self.cfg)[1:])
        with self.assertRaises(ValueError):
            b.configuration(self.config)

    def test_identity_terminal_and_bounded_inputs(self):
        for i, change in enumerate([dict(identity_sha256=b.OLD_ID), dict(expected_boot_header=1),
                dict(base_url='http://172.31.0.2:26413'), dict(process_liveness_claimed=0),
                dict(terminal_records=dict(raw_status=3,end_utc=None,both_observed=False)),
                dict(terminal_checkpoint=True), dict(snapshot_atomic=True),
                dict(finished_utc='2100-01-01T00:00:00Z')], 1):
            with self.subTest(i=i), self.assertRaises(ValueError):
                b.verify(self.fixture(i, self.prompt, **change), self.config, True)
        for i, (name, data) in enumerate([('serial.log',self.prompt+b'x'),
                    ('runner-start.stat.after', b'bad'), ('runner-pid.before', b'500006\n'),
                    ('raw-status',b'3\n'), ('memory-samples.tsv', b'a'*131073)], 10):
            path = self.fixture(i, self.prompt)
            (path/name).write_bytes(data)
            with self.assertRaises(ValueError):
                b.verify(path, self.config)

    def test_anchor_chain(self):
        earlier = self.anchor(4, 'prompt', b.verify, True)
        for i, changes in [(1, {}), (5, dict(memory=b'other\n')),
                           (6, dict(runner=self.runner.replace(b'1234',b'1235')))]:
            with self.assertRaises(ValueError):
                r.verify(self.fixture(i, self.ready, **changes), self.config)
        with patch.dict(self.cfg['binding'], {'launcher_sha256':b.digest(b'another')}):
            self.save()
            with self.assertRaises(ValueError):
                b.configuration(self.config)
        self.save()
        with (earlier/'snapshot.json').open('ab') as out:
            out.write(b' ')
        with self.assertRaises(ValueError):
            r.verify(self.fixture(7, self.ready), self.config)

    def test_bad_profile_and_accounting(self):
        for old, new in [(b'ram-mib=1280', b'ram-mib=1536'), (b'mode=ro',b'mode=rw'),
                         (b'installer-capable=0', b'installer-capable=1'),
                         (b'initrd-at=4fb66000', b'initrd-at=4df01000'),
                         (b'e820-ram=1341784064', b'e820-ram=1342177280'),
                         (b'mapped=1342177280', b'mapped=1610612736'),
                         (b'pid=500002', b'pid=6359'), (b'calls=1 ',b'calls=2 '),
                         (b'final=0', b'final=1'), (b'1234 ', b'12000000001 '),
                         (b'results=1 ', b'results=1 results=1 ')]:
            with self.subTest(old=old), self.assertRaises(ValueError):
                b.progress(self.runner.replace(old,new), 500002)
        for extra in [stat(1), b'profile=16 ram-mib=1280\n', b'stop=3',
                      b'guest-code-fingerprint ', b'runtime-stats final=1']:
            with self.assertRaises(ValueError):
                b.progress(self.runner+extra, 500002)

    def test_prompt_and_readiness_corruption(self):
        coloured = self.prompt.replace(b'renderD128', b'\x1b[1;35mrenderD128\x1b[m')
        self.assertEqual(b.first_prompt(coloured)['node'], 'renderD128')
        for old, new in [(b'features=101', b'features=011'), (b'renderD128', b''), (b'connected',b'off'),
                         (b'renderD128', b'renderD1280'),
                         (b'P1GPU-END:', b'P1GPU-FAILED:'), (b'ro=1', b'ro=0'),
                         (b' ro without',b' rw without'), (b'0002 ro', b'0003 ro'),
                         (b'file=',b'tool='), (b'uuu',b'xxx'), (b'status=0',b'status=1'),
                         (b'G02_GUEST_READINESS_COMPLETE', b'G06_GUEST_READINESS_COMPLETE'),
                         (c.NONCE.encode(), b.STALE[0])]:
            with self.subTest(old=old), self.assertRaises(ValueError):
                r.completed(self.ready.replace(old,new), self.sizes)
        with self.assertRaises(ValueError):
            r.pre_help(self.ready, len(self.prompt))
        with self.assertRaises(ValueError):
            r.completed(self.ready, {'prompt':len(self.prompt), 'started':len(self.ready)})
        for i, stale in enumerate((b'G03_XORG_SEALED', b'G04_XORG_SEALED', b'G06_XORG_REFUSED',
                      b'G05_XORG_SEALED', b'/run/g05/readiness.sh: OK', *b.STALE,
                      b'/run/g04/readiness.sh: OK'), 10):
            with self.assertRaises(ValueError):
                b.verify(self.fixture(i, self.ready+stale), self.config)

    def test_status_and_manifest_corruption(self):
        for data in [self.ok.replace(b'G06_XORG_SEALED', b'G04_XORG_SEALED'),
                     self.ok.replace(b'/run/g06/readiness.sh: OK',b'/run/g04/readiness.sh: OK'),
                     self.ok.replace(lines(c.SEAL_ROWS),lines(c.SEAL_ROWS[1:])),
                     self.ok.replace(v.DISPATCH, b'echo '+v.DISPATCH), self.ok[:-1],
                     self.ok+ECHO+POS+PROMPT, self.pending, self.ok.replace(ECHO,b''),
                     self.ok.replace(POS,POS+POS), self.ok.replace(POS,POS.replace(
                         b'0\r\n', b'0\r\nG06_XORG_EXIT\r\n'))]:
            with self.assertRaises(ValueError):
                v.transcript(data, 'ready', self.sizes)
        with self.assertRaises(ValueError):
            v.transcript(self.dispatch, 'manifests', self.sizes)

    def test_cli_suppresses_private_data(self):
        path = self.fixture(1,self.prompt)
        (path/'snapshot.json').write_text('{"private-test":1,"private-test":2}')
        with patch.object(sys, 'argv',['test','--config',str(self.config),str(path)]), \
                contextlib.redirect_stdout(io.StringIO()) as output:
            self.assertEqual(b.cli('test', b.verify, '--first-prompt', action='store_true'),2)
        self.assertEqual(json.loads(output.getvalue()), {'verified':False})


if __name__ == '__main__':
    unittest.main()
