#!/usr/bin/env python3
"""Offline guest-shell tests. Use sealed Alpine BusyBox and musl from this initrd."""
import os
from pathlib import Path
import tempfile
import subprocess as sp
import unittest

import make_xresume as m

BB = Path(os.environ.get('G03_BUSYBOX', '../offline/busybox')).resolve()
LD = Path(os.environ.get('G03_MUSL', '../offline/ld-musl-x86_64.so.1')).resolve()
IMAGE = Path(os.environ['G03_CPIO']).read_bytes() if os.environ.get('G03_CPIO') else None

# Test-only path namespace. Synthesize Linux mode/owner fields on DrvFS.
# Never invoke Xorg, xauth, a client, a queue, or any device access.
WRAP = r'''
tool(){ "$L" "$BOX" "$@"; }
bb(){
 if [ "$1" = stat ]; then
   case "$3" in %u:%a) echo "$MODE";; %u:%a:%h) echo 0:400:1;; *) exit 98;; esac
 elif [ "$*" = "sha256sum" ]; then
   tool sha256sum
 elif [ "$1" = sha256sum ] && [ "$2" = -c ] && [ "$3" != - ]; then
   tool sed 's@  /@  ./@' "$3" | tool sha256sum -c -
 elif [ "$1" = sh ] && [ "$2" != -n ]; then
   echo "DRY:$3:$4"
 else
   tool "$@"
 fi
}
'''
GPU = r'''
set -u
B=bb
D=.
fail(){ echo "failed:$1";exit 2; }
bb(){
  case "$*" in
    "readlink -f /sys/class/drm/card0/device") echo "$PARENT";;
    "readlink -f /sys/bus/virtio/devices/virtio1") echo "$CHILD";;
    "readlink -f $PARENT/virtio1/driver") echo "$DRIVER";;
    "cat $PARENT/virtio1/device") echo "$ID";;
    "grep -Fxq "*) "$L" "$BOX" "$@";;
    *) exit 99;;
  esac
}
'''


@unittest.skipUnless(IMAGE, 'supply G03_CPIO, G03_BUSYBOX and G03_MUSL')
class Offline(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        m.require(m.digest(BB.read_bytes()) ==
                  '3ea1250fe9c1b8f11a9e5ca133d0c1b7820d0247566787d6c91ec02a8c19c21b', 'busybox')
        m.require(m.digest(LD.read_bytes()) ==
                  'cc3e02006173e4d7c11c5d37deded8749cfe7786f71a70a5c87fa6f509714647', 'musl')
        cls.files = m.build(IMAGE)
        cls.orig = m.original_files(IMAGE)

    def setUp(self):
        tmp = tempfile.TemporaryDirectory(dir=Path.cwd())
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name).resolve()
        self.d = self.root / m.D[1:]
        self.t = self.d / 'dispatch-01'
        self.o = self.root / m.O[1:]
        self.d.mkdir(parents=True)
        self.o.mkdir(parents=True)
        for name, data in self.orig.items():
            if name != m.O:
                (self.root / name[1:]).write_bytes(data.encode())
        (self.d/'result.txt').write_text(m.REFUSED)
        (self.d/'result.resume.txt').write_text(m.SUCCESS)

    def ash(self, cmd, noexec=False, **env):
        return sp.run([LD, BB, 'sh', '-nc' if noexec else '-c', cmd], cwd=self.root,
                      text=True, stdin=sp.DEVNULL, capture_output=True, timeout=5,
                      env={'PATH': '/usr/bin:/bin', 'L': str(LD), 'BOX': str(BB),
                           'MODE': '0:700', **env})

    def stage(self, name, ok=True, **env):
        raw = self.files[name+'.txt']
        # Bind just the three runtime assignments. The generated script, sed
        # program and both manifests are byte identical to the expected ones.
        cmd = raw.replace('B=/bin/busybox;', 'B=bb;').replace(
            ';T=$S;', ';T=$PWD$S;O=$PWD$O;D=$PWD$D;')
        r = self.ash(WRAP + cmd, **env)
        self.assertEqual(r.returncode == 0, ok, (name, r.returncode, r.stdout, r.stderr))
        if not ok:
            self.assertNotIn('DRY:', r.stdout)
            self.assertNotIn('G03_XORG_', r.stdout)
        return r.stdout

    def test_syntax_and_size(self):
        for name, data in self.files.items():
            if name.endswith('.txt'):
                self.assertLessEqual(len(data.encode()), 800)
                self.assertEqual(data.count('\n'), 1)
            if name.endswith(('.txt', '.sh')):
                r = self.ash(data, noexec=True)
                self.assertEqual(r.returncode, 0, (name, r.stderr))

    def test_newc_reject_mutation(self):
        with self.assertRaises(ValueError):
            m.build(b'X' + IMAGE[1:])

    def test_immutable_checks(self):
        diff = [i for i, (a, b) in enumerate(zip(
            self.orig[m.O+'/xorg.sh'].splitlines(),
            self.files['xorg.sh'].replace('N="\n"', 'N="LF"').splitlines(), strict=True), 1) if a != b]
        self.assertEqual(diff, [10, 11, 35, 37, 60, 61, 78, 79, 82, 135, 136, 144])

    def test_prepare_seal_and_dry_invoke(self):
        self.assertIn('G03_XORG_PREPARED\n', self.stage('xprep'))
        self.assertIn('G03_XORG_SEALED\n', self.stage('xseal'))
        self.assertEqual((self.t/'xorg.sh').read_text(), self.files['xorg.sh'])
        self.assertEqual((self.t/'SHA256SUMS').read_text(), self.files['SHA256SUMS'])
        self.assertIn('DRY:start:'+m.N, self.stage('xorg-start'))
        self.assertIn('DRY:clients:'+m.N, self.stage('clients'))
        self.stage('xprep', False)
        self.stage('xseal', False)
        for name, data in self.orig.items():
            if name != m.O:
                self.assertEqual((self.root / name[1:]).read_text(), data)

    def test_directory_mode_and_source(self):
        self.stage('xprep', False, MODE='0:755')
        self.assertFalse(self.t.exists())
        (self.o/'xorg.sh').write_text('tampered')
        self.stage('xprep', False)
        self.assertFalse((self.t/'SHA256SUMS').exists())

    def test_changed_script_never_seals(self):
        self.stage('xprep')
        (self.t/'t').chmod(0o600)
        (self.t/'t').write_text('tampered')
        self.stage('xseal', False)
        self.stage('xorg-start', False)

    def test_negative_invocation(self):
        self.stage('xprep')
        self.stage('xseal')
        for f in (self.d/'result.txt', self.d/'result.resume.txt', self.o/'SHA256SUMS',
                  self.o/'marker.sh', self.o/'xorg.sh', self.t/'xorg.sh', self.t/'SHA256SUMS'):
            old = f.read_bytes()
            # Replace only the isolated test fixture in this temporary tree.
            f.chmod(0o600)
            f.write_bytes(old+b'!')
            self.stage('xorg-start', False)
            self.stage('clients', False)
            f.write_bytes(old)

    def test_child_self_seal(self):
        self.stage('xprep')
        self.stage('xseal')
        script = self.files['xorg.sh']
        lines = script.splitlines()
        guard = ('set -u\nB=bb\nregular(){ [ -f "$1" ]; }\nfail(){ echo "$1";exit 2; }\n'
                 'SELF=$PWD' + m.T + '/xorg.sh\nSUMS=$PWD' + m.T + '/SHA256SUMS\n'
                 'set -- _server ' + m.N + ' "$SEAL"\n' +
                 '\n'.join([lines[24], lines[27], *lines[33:39]]))
        p = self.ash(WRAP + guard, SEAL=m.digest(script))
        self.assertEqual(p.returncode, 0, (p.stdout, p.stderr))
        p = self.ash(WRAP + guard, SEAL=m.ORIGINAL)
        self.assertEqual((p.returncode, p.stdout.strip()), (2, 'child_source_changed'))
        f = self.t / 'xorg.sh'
        f.chmod(0o600)
        f.write_bytes(f.read_bytes()+b'!')
        p = self.ash(WRAP + guard, SEAL=m.digest(script))
        self.assertEqual((p.returncode, p.stdout.strip()), (2, 'script_seal'))

    def test_gpu_topology(self):
        c = dict(card='/dev/dri/card0', PARENT=m.MMIO, CHILD=m.MMIO+'/virtio1',
                 DRIVER='/sys/bus/virtio/drivers/virtio_gpu', ID='0x0010')
        guard = '\n'.join(self.files['xorg.sh'].splitlines()[81:83])
        rec = self.root / 'devices.txt'
        rec.write_text('gpu='+c['CHILD']+'\n')
        p = self.ash(GPU + guard, **c)
        self.assertEqual(p.returncode, 0, p.stderr)
        for key in c:
            r = self.ash(GPU + guard, **{**c, key: c[key]+'2'})
            self.assertEqual(r.returncode, 2, key)
        rec.write_text('gpu='+c['CHILD']+'x\n')
        self.assertEqual(self.ash(GPU + guard, **c).returncode, 2)


if __name__ == '__main__':
    unittest.main()
