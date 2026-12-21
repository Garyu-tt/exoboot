"""Offline phase transitions and exact payloads, with no host or guest writer."""
import os
from pathlib import Path
import subprocess as sp
import unittest

import make_g04 as m
import make_g04_sender as s

BB = os.environ['G04_BUSYBOX']
LD = os.environ['G04_MUSL']
CPIO = Path(os.environ['G04_CPIO']).read_bytes()
N, D = m.N, m.D
INPUT = ['P1GPU-DRIVER-PASS:fefe3f0326dd25d039414c1ab922d3ee',
         'P1GPU-END:fefe3f0326dd25d039414c1ab922d3ee',
         f'G02_GUEST_READINESS_BEGIN nonce={N} records={D}',
         'G02_XORG_HELP_STREAM stream=stdout bytes=0',
         m.digest(b'') + '  ' + D + '/Xorg-help.stdout',
         'G02_XORG_HELP_STREAM_END stream=stdout',
         'G02_XORG_HELP_STREAM stream=stderr bytes=6666',
         '0efe03b4ce1d1a9c30cee92d07b8c86426b88d3fcb52abeb7ad75423f8a8997b  ' + D + '/Xorg-help.stderr',
         'G02_XORG_HELP_STREAM_END stream=stderr',
         'G02_XORG_HELP_STATUS status=0 timeout_guest_seconds=60',
         f'G02_GUEST_READINESS_COMPLETE nonce={N} records={D} server_started=false frame_claimed=false original_root_writable=false',
         'G04_XORG_SEALED',
         f'G02_XORG_START_DISPATCHED nonce={N} records={D}/root/run/g02-x11-01 ready=false frame_claimed=false',
         'G02_STATUS_BEGIN', f'G02_STATUS_READY nonce={N}', 'G02_STATUS_END']
ARGS = [123, 122, 20000000, '2026-12-20T01:00:00Z', m.digest('runtime'), m.digest('launcher'), s.ARGV]


class Sender(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.script = s.render(CPIO, *ARGS).decode('ascii')

    def allowed(self, phase, lines):
        p = sp.run([LD, BB, 'awk', '-v', 'phase='+phase, '-v', 'nonce='+N,
                    '-f', str(s.HERE/'g04_phase.awk')], input='\r\n'.join(lines)+'\r\n',
                   capture_output=True, text=True, timeout=4)
        self.assertEqual(p.stderr, '')
        self.assertIn(p.returncode, (0, 1))
        return p.returncode == 0

    def test_only_next_phase(self):
        phases = {2:'readiness', 11:'xsetup', 12:'xorg-start', 13:'status', 16:'clients'}
        for i, current in phases.items():
            for requested in phases.values():
                self.assertEqual(self.allowed(requested, INPUT[:i]), requested == current)

    def test_status(self):
        warmup = INPUT[:14] + ['X.Org X Server 1.21.1.11', INPUT[-1]]
        self.assertTrue(self.allowed('status', warmup))
        self.assertFalse(self.allowed('clients', warmup))
        self.assertTrue(self.allowed('clients', warmup + INPUT[-3:]))
        self.assertFalse(self.allowed('clients', INPUT + ['G02_XORG_EXIT nonce='+N]))
        self.assertFalse(self.allowed('clients', INPUT + ['G02_STATUS_BEGIN']))
        self.assertFalse(self.allowed('clients', INPUT + INPUT[-3:]))

    def test_strict_readiness(self):
        self.assertFalse(self.allowed('xsetup', INPUT[:7] + ['unexpected'] + INPUT[7:11]))
        self.assertFalse(self.allowed('xsetup', INPUT[:3] + ['G02_GUEST_READINESS_REFUSED reason=card_device'] + INPUT[3:11]))
        self.assertFalse(self.allowed('clients', [x.replace(N, '0'*32) for x in INPUT]))
        self.assertFalse(self.allowed('clients', INPUT[:-2] + [INPUT[-1], INPUT[-2]]))
        self.assertFalse(self.allowed('xorg-start', INPUT[:11] + ['echo G04_XORG_SEALED']))

    def test_echo_or_lost_marker(self):
        for i in range(len(INPUT)):
            broken = INPUT.copy()
            broken[i] = 'skrillex-stock-gpu# echo ' + broken[i]
            self.assertFalse(self.allowed('clients', broken), i)

    def test_ambiguity(self):
        for i in (0, 2, 4, 7, 9, 10, 11, 12, 14):
            broken = INPUT.copy()
            broken.insert(i, INPUT[i])
            self.assertFalse(self.allowed('clients', broken))
            broken[i] += 'x'
            self.assertFalse(self.allowed('clients', broken))
        self.assertFalse(self.allowed('clients', INPUT[:3]+['G02_GUEST_READINESS_REFUSED reason=card_device']+INPUT[3:]))

    def test_rendered_payloads(self):
        sp.run([LD, BB, 'sh', '-n'], text=True, input=self.script, check=True)
        for word in ('sample-g03', s.RUNTIME, s.LAUNCHER, 'P=24731', 'START=16894479', 'native11-physical'):
            self.assertNotIn(word, self.script)
        section = self.script.split('case "$phase" in\n',1)[1].split('esac\nA=$S',1)[0]
        harness = 'phase=$1;NONCE=$2; fail(){ exit 2; };case "$phase" in\n'+section+'esac\nprintf "%s\\n" "$payload"'
        files = m.build(CPIO)
        from g04_binding import PAYLOADS
        self.assertEqual({k:m.digest(files[k+'.txt']) for k in PAYLOADS}, PAYLOADS)
        for action in ('readiness','xsetup','xorg-start','status','clients'):
            p = sp.run([LD, BB, 'sh', '-c', harness, 'test', action, N],
                       check=True, text=True, capture_output=True)
            self.assertLessEqual(len(p.stdout.encode('ascii')),800)
            self.assertEqual(p.stdout.count('\n'),1)
            if action != 'status':
                self.assertEqual(p.stdout,files[action+'.txt'])
            else:
                self.assertIn("printf 'G02_STATUS_%s nonce=%s\\n' READY "+N, p.stdout)
                from verify_g04_xorg import ECHOES
                self.assertEqual((len(p.stdout), m.digest(p.stdout)), ECHOES['status'])
            sp.run([LD, BB, 'sh', '-n'], text=True, input=p.stdout, check=True)

    def test_bad_owner(self):
        for i, value in enumerate([0, ARGS[0], 16894479, '2026-12-20T00:35:12Z', s.RUNTIME, s.LAUNCHER, 'x']):
            bad = ARGS.copy()
            bad[i] = value
            with self.assertRaises(ValueError):
                s.render(CPIO, *bad)


if __name__ == '__main__':
    unittest.main()
