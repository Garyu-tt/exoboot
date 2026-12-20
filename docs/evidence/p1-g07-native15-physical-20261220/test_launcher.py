"""Fixture contracts are in memory only. No supervisor, runner, service or device."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

import make_launcher as m


OFFLINE = m.HERE.parents[1] / 'collector/offline'
BB = Path(os.environ.get('G07_BUSYBOX',OFFLINE/'busybox')).resolve()
LD = Path(os.environ.get('G07_MUSL',OFFLINE/'ld-musl-x86_64.so.1')).resolve()


def pin(data):
    return dict(bytes=len(data),sha256=m.digest(data))


def example():
    cases = m.TESTS
    return dict(schema='g07-native15-pins-v1',source=m.digest(b'source')[:40],
        tree=m.digest(b'tree')[:40],builder=m.digest(b'builder')[:40],
        libraries_unchanged=True,runtime=pin(b'fixture runtime'),
        controls=[dict(name=k,run=run,binary=pin(k.encode()),stdout=pin(out),
                       status=0,stderr=pin(b'')) for k,(run,out) in cases.items()])


def mocked_review(raw):
    data = example()
    return patch.multiple(m,SOURCE=data['source'],TREE=data['tree'],BUILDER=data['builder'],
        RUNTIME_SHA256=data['runtime']['sha256'],RUNTIME_BYTES=data['runtime']['bytes'],
        PHYSICAL_SHA256=m.digest(raw))


class G07(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        m.require(m.digest(BB.read_bytes()) ==
                  '3ea1250fe9c1b8f11a9e5ca133d0c1b7820d0247566787d6c91ec02a8c19c21b','BusyBox')
        m.require(m.digest(LD.read_bytes()) ==
                  'cc3e02006173e4d7c11c5d37deded8749cfe7786f71a70a5c87fa6f509714647','musl')
        cls.base = m.BASE.read_bytes()
        cls.preview = m.generate(cls.base)
        cls.pins = json.dumps(example()).encode()

    def setUp(self):
        t = tempfile.TemporaryDirectory(dir=m.HERE)
        self.addCleanup(t.cleanup)
        self.root = Path(t.name)

    def ash(self,text,syntax=False,**env):
        return subprocess.run([LD,BB,'sh','-nc' if syntax else '-c',text],
            input=b'',capture_output=True,timeout=12,cwd=self.root,
            env={'PATH':'','BOX':str(BB),'LD':str(LD),**env})

    def render(self,raw):
        with mocked_review(raw):
            return m.generate(self.base,raw,m.digest(raw))

    def test_preview_contract_refusal(self):
        self.assertEqual(self.ash(self.preview.decode(),True).returncode,0)
        prefix = self.preview.decode().split('set -u\n',1)[0]
        self.assertTrue(prefix.endswith('exit 2\n'))
        r = self.ash(prefix)
        self.assertEqual((r.returncode,r.stdout,r.stderr),(2,b'',b'G07_REFUSED unresolved_contract\n'))
        with self.assertRaises(ValueError):
            m.generate(self.base+b' ')
        with self.assertRaises(ValueError):
            m.generate(self.base,None,m.digest(self.pins))
        with self.assertRaises(ValueError):
            m.generate(self.base,self.pins,m.digest(self.pins))
        for field in ('SOURCE','TREE','BUILDER','RUNTIME_BYTES','RUNTIME_SHA256','PHYSICAL_SHA256'):
            with self.subTest(field=field), mocked_review(self.pins), patch.object(m,field,None), self.assertRaises(ValueError):
                m.generate(self.base,self.pins,m.digest(self.pins))

    def test_cli_no_partial_script(self):
        old = m.BASE.parent/'g06-native14-physical-pins.json'
        for args in (['--contract',str(old)],['--contract-sha256',m.G06_PINS],
                     ['--contract',str(old),'--contract-sha256',m.G06_PINS],
                     ['--observer-binding',str(old),'--observer-binding-sha256',m.G06_PINS]):
            r = subprocess.run([sys.executable,'-I','-B',m.HERE/'make_launcher.py',*args],
                               input=b'',cwd=self.root,capture_output=True,timeout=10)
            self.assertNotEqual(r.returncode,0)
            self.assertEqual(r.stdout,b'')

    def test_profile_and_argv(self):
        data = self.render(self.pins)
        s = data.decode('ascii')
        self.assertEqual(self.ash(s,True).returncode,0)
        self.assertNotIn('unresolved_contract',s)
        self.assertNotIn('@',s.replace('$@',''))
        args = m.argv(s)
        self.assertEqual((len(args),m.digest(args)),(773,m.G07_ARGV))
        self.assertEqual(args,m.argv(self.base.decode()).replace(b'p1-native14-',b'p1-native15-'))
        self.assertEqual(args,m.argv(self.preview.decode()))
        # Reconstruct the NUL vector with the actual shell parser, no runner commands.
        assign = s[s.index('B=/p0'):s.index('die()')]
        arguments = s[s.index('    set -- '):s.index('    sealed "$S/argv.nul"')]
        run = self.ash(assign.replace('S=$D/sample-g07','S=$PWD')+arguments)
        self.assertEqual(run.returncode,0,run.stderr)
        self.assertEqual((self.root/'argv.nul').read_bytes(),args)
        for marker in ('required=1736*1024','WALL=24000','--installed1280',
                       'previous && refused_g05 && closed_g06 &&', 'p1-g07-completion-v1',
                       'D=/run/p0/p1-stock-gpu-g07-01','S=$D/sample-g07','new_cow_bytes=0'):
            self.assertIn(marker,s)
        for name in ('previous','refused_g05','capacity','observe','no_guest','ram_dir'):
            def function(body):
                return body.split(name+'() {\n',1)[1].split('\n}',1)[0]
            self.assertEqual(function(s),function(self.base.decode()))

    def test_all_four_fresh_controls(self):
        data = example()
        old = m.checked_json(m.BASE.parent/'g06-native14-physical-pins.json',m.G06_PINS)
        data['controls'][:3] = old['controls']
        s = self.render(json.dumps(data).encode()).decode()
        for item in data['controls']:
            for name in ('run.status','run.stdout','run.stderr'):
                self.assertIn(f'sealed "$N/{item["run"]}/{name}"',s)
            self.assertIn(f'control_{item["name"]}=native15',s)
            if item['name'] != 'x64-sse-movups':
                self.assertIn(f'sealed "$U/{item["name"]}"',s)
        self.assertIn('sealed "$N/movups-01/run.stdout"',s)
        self.assertNotIn('sealed "$U/x64-sse-movups"',s)
        data['controls'][0]['binary']['bytes'] += 1
        with self.assertRaises(ValueError):
            self.render(json.dumps(data).encode())

    def test_contract_substitutions(self):
        base = example()
        for field, value in [('libraries_unchanged',1),('source','a'*40),('tree','b'*40),
                             ('builder','c'*40),('controls',base['controls'][:3]),('x',1),
                             ('controls',base['controls'][:1]*4),('schema','g06-native14-pins-v1'),
                             ('runtime',pin(b'unapproved'))]:
            with self.subTest(field=field),self.assertRaises(ValueError):
                self.render(json.dumps({**base,field:value}).encode())
        for field, value in [('status',False),('status',1),('run','../fixture'),
                             ('name','x$(echo stale)'),('binary',base['runtime']),
                             ('stderr',pin(b'error')),('stdout',pin(b'PASS\n')),
                             ('binary',base['controls'][2]['binary'])]:
            d = example()
            d['controls'][3][field]=value
            with self.subTest(field=field),self.assertRaises(ValueError):
                self.render(json.dumps(d).encode())
        with self.assertRaises(ValueError):
            self.render(b'{"tree":"wrong",'+self.pins[1:])
        with mocked_review(self.pins), self.assertRaises(ValueError):
            m.generate(self.base,self.pins+b' ',m.digest(self.pins))

    def test_predecessor(self):
        summary = m.checked_json(m.HERE/'g06-terminal-summary.json',m.G06_CLOSURE)
        s = self.preview.decode()
        last = self.root/'last'
        last.mkdir()
        (self.root/'proc').mkdir()
        body = s[s.index('closed_g06() {'):s.index('identity() {')].replace('/proc/', './proc/')
        self.assertNotIn(' /proc/',body)
        for name,r in summary['files'].items():
            self.assertIn(f'sealed "$LAST/{name}" {r["size"]} {r["sha256"]}',body)
        self.assertIn(f'sealed "$LAST/launcher.sh" {len(self.base)} {m.G06}',body)
        self.assertIn(f'sealed "$LAST/argv.nul" 773 {m.G06_ARGV}',body)
        # Only the closure function runs. Stub all device facts and file contents.
        script = r'''
set -u
LAST=$PWD/last
OLDN=$PWD/native14
B=bb
bb() { [ "$1" = awk ] && printf '20418 19716\n'; }
private_dir() { return 0; }
ram_dir() { return 0; }
starttime() { echo "$TICK"; }
sealed() { [ "$1" != "$LAST/$BAD" ]; }
''' + body + 'closed_g06\n'
        def verify(ok,bad='',tick=str(m.TICK)):
            r = self.ash(script,BAD=bad,TICK=tick)
            self.assertEqual(r.returncode==0,ok,(bad,r.stderr))
        verify(True)
        verify(False,tick='19505300')
        for bad in [*m.TERMINAL,'runner-start.stat','launcher.sh','argv.nul','host-boot-id',
                    'memory-observer.pid','runner-pid','launcher-pid','supervisor-pid','build-contract']:
            verify(False,bad)
        for pid in (m.MONITOR,m.RUNNER,m.SUPERVISOR,20483):
            path = self.root/'proc'/str(pid)
            path.touch()
            verify(pid==20483)
            path.unlink()
        (last/'raw-status.tmp').symlink_to('absent')
        verify(False)

    def test_observer_binding(self):
        launch = self.render(self.pins)
        binding = dict(runner_pid=3500000,runner_starttime=91000001,server_pid=3500001,
                       server_starttime=91000005,start_utc='2026-12-20T07:22:26Z',host_boot_id=m.BOOT,
                       native15_sha256=example()['runtime']['sha256'],argv_nul_sha256=m.G07_ARGV,
                       launcher_sha256=m.digest(launch),http_port=26415)
        with mocked_review(self.pins):
            private = json.loads(m.observer_identity(binding,launch))
            self.assertEqual(private['schema'],'p1-g07-http-identity-v1')
            self.assertEqual(set(private),{'schema','runner_pid','runner_starttime','start_utc','host_boot_id'})
            for key, value in [('server_pid',20483),('runner_pid',m.RUNNER),('server_starttime',91000000),
                               ('runner_starttime',19509218),('start_utc',m.END),('launcher_sha256',m.G06),
                               ('native15_sha256','1'*64),('argv_nul_sha256',m.G06_ARGV),('x',1),
                               ('server_pid',3500000),('http_port',26414),('host_boot_id','other')]:
                with self.subTest(field=key),self.assertRaises(ValueError):
                    m.observer_identity({**binding,key:value},launch)
            with self.assertRaises(ValueError):
                m.observer_identity(binding,self.preview)


if __name__ == '__main__':
    unittest.main()
