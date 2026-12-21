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
BB = Path(os.environ.get('G09_BUSYBOX',OFFLINE/'busybox')).resolve()
LD = Path(os.environ.get('G09_MUSL',OFFLINE/'ld-musl-x86_64.so.1')).resolve()


def pin(data):
    return dict(bytes=len(data),sha256=m.digest(data))


def example():
    cases = m.TESTS
    return dict(schema='g09-native17-pins-v1',source=m.digest(b'source')[:40],
        tree=m.digest(b'tree')[:40],builder=m.digest(b'builder')[:40],
        libraries_unchanged=True,runtime=pin(b'fixture runtime'),
        controls=[dict(name=k,run=run,binary=pin(k.encode()),stdout=pin(out),
                       status=0,stderr=pin(b'')) for k,(run,out) in cases.items()])


def mocked_review(raw):
    data = example()
    return patch.multiple(m,SOURCE=data['source'],TREE=data['tree'],BUILDER=data['builder'],
        RUNTIME_SHA256=data['runtime']['sha256'],RUNTIME_BYTES=data['runtime']['bytes'],
        PHYSICAL_SHA256=m.digest(raw))


class G09(unittest.TestCase):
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
        self.assertEqual((r.returncode,r.stdout,r.stderr),(2,b'',b'G09_REFUSED unresolved_contract\n'))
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
        old = m.BASE.parent/'g08-native16-physical-pins.json'
        for args in (['--contract',str(old)],['--contract-sha256',m.G08_PINS],
                     ['--contract',str(old),'--contract-sha256',m.G08_PINS],
                     ['--observer-binding',str(old),'--observer-binding-sha256',m.G08_PINS]):
            r = subprocess.run([sys.executable,'-I','-B',m.HERE/'make_launcher.py',*args],
                               input=b'',cwd=self.root,capture_output=True,timeout=10)
            self.assertNotEqual(r.returncode,0)
            self.assertEqual(r.stdout,b'')

    def test_evidence_seals(self):
        names=('g08-closure.json','g08-native16-physical-pins.json')
        for name in names:
            (self.root/name).write_bytes((m.BASE.parent/name).read_bytes())
        self.assertEqual(m.generate(self.base,evidence=self.root),self.preview)
        for name in names:
            path=self.root/name
            original=path.read_bytes()
            path.write_bytes(original+b' ')
            with self.assertRaises(ValueError):
                m.generate(self.base,evidence=self.root)
            path.unlink()
            path.symlink_to(m.BASE.parent/name)
            with self.assertRaises(ValueError):
                m.generate(self.base,evidence=self.root)
            path.unlink()
            path.write_bytes(original)

    def test_profile_and_argv(self):
        data = self.render(self.pins)
        s = data.decode('ascii')
        self.assertEqual(self.ash(s,True).returncode,0)
        self.assertNotIn('unresolved_contract',s)
        self.assertNotIn('@',s.replace('$@',''))
        args = m.argv(s)
        self.assertEqual((len(args),m.digest(args)),(773,m.G09_ARGV))
        self.assertEqual(args,m.argv(self.base.decode()).replace(b'p1-native16-',b'p1-native17-'))
        self.assertEqual(args,m.argv(self.preview.decode()))
        # Reconstruct the NUL vector with the actual shell parser, no runner commands.
        assign = s[s.index('B=/p0'):s.index('die()')]
        arguments = s[s.index('    set -- '):s.index('    sealed "$S/argv.nul"')]
        run = self.ash(assign.replace('S=$D/sample-g09','S=$PWD')+arguments)
        self.assertEqual(run.returncode,0,run.stderr)
        self.assertEqual((self.root/'argv.nul').read_bytes(),args)
        for marker in ('required=1736*1024','WALL=24000','--installed1280',
                       'previous && refused_g05 && closed_g06 && closed_g07 && closed_g08 &&', 'p1-g09-completion-v1',
                       'D=/run/p0/p1-stock-gpu-g09-01','S=$D/sample-g09','new_cow_bytes=0'):
            self.assertIn(marker,s)
        for name in ('previous','refused_g05','closed_g06','closed_g07','capacity','observe','no_guest','ram_dir'):
            def function(body):
                return body.split(name+'() {\n',1)[1].split('\n}',1)[0]
            self.assertEqual(function(s),function(self.base.decode()))

    def test_capacity_boundary(self):
        raw=self.preview.decode()
        body=raw[raw.index('capacity() {'):raw.index('snapshot() {')]
        probe='bb() { "$LD" "$BOX" "$@"; }\nB=bb\n'+body+'capacity "$PWD/mem"\n'
        mib=m.REQUIRED_MIB*1024
        self.assertEqual(mib,1777664)
        fixture=f'MemFree: {mib+1000} kB\nCmaFree: 1000 kB\nSwapTotal: 0 kB\n'
        for data,rc in [(fixture,0),(fixture.replace('1000 kB','1001 kB'),3),
                        (fixture.replace('1000 kB','999 kB'),0),
                        (fixture.replace('SwapTotal: 0','SwapTotal: 1'),2),('',2),
                        (fixture+'MemFree: 1234 kB\n',2),(fixture.replace('1000 kB','1000 B'),2)]:
            (self.root/'mem').write_text(data)
            r=self.ash(probe)
            self.assertEqual(r.returncode,rc,r.stderr)

    def test_all_six_fresh_controls(self):
        data = example()
        old = m.checked_json(m.BASE.parent/'g08-native16-physical-pins.json',m.G08_PINS)
        data['controls'][:5] = old['controls']
        s = self.render(json.dumps(data).encode()).decode()
        for item in data['controls']:
            for name in ('run.status','run.stdout','run.stderr'):
                self.assertIn(f'sealed "$N/{item["run"]}/{name}"',s)
            self.assertIn(f'control_{item["name"]}=native17',s)
            if item['name'] != 'x64_rotate_byte_regression':
                self.assertIn(f'sealed "$N16/{item["name"]}"',s)
            if item['name'] not in ('x64_movlhps_regression','x64_rotate_byte_regression'):
                self.assertIn(f'sealed "$N15/{item["name"]}"',s)
            if item['name'] not in ('x64-sse-movups','x64_movlhps_regression','x64_rotate_byte_regression'):
                self.assertIn(f'sealed "$U/{item["name"]}"',s)
        self.assertEqual(s.count('    private_dir "$N/'),6)
        self.assertEqual(s.count('    sealed "$N/'),24)
        self.assertEqual(s.count('    sealed "$N16/'),21)
        self.assertEqual(s.count('    sealed "$N15/'),17)
        self.assertEqual(s.count('    sealed "$U/'),12)
        self.assertIn('sealed "$N/rotate-byte-01/run.stdout" 69 2c4b335b864584d4a44f78b771c5505e04fe5419fa6cdaf944b9c7c9657e91ec',s)
        self.assertNotIn('sealed "$N16/x64_rotate_byte_regression"',s)
        self.assertIn('sealed "$N/movlhps-01/run.stdout" 75 82d6de1a750328c4d0e0ac454accd5b5e81e3b56ecf1dcbeadff313736763626',s)
        self.assertNotIn('sealed "$N15/x64_movlhps_regression"',s)
        self.assertIn('sealed "$N/movups-01/run.stdout"',s)
        self.assertNotIn('sealed "$U/x64-sse-movups"',s)
        data['controls'][0]['binary']['bytes'] += 1
        with self.assertRaises(ValueError):
            self.render(json.dumps(data).encode())

    def test_archived_identity_and_profile(self):
        before=self.base.decode()
        after=self.render(self.pins).decode()
        def receipts(s):
            return s[s.index('    private_dir "$U/movd-01"'):s.index('    no_guest\n')]
        prior=receipts(before).replace('$N/','$N16/')
        self.assertTrue(receipts(after).startswith(prior))
        self.assertEqual(receipts(after).count('    private_dir '),3+4+5+6)
        marker='    private_dir "$D" && ram_dir "$D" && previous && refused_g05 && closed_g06 && closed_g07 && closed_g08 &&'
        self.assertEqual(after.count(marker),1)
        for k in ('LAST7=/run/p0/p1-stock-gpu-g07-01/sample-g07',
                  'LAST8=/run/p0/p1-stock-gpu-g08-01/sample-g08',
                  'N15=/run/p0/p1-native15-physical-01','N16=/run/p0/p1-native16-physical-01',
                  'N=/run/p0/p1-native17-physical-01',
                  'native09_identical_native10_native11_native12_native13_native14_native15_native16_native17_sha256sums'):
            self.assertEqual(after.count(k),1)
        for marker in ('    sealed "$I"','    sealed "$K"','    sealed "$BASE"','    snapshot "$S/admission"',
                       '    snapshot "$S/final-admission"','    "$B" timeout -s TERM','    "$B" mkdir "$S/supervisor-once"'):
            self.assertIn(next(line for line in before.splitlines() if line.startswith(marker)),after.splitlines())
        self.assertTrue(all(x not in after for x in ('--disk-cow','--net-user','--profile16','--with-gpu-submits')))

    def test_predecessor_summary(self):
        summary=m.checked_json(m.BASE.parent/'g08-closure.json',m.G08_CLOSURE)
        old=m.checked_json(m.BASE.parent/'g08-native16-physical-pins.json',m.G08_PINS)
        for key,value in [('terminal_checkpoint',False),('terminal_records_reread',2),('raw_status',0),
                          ('terminal_snapshot_sha256','0'*64),('start_utc',m.END),('end_utc',m.START),
                          ('terminal_receipts',{}),('terminal_files',{}),('authenticated_client_verified',False),
                          ('xorg_ready_verified',False),('runner',dict(summary['runner'],status=0)),
                          ('runner',dict(summary['runner'],disk_bytes_written=1)),
                          ('serial',dict(summary['serial'],completed_status_responses=5))]:
            with self.subTest(field=key),self.assertRaises(ValueError):
                m.predecessor(self.base,old,{**summary,key:value})

    def test_historical_runtime_refusal(self):
        old=m.checked_json(m.BASE.parent/'g08-native16-physical-pins.json',m.G08_PINS)
        for stale in (old['runtime']['sha256'],'507489d03991c78d26452307e45125c7698c2d9495db49ffce10e453e20383f9',
                      'ca2745b1bc8d5ed2547d7debea482cfcaa58040c14c1386a5e1b752652b9d1b5',m.digest(b'')):
            d=example()
            d['runtime']['sha256']=stale
            raw=json.dumps(d).encode()
            with mocked_review(raw),patch.object(m,'RUNTIME_SHA256',stale),self.assertRaises(ValueError):
                m.generate(self.base,raw,m.digest(raw))

    def test_contract_substitutions(self):
        base = example()
        for field, value in [('libraries_unchanged',1),('source','a'*40),('tree','b'*40),
                             ('builder','c'*40),('controls',base['controls'][:5]),('x',1),
                             ('controls',base['controls'][::-1]),('controls',base['controls'][:1]*6),('schema','g08-native16-pins-v1'),
                             ('runtime',pin(b'unapproved'))]:
            with self.subTest(field=field),self.assertRaises(ValueError):
                self.render(json.dumps({**base,field:value}).encode())
        for field, value in [('status',False),('status',1),('run','../fixture'),
                             ('name','x$(echo stale)'),('binary',base['runtime']),
                             ('stderr',pin(b'error')),('stdout',pin(b'PASS\n')),
                             ('binary',base['controls'][2]['binary']),('run','movlhps-01'),
                             ('stdout',pin(b'Byte rotate USIR PASS cases=9312\n')),
                             ('stdout',pin(m.TESTS['x64_rotate_byte_regression'][1].replace(b'\n',b'\r\n')))]:
            d = example()
            d['controls'][5][field]=value
            with self.subTest(field=field),self.assertRaises(ValueError):
                self.render(json.dumps(d).encode())
        with self.assertRaises(ValueError):
            self.render(b'{"tree":"wrong",'+self.pins[1:])
        with mocked_review(self.pins), self.assertRaises(ValueError):
            m.generate(self.base,self.pins+b' ',m.digest(self.pins))

    def test_predecessor(self):
        summary = m.checked_json(m.BASE.parent/'g08-closure.json',m.G08_CLOSURE)
        s = self.preview.decode()
        last = self.root/'last'
        last.mkdir()
        (self.root/'proc').mkdir()
        body = s[s.index('closed_g08() {'):s.index('identity() {')].replace('/proc/', './proc/')
        self.assertNotIn(' /proc/',body)
        for name,r in {**summary['terminal_files'],**summary['terminal_receipts']}.items():
            self.assertIn(f'sealed "$LAST8/{name}" {r["size"]} {r["sha256"]}',body)
        self.assertIn(f'sealed "$LAST8/launcher.sh" {len(self.base)} {m.G08}',body)
        self.assertIn(f'sealed "$LAST8/argv.nul" 773 {m.G08_ARGV}',body)
        self.assertIn(f'sealed "$LAST8/runner-start.stat" 258 {m.G08_STAT}',body)
        contract=self.base.decode().split("    printf 'source=",1)[1].split("' >",1)[0]
        record=self.ash("printf 'source="+contract+"'").stdout
        self.assertIn(f'sealed "$LAST8/build-contract" {len(record)} {m.digest(record)}',body)
        # Only the closure function runs. Stub all device facts and file contents.
        script = r'''
set -u
LAST8=$PWD/last
N16=$PWD/native16
B=bb
bb() { [ "$1" = awk ] && printf '14339 13241\n'; }
private_dir() { return 0; }
ram_dir() { return 0; }
starttime() { echo "$TICK"; }
sealed() { [ "$1" != "$LAST8/$BAD" ]; }
''' + body + 'closed_g08\n'
        def verify(ok,bad='',tick=str(m.TICK)):
            r = self.ash(script,BAD=bad,TICK=tick)
            self.assertEqual(r.returncode==0,ok,(bad,r.stderr))
        verify(True)
        verify(False,tick='23058554')
        for bad in [*m.TERMINAL,'runner-start.stat','launcher.sh','argv.nul','host-boot-id',
                    'memory-observer.pid','runner-pid','launcher-pid','supervisor-pid','build-contract']:
            verify(False,bad)
        for pid in (m.MONITOR,m.RUNNER,m.SUPERVISOR,m.SERVER):
            path = self.root/'proc'/str(pid)
            path.touch()
            verify(pid==m.SERVER)
            path.unlink()
        (last/'raw-status.tmp').symlink_to('absent')
        verify(False)

    def test_observer_binding(self):
        launch = self.render(self.pins)
        binding = dict(runner_pid=3500000,runner_starttime=91000001,server_pid=3500001,
                       server_starttime=91000005,start_utc='2026-12-20T18:49:38Z',host_boot_id=m.BOOT,
                       native17_sha256=example()['runtime']['sha256'],argv_nul_sha256=m.G09_ARGV,
                       launcher_sha256=m.digest(launch),http_port=26417)
        with mocked_review(self.pins):
            first=dict(binding,runner_starttime=23062312,server_starttime=23062312)
            self.assertEqual(json.loads(m.observer_identity(first,launch))['runner_starttime'],23062312)
            private = json.loads(m.observer_identity(binding,launch))
            self.assertEqual(private['schema'],'p1-g09-http-identity-v1')
            self.assertEqual(set(private),{'schema','runner_pid','runner_starttime','start_utc','host_boot_id'})
            stale=(5753,6359,6366,17631,19716,20418,20425,20483,24200,24731,24738,31336,32224,32231,32286,13241,14339,14346,14402)
            for key, value in [*((role, pid) for role in ('server_pid','runner_pid') for pid in stale),
                               ('runner_starttime',21733743),('runner_starttime',21737811),
                               ('runner_starttime',23058555),('runner_starttime',23062311),
                               ('server_starttime',23062311),('http_port',26416),
                               ('server_starttime',21737811),('http_port',26415),
                               ('runner_pid',True),('server_starttime',False),('server_starttime',91000000),
                               ('runner_starttime',19509218),('start_utc',m.END),('launcher_sha256',m.G08),
                               ('native17_sha256','1'*64),('argv_nul_sha256',m.G08_ARGV),('x',1),
                               ('server_pid',3500000),('http_port',26414),('host_boot_id','other')]:
                with self.subTest(field=key),self.assertRaises(ValueError):
                    m.observer_identity({**binding,key:value},launch)
            with self.assertRaises(ValueError):
                m.observer_identity(binding,self.preview)


if __name__ == '__main__':
    unittest.main()
