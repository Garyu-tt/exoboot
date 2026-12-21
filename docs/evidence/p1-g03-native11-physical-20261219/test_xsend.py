"""Isolated sender guard checks. No target, queue, FIFO or writer."""
import os
from pathlib import Path
import tempfile
import unittest
import subprocess as sp

from make_g03_phase import HERE, SENDER, sha
import make_xsend as m
from test_xresume import BB, LD, IMAGE

PREFIX = os.environ.get('G03_RESUME_PREFIX')
ELF = ('file=/usr/lib/xorg/Xorg bytes=2535552 sha256='
       'f90b527b655f1cd38311e42360e3131d6b034ddac14129427063a9f1c1c6a705')
HELP = 'G02_XORG_HELP_STATUS status=0 timeout_guest_seconds=60'


@unittest.skipUnless(PREFIX and IMAGE, 'private G03_RESUME_PREFIX and sealed guest files')
class Sender(unittest.TestCase):
    def setUp(self):
        self.prefix = Path(PREFIX).read_bytes()
        self.assertEqual(len(self.prefix), 57412)
        self.assertEqual(sha(self.prefix), m.RESUME_PREFIX)
        self.assertEqual(sha((HERE/'g03-send-once.sh').read_bytes()), SENDER)
        self.assertEqual(sha(BB.read_bytes()), '3ea1250fe9c1b8f11a9e5ca133d0c1b7820d0247566787d6c91ec02a8c19c21b')
        self.assertEqual(sha(LD.read_bytes()), 'cc3e02006173e4d7c11c5d37deded8749cfe7786f71a70a5c87fa6f509714647')
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.cwd = Path(temp.name)
        for name in ('readiness', 'card-probe', 'card-continue'):
            self.receipt(name)

    def receipt(self, name):
        folder = self.cwd / (name+'-delivery-once')
        folder.mkdir()
        (folder/'writer.status').write_bytes(b'0\n')

    def check(self, phase, lines, want, allowed=True):
        src = m.sender(phase, IMAGE).decode('ascii')
        body = src[src.index('[ "$phase" = card-'):src.index('"$B" mkdir -m 700 "$A"')]
        self.assertNotIn('input', body)
        self.assertNotIn('exec ', body)
        header = r'''
set -fu
S=.
F=$1
phase=$2
B=bb
bb(){ "$LOADER" "$BUSYBOX" "$@"; }
fail(){ echo "refused $1"; exit 2; }
sha(){ bb sha256sum "$1" | bb awk '{print $1}'; }
'''
        log = self.cwd / 'serial.log'
        log.write_bytes(self.prefix + ''.join(line+'\r\n' for line in lines).encode())
        proc = sp.run([LD, BB, 'sh', '-c', header + body + 'printf "%s\n%s\n" "$A" "$payload"',
                       'test', HERE, phase], cwd=self.cwd, env={'LOADER': str(LD), 'BUSYBOX': str(BB)},
                      stdin=sp.DEVNULL, capture_output=True, timeout=10)
        if allowed:
            self.assertEqual(proc.returncode, 0, (phase, proc.stdout, proc.stderr))
            slot = want if want in ('clients', 'xorg-start') else phase
            self.assertEqual(proc.stdout, ('./'+slot+'-delivery-once\n' +
                                           m.make_xresume.build(IMAGE)[want+'.txt']).encode())
        else:
            self.assertEqual(proc.returncode, 2, (phase, proc.stdout, proc.stderr))
            self.assertTrue(proc.stdout.startswith(b'refused '))

    def test_chain_after_private_resume(self):
        lines = [ELF, HELP, m.READY, 'G03_CARD_RC=0']
        for phase, name, result in m.STEPS:
            self.check(phase, lines, name)
            self.check(phase, lines[:-1], name, False)
            self.check(phase, lines + [lines[-1]], name, False)
            self.check(phase, lines + ['G02_XORG_REFUSED phase=start'], name, False)
            if result:
                self.receipt(name if name == 'xorg-start' else phase)
                lines.append(result)
            if name == 'xorg-start':
                lines.extend(['G02_STATUS_BEGIN', 'G02_STATUS_READY nonce=' + m.NONCE])

    def test_no_prior_attempt_or_failed_writer(self):
        lines = [ELF, HELP, m.READY, 'G03_CARD_RC=0']
        writer = self.cwd / 'card-continue-delivery-once/writer.status'
        writer.write_bytes(b'1\n')
        self.check('card-xprep', lines, 'xprep', False)
        writer.write_bytes(b'0\n')
        self.check('card-xprep', lines, 'xprep')
        self.receipt('xorg-start')
        self.check('card-xprep', lines, 'xprep', False)
