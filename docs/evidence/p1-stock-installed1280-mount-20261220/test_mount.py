"""Private DrvFS directory model with synthetic stat and mountinfo values."""
from hashlib import sha256
from pathlib import Path
import os
import subprocess
import tempfile
import unittest

HERE = Path(__file__).resolve().parent
BB = Path(os.environ.get('G06_BUSYBOX', 'busybox')).resolve()
LD = Path(os.environ.get('G06_MUSL', 'ld-musl-x86_64.so.1')).resolve()
RULE = HERE/'s36_empty_cow.sh'
ROOT = '/run/p0/p1-stock-amd64v1-s36-01'
SPACE = '1021994:4096:4096:32768:32768:32768:65536:65535'
IDENTITY = '1048620:49:0:700'  # 0:300 in Linux st_dev encoding
HEADER = '1 2 0:1 / / rw - rootfs rootfs rw\n'
ROW = '41 1 0:300 / TARGET rw,nodev,nosuid,noexec,relatime shared:8 - tmpfs p1-s36-cow rw,size=131072k,mode=700\n'

# The only real applets used in this model are sh, readlink, ls and awk.
MODEL = r'''
set -eu
B=bb
D=$EXPECTED
COW_MOUNT=$D/cow/tmpfs
COW=$COW_MOUNT/root.cow
bb() {
    [ "$1" != "$FAIL" ] || return 7
    case "$1" in
      readlink) "$LD" "$BB" "$@";;
      ls)
        [ "$2" = -A ] && [ "$3" = "$COW_MOUNT" ] || return 8
        : > "$MARKER"
        if [ "$NEWLINE" = y ]; then printf '\n\n'; else "$LD" "$BB" "$@"; fi;;
      awk) "$LD" "$BB" "$@";;
      stat)
        case "$2:$3" in
          -c:%u:%a) printf '%s\n' "$OWNER";;
          -c:%d) if [ "$4" = "$D" ]; then echo "$OUTER"; else echo "$PARENT"; fi;;
          -c:%d:%i:%u:%a)
            if [ -e "$MARKER" ]; then echo "$IDENTITY2"; else echo "$IDENTITY"; fi;;
          -f:-c)
            [ "$4" = '%t:%s:%S:%b:%f:%a:%c:%d' ] && [ "$5" = "$COW_MOUNT" ] || return 8
            if [ -e "$MARKER" ]; then echo "$SPACE2"; else echo "$SPACE"; fi;;
          *) return 8;;
        esac;;
      *) return 9;;
    esac
}
case "$CHANGE" in
  root) D=$D/..;;
  mount) COW_MOUNT=$D/cow;;
  file) COW=$COW.bak;;
esac
'''


class EmptyCow(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if not (os.environ.get('G06_BUSYBOX') and os.environ.get('G06_MUSL')):
            raise unittest.SkipTest('set G06_BUSYBOX and G06_MUSL to pinned offline tools')
        for path, digest in [(BB, '3ea1250fe9c1b8f11a9e5ca133d0c1b7820d0247566787d6c91ec02a8c19c21b'),
                             (LD, 'cc3e02006173e4d7c11c5d37deded8749cfe7786f71a70a5c87fa6f509714647')]:
            if sha256(path.read_bytes()).hexdigest() != digest:
                raise ValueError('review ' + path.name)
        source = RULE.read_text(encoding='ascii')
        if source.count(ROOT) != 1 or source.count('/proc/self/mountinfo') != 1:
            raise ValueError('review model paths')
        cls.model = source.replace(ROOT, '"$EXPECTED"').replace('/proc/self/mountinfo', '"$TABLE"')
        if '/proc/' in cls.model or '/run/' in cls.model:
            raise ValueError('live path in test')

    def setUp(self):
        tmp = tempfile.TemporaryDirectory(dir=HERE)
        self.addCleanup(tmp.cleanup)
        self.tmp = Path(tmp.name)
        self.root = self.tmp/'s36'
        self.mount = self.root/'cow/tmpfs'
        self.mount.mkdir(parents=True)

    def evaluate(self, ok=False, row=ROW, space=SPACE, identity=IDENTITY, **changes):
        table, marker = self.tmp/'table', self.tmp/'marker'
        marker.unlink(missing_ok=True)
        table.write_text(HEADER+row.replace('TARGET',str(self.mount)),encoding='ascii')
        env = dict(PATH='', LD=str(LD), BB=str(BB), TABLE=str(table), MARKER=str(marker),
                   EXPECTED=str(self.root), OWNER='0:700', OUTER='1', PARENT='1',
                   IDENTITY=identity, IDENTITY2=identity, SPACE=space, SPACE2=space,
                   CHANGE='', FAIL='', NEWLINE='')
        env.update(changes)
        r = subprocess.run([LD,BB,'sh','-c', MODEL+self.model+'\ns36_empty_cow\n'],
                           cwd=self.tmp,env=env,input=b'',capture_output=True,timeout=5)
        self.assertEqual((r.returncode,r.stdout,r.stderr),(0 if ok else 1,b'',b''))

    def test_syntax_and_success(self):
        subprocess.run([LD,BB,'sh','-n',RULE],cwd=self.tmp,timeout=5,check=True)
        # Confirm both stat format strings on this temporary directory only.
        for argv,pattern in [(['-f','-c','%t:%s:%S:%b:%f:%a:%c:%d'],rb'^[0-9a-f]+(:[0-9]+){7}\n$'),
                             (['-c','%d:%i:%u:%a'],rb'^[0-9]+(:[0-9]+){3}\n$')]:
            output = subprocess.check_output([LD,BB,'stat',*argv,self.mount],timeout=5)
            self.assertRegex(output,pattern)
        self.evaluate(True)
        self.evaluate(True,row=ROW.replace('0:300','0:44').replace(' shared:8',''),
                      identity='44:1:0:700',space=SPACE.replace('65536:65535','2:1'))
        self.assertEqual(list(self.mount.iterdir()),[])

    def test_inventory(self):
        for name in ('root.cow','.hidden','..hidden','other','a b'):
            with self.subTest(name=name):
                path = self.mount/name
                path.touch()
                self.evaluate()
                path.unlink()
        self.evaluate(NEWLINE='y')
        (self.mount/'.dir').mkdir()
        self.evaluate()

    def test_links(self):
        cow = self.mount/'root.cow'
        cow.symlink_to('absent')
        self.assertTrue(cow.is_symlink() and not cow.exists())
        self.evaluate()
        cow.unlink()
        self.mount.rmdir()
        (self.tmp/'alias').mkdir()
        self.mount.symlink_to(self.tmp/'alias',target_is_directory=True)
        self.evaluate()

    def test_visibility(self):
        for row in ('',ROW+ROW, ROW+ROW.replace('TARGET','TARGET/nested').replace('0:300','0:301'),
                    ROW+ROW.replace('TARGET','/alias'), ROW.replace('0:300','0:301'),
                    ROW.replace('0:300','1:300'), ROW.replace(' / TARGET',' /sub TARGET'),
                    ROW.replace('tmpfs','ramfs'), ROW.replace('p1-s36-cow','p1-s35-cow'),
                    ROW.replace(' - tmpfs',' x tmpfs'),ROW.replace('TARGET','/other')):
            with self.subTest(row=row):
                self.evaluate(row=row)

    def test_flags(self):
        for old,new in (('rw,nodev','ro,nodev'),('nodev,',''),('nosuid,',''),('noexec,',''),
                        ('rw,size','ro,size'),('rw,size','rw,ro,size'),('nodev','nodev,dev'),
                        ('nodev','nodev,nodev'),('nosuid','nosuid,suid'),('noexec','noexec,exec')):
            with self.subTest(value=new):
                self.evaluate(row=ROW.replace(old,new))

    def test_geometry(self):
        for col,wrong in enumerate(('858458f6','8192','1024','32769','32767','32767','0','0')):
            fields = SPACE.split(':')
            fields[col] = wrong
            with self.subTest(field=col):
                self.evaluate(space=':'.join(fields))
        for suffix in ('1:2','0:0','2:1:0','2:01','2:1.0','2:1e2','2:-1'):
            self.evaluate(space=SPACE.replace('65536:65535',suffix))

    def test_ownership_and_stability(self):
        for key in ('root','mount','file'):
            self.evaluate(CHANGE=key)
        for wrong in ('1000:700','0:755','0:770','0:1700'):
            self.evaluate(OWNER=wrong)
        self.evaluate(PARENT='2')
        self.evaluate(PARENT='1048620',OUTER='1048620')
        self.evaluate(identity='1048620:49:0:755')
        self.evaluate(identity='1048620:49:00:0700')
        self.evaluate(IDENTITY2='1048620:50:0:700')
        self.evaluate(SPACE2=SPACE.replace('65535','65534'))
        for command in ('stat','readlink','awk','ls'):
            self.evaluate(FAIL=command)


if __name__ == '__main__':
    unittest.main()
