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
BB = Path(os.environ.get('G10_BUSYBOX',OFFLINE/'busybox')).resolve()
LD = Path(os.environ.get('G10_MUSL',OFFLINE/'ld-musl-x86_64.so.1')).resolve()


def pin(data):
    return dict(bytes=len(data),sha256=m.digest(data))


def example():
    cases = m.TESTS
    return dict(schema='g10-native18-pins-v1',source=m.RELEASE[0],tree=m.RELEASE[1],
        builder=m.RELEASE[2],builder_sha256=m.DERIVED_BUILDER_SHA256,
        libraries_unchanged=True,runtime=pin(b'fixture runtime'),
        controls=[dict(name=k,run=run,binary=pin(k.encode()),stdout=pin(out),
                       status=0,stderr=pin(b'')) for k,(run,out) in cases.items()])


def mocked_review(raw):
    data = example()
    return patch.multiple(m,SOURCE=data['source'],TREE=data['tree'],BUILDER=data['builder'],
        RUNTIME_SHA256=data['runtime']['sha256'],RUNTIME_BYTES=data['runtime']['bytes'],
        PHYSICAL_SHA256=m.digest(raw))


class G10(unittest.TestCase):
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
        self.assertEqual((r.returncode,r.stdout,r.stderr),(2,b'',b'G10_REFUSED unresolved_contract\n'))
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
        old = m.BASE.parent/'g09-native17-physical-pins.json'
        for args in (['--contract',str(old)],['--contract-sha256',m.G09_PINS],
                     ['--contract',str(old),'--contract-sha256',m.G09_PINS],
                     ['--observer-binding',str(old),'--observer-binding-sha256',m.G09_PINS]):
            r = subprocess.run([sys.executable,'-I','-B',m.HERE/'make_launcher.py',*args],
                               input=b'',cwd=self.root,capture_output=True,timeout=10)
            self.assertNotEqual(r.returncode,0)
            self.assertEqual(r.stdout,b'')

    def test_evidence_seals(self):
        names=('g09-closure.json','g09-native17-physical-pins.json')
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
        self.assertEqual((len(args),m.digest(args)),(779,m.G10_ARGV))
        previous = m.argv(self.base.decode()).split(b'\0')
        actual = args.split(b'\0')
        self.assertEqual(len(actual), len(previous))
        self.assertEqual([(a,b) for a,b in zip(previous,actual) if a != b], [
            (b'/run/p0/p1-native17-physical-01/linux_direct16', b'/run/p0/p1-native18-physical-01/linux_direct16'),
            (b'--gpu-output=720x1280:90', b'--gpu-output=720x1280:0:wide-y')])
        self.assertIn(f'sealed "$S/argv.nul" 779 {m.G10_ARGV}', s)
        self.assertIn(f'\\nbuilder_sha256={m.DERIVED_BUILDER_SHA256}\\n', s)
        self.assertEqual(args,m.argv(self.preview.decode()))
        # Reconstruct the NUL vector with the actual shell parser, no runner commands.
        assign = s[s.index('B=/p0'):s.index('die()')]
        arguments = s[s.index('    set -- '):s.index('    sealed "$S/argv.nul"')]
        run = self.ash(assign.replace('S=$D/sample-g10','S=$PWD')+arguments)
        self.assertEqual(run.returncode,0,run.stderr)
        self.assertEqual((self.root/'argv.nul').read_bytes(),args)
        for marker in ('required=1736*1024','WALL=24000','--installed1280',
                       'previous && refused_g05 && closed_g06 && closed_g07 && closed_g08 && closed_g09 &&', 'p1-g10-completion-v1',
                       'D=/run/p0/p1-stock-gpu-g10-01','S=$D/sample-g10','new_cow_bytes=0'):
            self.assertIn(marker,s)
        for name in ('previous','refused_g05','closed_g06','closed_g07','closed_g08','capacity','observe','no_guest','ram_dir'):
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

    def test_all_seven_fresh_controls(self):
        data = example()
        old = m.checked_json(m.BASE.parent/'g09-native17-physical-pins.json',m.G09_PINS)
        data['controls'][:6] = old['controls']
        s = self.render(json.dumps(data).encode()).decode()
        for item in data['controls']:
            for name in ('run.status','run.stdout','run.stderr'):
                self.assertIn(f'sealed "$N/{item["run"]}/{name}"',s)
            self.assertIn(f'control_{item["name"]}=native18',s)
        for label, count in [('U',3), ('N15',4), ('N16',5), ('N17',6), ('N',7)]:
            self.assertEqual(s.count(f'    private_dir "${label}/'), count)
            self.assertEqual(s.count(f'    sealed "${label}/'), 4 * count + (label in ('N15','N16','N17')))
            for idx, item in enumerate(data['controls']):
                self.assertEqual(f'sealed "${label}/{item["name"]}"' in s, idx < count)
        self.assertIn('sealed "$N/imul-word-01/run.stdout" 59 399970fc019c40f2f8eec70c2c3e2570478cbe2477b4123e307b4d38ccc2e9cf',s)
        self.assertNotIn('sealed "$N17/x64_imul_word_regression"',s)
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
        prior=receipts(before).replace('$N/','$N17/')
        self.assertTrue(receipts(after).startswith(prior))
        self.assertEqual(receipts(after).count('    private_dir '),3+4+5+6+7)
        marker='    private_dir "$D" && ram_dir "$D" && previous && refused_g05 && closed_g06 && closed_g07 && closed_g08 && closed_g09 &&'
        self.assertEqual(after.count(marker),1)
        for k in ('LAST7=/run/p0/p1-stock-gpu-g07-01/sample-g07',
                  'LAST8=/run/p0/p1-stock-gpu-g08-01/sample-g08',
                  'LAST9=/run/p0/p1-stock-gpu-g09-01/sample-g09',
                  'N15=/run/p0/p1-native15-physical-01','N16=/run/p0/p1-native16-physical-01',
                  'N17=/run/p0/p1-native17-physical-01',
                  'N=/run/p0/p1-native18-physical-01',
                  'native09_identical_native10_native11_native12_native13_native14_native15_native16_native17_native18_sha256sums'):
            self.assertEqual(after.count(k),1)
        for marker in ('    sealed "$I"','    sealed "$K"','    sealed "$BASE"','    snapshot "$S/admission"',
                       '    snapshot "$S/final-admission"','    "$B" timeout -s TERM','    "$B" mkdir "$S/supervisor-once"'):
            self.assertIn(next(line for line in before.splitlines() if line.startswith(marker)),after.splitlines())
        self.assertTrue(all(x not in after for x in ('--disk-cow','--net-user','--profile16','--with-gpu-submits')))

    def test_predecessor_summary(self):
        summary=m.checked_json(m.BASE.parent/'g09-closure.json',m.G09_CLOSURE)
        old=m.checked_json(m.BASE.parent/'g09-native17-physical-pins.json',m.G09_PINS)
        for key,value in [('terminal_checkpoint',False),('terminal_records_reread',2),('raw_status',0),
                          ('terminal_snapshot_sha256','0'*64),('start_utc',m.END),('end_utc',m.START),
                          ('terminal_receipts',{}),('terminal_files',{}),('authenticated_client_verified',False),
                          ('xorg_ready_verified',False),('runner',dict(summary['runner'],status=0)),
                          ('runner',dict(summary['runner'],disk_bytes_written=1)),
                          ('runner',dict(summary['runner'],gpu_submit_stats_present=True)),
                          ('runner',dict(summary['runner'],fingerprint_sha256='0'*64)),
                          ('replay_stop_verified',False),('observations',28),
                          ('serial',dict(summary['serial'],authenticated_xdpyinfo_status=1)),
                          ('serial',dict(summary['serial'],client_dispatch_verified=False)),
                          ('serial',dict(summary['serial'],completed_status_responses=6))]:
            with self.subTest(field=key),self.assertRaises(ValueError):
                m.predecessor(self.base,old,{**summary,key:value})

    def test_historical_runtime_refusal(self):
        old=m.checked_json(m.BASE.parent/'g09-native17-physical-pins.json',m.G09_PINS)
        for stale in (old['runtime']['sha256'],'5aae28fdfff8ece7a8df532ff42dfe7629805d976da552807aa1f995d9b23a51',
                      '507489d03991c78d26452307e45125c7698c2d9495db49ffce10e453e20383f9',
                      'ca2745b1bc8d5ed2547d7debea482cfcaa58040c14c1386a5e1b752652b9d1b5',m.digest(b'')):
            d=example()
            d['runtime']['sha256']=stale
            raw=json.dumps(d).encode()
            with mocked_review(raw),patch.object(m,'RUNTIME_SHA256',stale),self.assertRaises(ValueError):
                m.generate(self.base,raw,m.digest(raw))

    def test_contract_substitutions(self):
        base = example()
        for field, value in [('libraries_unchanged',1),('source','a'*40),('tree','b'*40),
                             ('builder','c'*40),('builder_sha256','36993d7abdbd2dd03b3975afd48aca7a25eebcee18703d7cac4e0b757736a36d'),
                             ('controls',base['controls'][:6]),('x',1),
                             ('controls',base['controls'][::-1]),('controls',base['controls'][:1]*7),('schema','g09-native17-pins-v1'),
                             ('runtime',pin(b'unapproved'))]:
            with self.subTest(field=field),self.assertRaises(ValueError):
                self.render(json.dumps({**base,field:value}).encode())
        for field, value in [('status',False),('status',1),('run','../fixture'),
                             ('name','x$(echo stale)'),('binary',base['runtime']),
                             ('stderr',pin(b'error')),('stdout',pin(b'PASS\n')),
                             ('binary',base['controls'][2]['binary']),('run','rotate-byte-01'),
                             ('stdout',pin(b'x64 IMUL r16, r/m16 regression passed (reference)\n')),
                             ('stdout',pin(m.TESTS['x64_imul_word_regression'][1].replace(b'\n',b'\r\n')))]:
            d = example()
            d['controls'][6][field]=value
            with self.subTest(field=field),self.assertRaises(ValueError):
                self.render(json.dumps(d).encode())
        with self.assertRaises(ValueError):
            self.render(b'{"tree":"wrong",'+self.pins[1:])
        with mocked_review(self.pins), self.assertRaises(ValueError):
            m.generate(self.base,self.pins+b' ',m.digest(self.pins))

    def test_seven_receipts_and_builder_identity(self):
        for i in range(7):
            d = example()
            d['controls'][i]['status'] = 1
            with self.subTest(index=i), self.assertRaises(ValueError):
                self.render(json.dumps(d).encode())
        d = example()
        del d['builder_sha256']
        with self.assertRaises(ValueError):
            self.render(json.dumps(d).encode())
        for field in ('source','tree','builder'):
            d = example()
            d[field] = '1' * 40
            raw = json.dumps(d).encode()
            with self.subTest(field=field), mocked_review(raw), patch.object(m,field.upper(),d[field]), self.assertRaises(ValueError):
                m.generate(self.base,raw,m.digest(raw))

    def test_predecessor(self):
        summary = m.checked_json(m.BASE.parent/'g09-closure.json',m.G09_CLOSURE)
        s = self.preview.decode()
        last = self.root/'last'
        last.mkdir()
        (self.root/'proc').mkdir()
        body = s[s.index('closed_g09() {'):s.index('identity() {')].replace('/proc/', './proc/')
        self.assertNotIn(' /proc/',body)
        for name,r in {**summary['terminal_files'],**summary['terminal_receipts']}.items():
            self.assertIn(f'sealed "$LAST9/{name}" {r["size"]} {r["sha256"]}',body)
        self.assertIn(f'sealed "$LAST9/launcher.sh" {len(self.base)} {m.G09}',body)
        self.assertIn(f'sealed "$LAST9/argv.nul" 773 {m.G09_ARGV}',body)
        self.assertIn(f'sealed "$LAST9/runner-start.stat" 248 {m.G09_STAT}',body)
        contract=self.base.decode().split("    printf 'source=",1)[1].split("' >",1)[0]
        record=self.ash("printf 'source="+contract+"'").stdout
        self.assertIn(f'sealed "$LAST9/build-contract" {len(record)} {m.digest(record)}',body)
        # Only the closure function runs. Stub all device facts and file contents.
        script = r'''
set -u
LAST9=$PWD/last
N17=$PWD/native17
B=bb
bb() { [ "$1" = awk ] && printf '1787 458\n'; }
private_dir() { return 0; }
ram_dir() { return 0; }
starttime() { echo "$TICK"; }
sealed() { [ "$1" != "$LAST9/$BAD" ]; }
''' + body + 'closed_g09\n'
        def verify(ok,bad='',tick=str(m.TICK)):
            r = self.ash(script,BAD=bad,TICK=tick)
            self.assertEqual(r.returncode==0,ok,(bad,r.stderr))
        verify(True)
        verify(False,tick='24785660')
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
                       server_starttime=91000005,start_utc='2026-12-20T23:26:17Z',host_boot_id=m.BOOT,
                       native18_sha256=example()['runtime']['sha256'],argv_nul_sha256=m.G10_ARGV,
                       launcher_sha256=m.digest(launch),http_port=26418)
        with mocked_review(self.pins):
            first=dict(binding,runner_starttime=24789617,server_starttime=24789617)
            self.assertEqual(json.loads(m.observer_identity(first,launch))['runner_starttime'],24789617)
            private = json.loads(m.observer_identity(binding,launch))
            self.assertEqual(private['schema'],'p1-g10-http-identity-v1')
            self.assertEqual(set(private),{'schema','runner_pid','runner_starttime','start_utc','host_boot_id'})
            stale=(5753,6359,6366,17631,19716,20418,20425,20483,24200,24731,24738,31336,32224,32231,32286,13241,14339,14346,14402,458,1787,1794,1849)
            for key, value in [*((role, pid) for role in ('server_pid','runner_pid') for pid in stale),
                               ('runner_starttime',24785661),('runner_starttime',24789616),
                               ('server_starttime',24789616),('http_port',26417),
                               ('runner_starttime',21733743),('runner_starttime',21737811),
                               ('runner_starttime',23058555),('runner_starttime',23062311),
                               ('server_starttime',23062311),('http_port',26416),
                               ('server_starttime',21737811),('http_port',26415),
                               ('runner_pid',True),('server_starttime',False),('server_starttime',91000000),
                               ('runner_starttime',19509218),('start_utc',m.END),('launcher_sha256',m.G09),
                               ('native18_sha256','1'*64),('argv_nul_sha256',m.G09_ARGV),('x',1),
                               ('server_pid',3500000),('http_port',26414),('host_boot_id','other')]:
                with self.subTest(field=key),self.assertRaises(ValueError):
                    m.observer_identity({**binding,key:value},launch)
            with self.assertRaises(ValueError):
                m.observer_identity(binding,self.preview)


if __name__ == '__main__':
    unittest.main()
