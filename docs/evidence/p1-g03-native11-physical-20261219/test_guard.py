#!/usr/bin/env python3
"""Offline compatibility test for the G03 applet and graphical owner checks."""
from pathlib import Path
import hashlib
import os
import subprocess as sp
import tempfile
import unittest

HERE = Path(__file__).resolve().parent
OFF = HERE.parent / 'offline'
BB = Path(os.environ.get('G03_BUSYBOX', OFF / 'busybox')).resolve()
LD = Path(os.environ.get('G03_MUSL', OFF / 'ld-musl-x86_64.so.1')).resolve()
ORG = Path(os.environ.get('G03_ORIGINAL_XORG', OFF / 'xorg.sh')).resolve()
SED = (HERE / 'guard.sed').read_bytes().decode('ascii').removesuffix('\n')
ENV = {'PATH': '/usr/bin:/bin', 'LC_ALL': 'C', 'LD_PATH': str(LD), 'BB_PATH': str(BB)}
SETUP = r'''
set -uC
B=bb
fail(){ echo "REFUSED:$1";exit 2; }
bb(){
 if [ "$1" = --list ]; then
   printf '%s\n' list >>"$CALLS"
   if [ "$FIXTURE" = yes ]; then printf '%s' "$APPLETS";return "$RC";fi
 fi
 "$LD_PATH" "$BB_PATH" "$@"
}
'''
REQUIRED = 'awk cat chroot cmp df env grep mkdir od readlink setsid sha256sum stat timeout tr'.split()


def digest(b):
    return hashlib.sha256(b).hexdigest()


def bb(*args, raw=b'', **env):
    return sp.run([LD, BB, *args], input=raw, capture_output=True, timeout=20,
                  env={**ENV, **env}, cwd=HERE)


def sections(script):
    a = script.index('N="\n"') if 'N="\n"' in script else script.index('for applet in ')
    b = script.index('case "$action" in\nstart)\n', a)
    c = script.index('    for process in /proc/[0-9]*; do\n', b)
    d = script.index('    "$B" mkdir "$Q"', c)
    # Isolate recorded guards from VT checks, mounts and all graphical actions.
    return script[a:b], script[c:d].replace('/proc/[0-9]*', '"$@"')


@unittest.skipUnless(os.environ.get('G03_ORIGINAL_XORG'), 'supply G03_ORIGINAL_XORG and original BusyBox and musl')
class Fast(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        for f, pin in [(ORG, 'a629e30b43e5956a70063c0ea9f8b7c9ae8ddbf281f1ec9aad47b6703f2c7916'),
                       (LD, 'cc3e02006173e4d7c11c5d37deded8749cfe7786f71a70a5c87fa6f509714647'),
                       (BB, '3ea1250fe9c1b8f11a9e5ca133d0c1b7820d0247566787d6c91ec02a8c19c21b')]:
            if digest(f.read_bytes()) != pin:
                raise ValueError(f.name + ' pin')
        cls.old = ORG.read_bytes().decode('ascii')
        patched = bb('sed', SED, raw=cls.old.encode())
        patched.check_returncode()
        cls.new = patched.stdout.decode('ascii')
        cls.before, cls.scan_before = sections(cls.old)
        cls.after, cls.scan_after = sections(cls.new)

    def setUp(self):
        tmp = tempfile.TemporaryDirectory(dir=HERE)
        self.addCleanup(tmp.cleanup)
        self.d = Path(tmp.name)
        self.calls = self.d / 'calls'

    def shell(self, body, *args, applets=None, rc=0):
        return bb('sh', '-c', SETUP+body, 'guard', *args, CALLS=str(self.calls),
                  APPLETS=applets or '', FIXTURE='no' if applets is None else 'yes', RC=str(rc))

    def test_exact_diff_scope_and_syntax(self):
        self.assertLess(len(SED), 200)
        self.assertTrue(SED.isprintable())
        a, b = self.old.splitlines(), self.new.splitlines()
        self.assertEqual(len(a)+1, len(b))
        self.assertEqual(a[:134], b[:134])
        self.assertEqual(a[136:143], b[137:144])
        self.assertEqual(a[144:], b[145:])
        self.assertIn('for applet in ' + ' '.join(REQUIRED) + '; do', self.after)
        self.assertEqual(self.new.count('--list'), 1)
        self.assertNotIn(' grep -Fx "$applet"', self.after)
        self.assertNotIn('"$B" cat', self.scan_after)
        bb('sh', '-n', raw=self.new.encode()).check_returncode()

    def test_real_list(self):
        for guard, n in [(self.before, 15), (self.after, 1)]:
            if self.calls.exists():
                self.calls.write_bytes(b'')
            r = self.shell(guard + 'echo ADMITTED')
            self.assertEqual((r.returncode, r.stdout, r.stderr), (0, b'ADMITTED\n', b''))
            self.assertEqual(self.calls.read_text().splitlines(), ['list']*n)

    def test_each_missing_applet_and_partial_matches(self):
        for name in REQUIRED:
            names = [x for x in REQUIRED if x != name]
            names.extend(['x'+name, name+'x', ' '+name, name+' ', 'a '+name+' b'])
            with self.subTest(name=name):
                want = ('REFUSED:missing_applet_'+name+'\n').encode()
                for guard in (self.before, self.after):
                    r = self.shell(guard, applets='\n'.join(names)+'\n')
                    self.assertEqual((r.returncode, r.stdout), (2, want))

    def test_boundaries_and_errors(self):
        for names in (REQUIRED, REQUIRED[::-1]):
            for ending in ('', '\n'):
                r = self.shell(self.after+'echo OK', applets='\n'.join(names)+ending)
                self.assertEqual((r.returncode, r.stdout), (0, b'OK\n'))
        for data, rc in [('', 0), ('\n'.join(REQUIRED), 1)]:
            r = self.shell(self.after, applets=data, rc=rc)
            self.assertEqual((r.returncode, r.stdout), (2, b'REFUSED:missing_applet_awk\n'))

    def test_graphical_processes_and_exact_names(self):
        blocked = ['X', 'Xorg', 'Xwayland', 'sddm', 'kwin_wayland', 'kwin_wayland_wr',
                   'kwin_x11', 'plasmashell', 'xinit', 'startplasma', 'startplasma-x11',
                   'startplasma\nabc', 'Xorg\n\n']
        allowed = ['Xorg-helper', 'xorg', 'kwin_wayland_w', 'X ', ' X', '\tX', 'Xorg\r',
                   'Xorg\nsuffix', 'X\ninit', 'sddm-helper', 'X\\org', 'X\\', '\nX', '']
        for comm in blocked + allowed:
            with self.subTest(comm=comm):
                (self.d/'comm').write_bytes(comm.encode()+b'\n')
                runs = []
                for scan in (self.scan_before, 'N="\n"\n'+self.scan_after):
                    r = self.shell(scan+'echo PASSED', self.d)
                    runs.append((r.returncode, r.stdout, r.stderr))
                self.assertEqual(runs[0], runs[1])
                self.assertEqual(runs[1], (2, b'REFUSED:graphical_process_exists\n', b'')
                                 if comm in blocked else (0, b'PASSED\n', b''))

    def test_skip_missing_and_scan_all(self):
        (self.d/'comm').write_text('sh\n')
        last = self.d/'last'
        last.mkdir()
        (last/'comm').write_text('Xorg\n')
        r = self.shell(self.after+self.scan_after, self.d, self.d/'absent', last)
        self.assertEqual((r.returncode, r.stdout), (2, b'REFUSED:graphical_process_exists\n'))
        self.assertEqual(self.calls.read_text(), 'list\n')


if __name__ == '__main__':
    unittest.main()
