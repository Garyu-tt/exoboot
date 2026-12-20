#!/usr/bin/env python3
"""Offline tests using sealed G02 Alpine ash, entirely under a private test tree."""
import os
from pathlib import Path
import subprocess as sp
import tempfile
import unittest

import make_g04 as m

HERE = Path(__file__).resolve().parent
OFF = HERE.parent / 'offline'
BB = Path(os.environ.get('G04_BUSYBOX', OFF/'busybox')).resolve()
LD = Path(os.environ.get('G04_MUSL', OFF/'ld-musl-x86_64.so.1')).resolve()
IMAGE = Path(os.environ['G04_CPIO']).read_bytes()
BB_PIN = '3ea1250fe9c1b8f11a9e5ca133d0c1b7820d0247566787d6c91ec02a8c19c21b'
LD_PIN = 'cc3e02006173e4d7c11c5d37deded8749cfe7786f71a70a5c87fa6f509714647'

# Actual ash, sed, stateless applets, file hashes and manifest checks.
# Map absolute guest paths into the test tree. Model uid/modes on DrvFS.
# Only syntax-check scripts. Never execute a server, client, mount or device action.
WRAP = r'''
tool(){ "$LD_PATH" "$BB_PATH" "$@"; }
bb(){
 if [ "$1" = stat ]; then
   case "$3" in %u:%a) echo "$TMODE";; %u:%a:%h) echo "$FMODE";; *) exit 98;; esac
 elif [ "$1" = sha256sum ] && [ "$#" = 4 ]; then
   tool "$@" | tool sed "s@  $PWD/@  /@"
 elif [ "$1" = sha256sum ] && [ "$#" = 3 ] && [ "$2" = -c ]; then
   tool sed 's@  /@  ./@' "$3" | tool sha256sum -c -
 elif [ "$1" = sh ] && [ "$2" != -n ]; then
   shift; echo "DRY:$*"
 else
   tool "$@"
 fi
}
'''
COMMON = '''
set -uC
fail(){ echo "REFUSED:$1";exit 2; }
B=bb
D=.
'''
TOPO = COMMON + r'''
bb(){
 case "$*" in
   "readlink -f virtio1/driver"|"readlink -f $GPU/driver") echo "$GDRIVER";;
   "readlink -f virtio0/driver"|"readlink -f virtio2/driver") echo "$BDRIVER";;
   "readlink -f virtio0"|"readlink -f virtio2") echo "$BLOCK";;
   "readlink -f virtio1"|"readlink -f /sys/bus/virtio/devices/virtio1") echo "$GPU";;
   "readlink -f /sys/class/drm/"*/device) echo "$PARENT";;
   "cat $GPU/device") echo "$GID";;
   "cat virtio"*/device|"grep -Fxq "*) "$LD_PATH" "$BB_PATH" "$@";;
   *) exit 98;;
 esac
}
'''
GUARDS = COMMON + r'''
bb(){
 [ "$1" = --list ] || exit 98
 echo list >> calls
 if [ "$LIST" = builtin ];then "$LD_PATH" "$BB_PATH" --list
 else printf '%s' "$LIST";return "$STATUS";fi
}
'''


def section(text, a, b):
    # Normalize only the extra literal LF in the guard's new N assignment.
    lines = text.replace('N="\n"', 'N="__LF__"').splitlines(True)
    return ''.join(lines[a-1:b]).replace('N="__LF__"', 'N="\n"')


class Offline(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        m.require(m.digest(BB.read_bytes()) == BB_PIN, 'BusyBox pin')
        m.require(m.digest(LD.read_bytes()) == LD_PIN, 'musl pin')
        cls.original = m.original_files(IMAGE)
        cls.files = m.build(IMAGE)

    def setUp(self):
        tmp = tempfile.TemporaryDirectory(dir=HERE)
        self.addCleanup(tmp.cleanup)
        self.cwd = Path(tmp.name)
        self.o = self.cwd / m.O[1:]
        self.t = self.cwd / m.T[1:]
        self.d = self.cwd / m.D[1:]
        self.o.mkdir(parents=True)
        self.t.parent.mkdir()
        for name in ['readiness.sh', 'xorg.sh', 'marker.sh', 'SHA256SUMS']:
            (self.o/name).write_bytes(self.original[m.O+'/'+name].encode('ascii'))

    def ash(self, code, *args, syntax=False, **env):
        base = dict(LD_PATH=str(LD), BB_PATH=str(BB), PATH='/usr/bin:/bin', LC_ALL='C',
                    TMODE='0:700', FMODE='0:400:1', LIST='builtin', STATUS='0',
                    GPU=m.BUS+'.1/virtio1', BLOCK=m.BUS+'.0/virtio0', PARENT=m.BUS+'.1',
                    GDRIVER=m.DRIVERS+'/virtio_gpu', BDRIVER=m.DRIVERS+'/virtio_blk',
                    NAME='card0', GID='0x0010')
        return sp.run([LD, BB, 'sh', '-nc' if syntax else '-c', code, 'test', *args],
                      env={**base, **env}, cwd=self.cwd, capture_output=True, timeout=20)

    def stage(self, phase, ok=True, **env):
        raw = self.files[phase+'.txt'].replace('B=/bin/busybox;', 'B=bb;')
        for var, path in [('D', m.D), ('O', m.O), ('T', m.T)]:
            raw = raw.replace(var+'='+path+';', var+'=$PWD'+path+';')
        raw = raw.replace(' /run ];', ' "$PWD/run" ];')
        raw = raw.replace("' "+m.O+"/xorg.sh >$X;", "' $PWD"+m.O+"/xorg.sh >$X;")
        result = self.ash(WRAP+raw, **env)
        self.assertEqual(result.returncode == 0, ok, (phase, result))
        if not ok:
            self.assertNotIn(b'DRY:', result.stdout)
            self.assertNotIn(b'G04_XORG_SEALED', result.stdout)
        elif phase == 'xsetup':
            self.assertEqual(result.stdout, b'G04_XORG_SEALED\n')
        else:
            action = {'readiness': 'readiness.sh', 'xorg-start': 'xorg.sh start',
                      'clients': 'xorg.sh clients'}[phase]
            self.assertTrue(result.stdout.endswith(f'DRY:{self.t}/{action} {m.N}\n'.encode()),
                            result)
        return result

    def prepared(self):
        self.stage('readiness')
        self.d.mkdir()
        (self.d/'result.txt').write_bytes(m.SUCCESS.encode('ascii'))
        self.stage('xsetup')

    def test_pins_framing_and_ash_syntax(self):
        for bad in (IMAGE[:-1], b'x'+IMAGE[1:], IMAGE[:-1]+b'x'):
            with self.assertRaises(ValueError):
                m.build(bad)
        self.assertEqual(m.build(IMAGE), self.files)
        self.assertEqual({name for name in self.files if name.endswith('.txt')},
                         {'readiness.txt', 'xsetup.txt', 'xorg-start.txt', 'clients.txt'})
        for name, body in self.files.items():
            if name.endswith('.txt'):
                self.assertLessEqual(len(body.encode('ascii')), 800)
                self.assertEqual(body.count('\n'), 1)
                self.assertTrue(body.endswith('\n') and body[:-1].isprintable())
            if name.endswith(('.txt', '.sh')):
                self.assertEqual(self.ash(body, syntax=True).returncode, 0, name)

    def test_changes_limited_to_diagnostics(self):
        for name, allowed in [('readiness.sh', [31, 32, 60, 61, 65, 66, 93, 110]),
                              ('xorg.sh', [10, 11, 35, 37, 82, 135, 136, 144])]:
            before = self.original[m.O+'/'+name].splitlines()
            after = self.files[name].replace('N="\n"', 'N="LF"').splitlines()
            self.assertEqual(len(before), len(after))
            self.assertEqual([i for i, pair in enumerate(zip(before, after), 1)
                              if pair[0] != pair[1]], allowed)
            self.assertNotIn('resume', self.files[name])
        self.assertIn('SELF='+m.T+'/xorg.sh\nSUMS='+m.T+'/SHA256SUMS\n', self.files['xorg.sh'])

    def test_end_to_end_and_stale_refusal(self):
        self.prepared()
        self.stage('readiness', False)
        self.stage('xsetup', False)
        self.stage('clients', False)
        self.stage('xorg-start')
        self.stage('xorg-start', False)
        self.stage('clients')
        for name in ['readiness.sh', 'xorg.sh', 'SHA256SUMS']:
            self.assertEqual((self.t/name).read_bytes(), self.files[name].encode())
        for path in self.o.iterdir():
            self.assertEqual(path.read_bytes(), self.original[m.O+'/'+path.name].encode())

    def test_changed_original_readiness_even_on_rewritten_line(self):
        src = self.o/'readiness.sh'
        src.write_bytes(src.read_bytes().replace(b'grep -Fx "$applet"', b'grep -F "$applet"'))
        self.stage('readiness', False)

    def test_changed_xorg_and_private_mode(self):
        self.stage('readiness')
        self.stage('xsetup', False, TMODE='0:755')
        self.assertFalse((self.t/'xorg.sh').exists())
        src = self.o/'xorg.sh'
        src.write_bytes(src.read_bytes()+b'# changed\n')
        self.stage('xsetup', False)

    def test_start_rejects_bad_readiness_result_and_modes(self):
        self.prepared()
        self.stage('xorg-start', False, TMODE='1:700')
        self.stage('xorg-start', False, FMODE='0:400:2')
        self.assertFalse((self.t/'SHA256SUMS').exists())
        (self.d/'result.txt').write_text('result=refused\nreason=card_device\n')
        self.stage('xorg-start', False)

    def test_no_reseal_of_modified_script(self):
        self.prepared()
        src = self.t/'xorg.sh'
        src.chmod(0o600)
        src.write_bytes(src.read_bytes()+b'# changed\n')
        self.stage('xorg-start', False)

    def test_clients_require_both_manifests_files_and_nonce(self):
        self.prepared()
        self.stage('xorg-start')
        for path in (*self.t.iterdir(), *self.o.iterdir(), self.d/'result.txt'):
            with self.subTest(path=path):
                data = path.read_bytes()
                path.chmod(0o600)
                path.write_bytes(data+b'\n')
                self.stage('clients', False)
                path.write_bytes(data)
        self.stage('clients')

    def test_child_self_sha(self):
        self.prepared()
        self.stage('xorg-start')
        x = self.files['xorg.sh']
        body = (WRAP+COMMON+'SELF=$PWD'+m.T+'/xorg.sh;SUMS=$PWD'+m.T+'/SHA256SUMS\n'
                'regular(){ [ -f "$1" ]; }\n'+section(x, 25, 28)+section(x, 34, 39)
                +'echo ADMITTED\n')
        for child in ('_server', '_message'):
            result = self.ash(body, child, m.N, m.digest(x))
            self.assertEqual((result.returncode, result.stdout), (0, b'ADMITTED\n'))
            result = self.ash(body, child, m.N, '0'*64)
            self.assertEqual((result.returncode, result.stdout),
                             (2, b'REFUSED:child_source_changed\n'))
        (self.t/'xorg.sh').chmod(0o600)
        (self.t/'xorg.sh').write_bytes(b'changed')
        self.assertEqual(self.ash(body, '_server', m.N, m.digest(x)).stdout,
                         b'REFUSED:script_seal\n')

    def topology(self, script, reason='', **env):
        result = self.ash(TOPO+script+'echo ADMITTED\n', **env)
        expect = (2, ('REFUSED:'+reason+'\n').encode()) if reason else (0, b'ADMITTED\n')
        self.assertEqual((result.returncode, result.stdout), expect, (env, result))

    def test_mmio_gpu_block_readiness(self):
        for nr, ident in enumerate(['0x0002', '0x0010']):
            child = self.cwd/f'virtio{nr}'
            child.mkdir()
            (child/'device').write_text(ident+'\n')
        text = self.files['readiness.sh']
        body = (section(text, 54, 71).replace('/sys/bus/virtio/devices/*', 'virtio*') +
                'name=$NAME;card=/sys/class/drm/$name\n'+section(text, 93, 93))
        self.topology(body)
        self.topology(body, 'card_device', PARENT=m.BUS+'.1/virtio1')
        self.topology(body, 'card_device', PARENT=m.BUS+'.0')
        self.topology(body, 'topology', NAME='card1')
        self.topology(body, 'topology', BLOCK=m.BUS+'.0/virtio2')
        self.topology(body, 'topology', GPU='/wrong/virtio1', PARENT='/wrong')
        self.topology(body, 'gpu_driver', GDRIVER='/wrong/virtio_gpu')
        self.topology(body, 'block_driver', BDRIVER='/wrong/virtio_blk')
        (self.cwd/'virtio2').mkdir()
        (self.cwd/'virtio2/device').write_text('0x0002\n')
        self.topology(body, 'virtio_device_count')
        (self.cwd/'virtio2/device').write_text('0x0005\n')
        (self.cwd/'virtio1/device').write_text('0x0005\n')
        self.topology(body, 'virtio_device_count')

    def test_xorg_rechecks_card(self):
        body = 'card=/dev/dri/$NAME\n'+section(self.files['xorg.sh'], 82, 83)
        devices = self.cwd/'devices.txt'
        devices.write_text('gpu='+m.BUS+'.1/virtio1\ncard=/dev/dri/card0\n')
        self.topology(body)
        self.topology(body, 'card_transport', PARENT=m.BUS+'.0')
        self.topology(body, 'card_transport', NAME='card1')
        self.topology(body, 'card_transport', GPU=m.BUS+'.1/virtio2')
        self.topology(body, 'gpu_driver', GDRIVER='/wrong/virtio_gpu')
        self.topology(body, 'gpu_driver', GID='0x0002')
        devices.write_text('gpu='+m.BUS+'.1/virtio1x\n')
        self.topology(body, 'card_transport')

    def test_each_applet_required_and_exactly_one_list(self):
        for script, a, count in [('readiness.sh', 31, 17), ('xorg.sh', 135, 15)]:
            body = GUARDS+section(self.files[script], a, a+2)
            names = body.split('for applet in ')[1].split('; do')[0].split()
            self.assertEqual(len(names), count)
            (self.cwd/'calls').write_text('')
            self.assertEqual(self.ash(body).returncode, 0)
            self.assertEqual((self.cwd/'calls').read_text(), 'list\n')
            for name in names:
                partial = [x for x in names if x != name]+['x'+name, name+'x', ' '+name, name+' ']
                r = self.ash(body, LIST='\n'.join(partial))
                self.assertEqual((r.returncode, r.stdout),
                                 (2, ('REFUSED:missing_applet_'+name+'\n').encode()))
            r = self.ash(body, LIST='\n'.join(names), STATUS='1')
            self.assertEqual(r.stdout, b'REFUSED:missing_applet_awk\n')

    def test_ash_process_names(self):
        blocked = ['X', 'Xorg', 'Xwayland', 'sddm', 'kwin_wayland', 'kwin_wayland_wr',
                   'kwin_x11', 'plasmashell', 'xinit', 'startplasma', 'startplasma-x11',
                   'startplasma\nabc', 'Xorg\n\n']
        allowed = ['Xorg-helper', 'xorg', 'kwin_wayland_w', 'X ', ' X', '\tX', 'Xorg\r',
                   'Xorg\nsuffix', 'X\ninit', 'sddm-helper', 'X\\org', 'X\\', '\nX', '']
        for script, a in [('readiness.sh', 108), ('xorg.sh', 142)]:
            scan = section(self.files[script], a, a+5).replace('/proc/[0-9]*', 'missing .')
            for name in blocked+allowed:
                (self.cwd/'comm').write_bytes(name.encode()+b'\n')
                result = self.ash(COMMON+'N="\n"\n'+scan+'echo ADMITTED\n')
                self.assertEqual((result.returncode, result.stdout),
                                 (2, b'REFUSED:graphical_process_exists\n')
                                 if name in blocked else (0, b'ADMITTED\n'), (script, name))


if __name__ == '__main__':
    unittest.main()
