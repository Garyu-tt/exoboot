"""Synthetic archives only. No observation module is executed."""
from pathlib import Path
import json
import unittest
from unittest.mock import patch
import bind_g12_reader as binding
import verify_physical_g12 as v
import g12_timeline_02 as timeline
import test_g12_proofs as f


def group(n):
    retired, calls = n*8000000, n*1000
    common = f'retired={retired} calls={calls} rip=0000000000000010'
    head = (f'progress {common}\n'
            f'runtime-stats final=0 mode=native elapsed-ns={n*99} clock-valid=1 {common} '
            f'results={calls} native-blocks={retired} cache-hits=0 counter-overflow=0 '
            f'status=6 accounting-fault=0\n'
            f'fixed-cache-stats version=2 final=0 retired={retired} calls={calls} ')
    return (head+' '.join(k+'=0' for k in timeline.CACHE)+' overflow=0\n').encode()


MEM = (b'uptime pid starttime MemFree_KiB CmaFree_KiB VmRSS_KiB VmHWM_KiB\n'
       b'18000000.02 500002 1800000001 600 100 200 300\n'
       b'18000030.02 500002 1800000001 610 100 250 300\n')


class Reader(unittest.TestCase):
    patch, save = f.Chain.patch, f.Chain.save

    def setUp(self):
        f.Chain.setUp(self)
        self.private = self.root.resolve()/'private'
        self.private.mkdir()
        self.root = self.root.resolve()/'observation-loop-01'
        self.root.mkdir()
        self.binding = self.cfg['binding']
        ident = {k:self.binding[k] for k in f.b.binding.IDENTITY}
        identity = binding.encoded(dict(schema='p1-g12-http-identity-v1',**ident))
        self.cfg['observer_identity_sha256'] = v.sha(identity)
        (self.root/'identity.json').write_bytes(identity)
        self.wrapper = b'unit source, never executed'
        self.patch(patch.object(v,'OBSERVER',v.sha(self.wrapper)))
        (self.root/'observer.py').write_bytes(self.wrapper)
        self.plan = dict(sample=f.b.binding.SAMPLE,runtime='Native18',runtime_path=f.b.binding.RUNTIME,
                         argv_nul_bytes=779,argv_nul_sha256=v.ARGV,hosted_layout='installed1280',
                         installer_capable=False,cow=False,ram_mib=1280,instructions=12000000000,
                         calls=1650000,disk='ro',
                         g02_initrd_sha256='4b73e7e01cb10f5cb97404595df34eda785f2cd8ed673e85ed40cfae93b465b3')
        self.launch = dict(schema='p1-g12-observation-loop-v1',identity=ident,
                           identity_sha256=v.sha(identity),observer_sha256=v.OBSERVER,
                           base_url=f.b.BASE,g11_snapshot_sha256=v.G11,g11_closed_utc=f.b.G11_CLOSED,
                           g11_start_stat_sha256=v.G11_STAT, g11_server_tick=28777576,
                           expected_guest_nonce=f.c.NONCE, expected_run=self.plan, **v.G11_RECORD)
        (self.root/'launch.json').write_bytes(binding.encoded(self.launch))
        p = self.private/'binding.json'
        p.write_bytes(f.b.binding.canonical(self.binding))
        self.runner = self.runner.removesuffix(f.stat(1))+group(1)
        self.first = self.fixture(1,self.prompt.split(b'P1GPU-BEGIN:')[0])
        self.options = dict(private=self.private,observations=self.root,binding=p,
                            binding_sha256=v.digest(p),supervisor_pid=500001,identity_sha256=v.sha(identity),
                            initial=self.first.name,initial_sha256=v.digest(self.first/'snapshot.json'),
                            stat_sha256=v.digest(self.first/'runner-start.stat.before'))

    def fixture(self,n,serial):
        return f.Chain.fixture(self,n,serial,self.runner,MEM)

    def bind(self):
        result = binding.bind(**self.options)
        self.pins = self.private/'reader.pins.json'
        self.pin = result['reader_pins_sha256']
        return v.Reader(self.pins,self.pin)

    def exercise(self,reader):
        setup = self.manifests.split(b'G12_XORG_SEALED\r\n')[0]+b'G12_XORG_SEALED\r\n'+f.PROMPT
        for n,(stage,s) in enumerate([('prompt',self.prompt), ('started',self.started),
                                     ('readiness',self.ready), ('setup',setup),
                                     ('manifests',self.manifests), ('dispatch',self.dispatch),
                                     ('pending',self.pending), ('ready',self.ok)],2):
            path = self.fixture(n,s)
            seal = v.digest(path/'snapshot.json')
            result = reader.verify(stage,path.name,seal,stage in v.ORDER)
            self.assertEqual(result['snapshot_sha256'],seal)
            self.assertNotIn(f.c.NONCE,json.dumps(result))
        return path, seal

    def test_complete_replay(self):
        reader = self.bind()
        path, seal = self.exercise(reader)
        manifest = v.digest(reader.anchor('manifests'))
        out = timeline.review(reader,path.name,seal,manifest)
        self.assertEqual((out['count'],out['cache']['pairs'],out['memory']['samples']),(9,1,2))
        with self.assertRaises(ValueError):
            timeline.review(reader,path.name,seal,v.sha(b'wrong'))
        with self.assertRaises(ValueError):
            reader.verify('ready',path.name,seal,True)
        with self.assertRaises(ValueError):
            binding.bind(**self.options)

    def test_unbound_and_foreign(self):
        for key,bad in [('supervisor_pid',19716),('supervisor_pid',None),
                        ('identity_sha256',f.b.OLD_ID),('binding_sha256',v.sha(b'no')),
                        ('initial_sha256',v.G11),('stat_sha256',v.sha(b'old')),
                        ('initial','../other'),('private',Path('relative'))]:
            with self.subTest(key=key),self.assertRaises(ValueError):
                binding.bind(**{**self.options,key:bad})
        self.assertFalse((self.private/'proof-00.json').exists())
        self.plan['runtime']='Native17'
        (self.root/'launch.json').write_bytes(binding.encoded(self.launch))
        with self.assertRaises(ValueError):
            self.bind()

    def test_predecessor_and_observer(self):
        for key, bad in [*((k, 'wrong') for k in v.G11_RECORD),
                         ('g11_snapshot_sha256', v.sha(b'wrong terminal')),
                         ('g11_start_stat_sha256', v.sha(b'wrong stat')),
                         ('g11_closed_utc', '2026-12-20T23:26:15Z'),
                         ('g11_server_tick', 24785661), ('g11_server_tick', 23062311), ('g11_server_tick', 28777576.0),
                         ('expected_guest_nonce', f.b.binding.PREVIOUS_NONCE),
                         ('identity', dict(self.launch['identity'], runner_pid=500002.0)),
                         ('schema', 'p1-g11-observation-loop-v1')]:
            with self.subTest(key=key), self.assertRaises(ValueError):
                (self.root/'launch.json').write_bytes(binding.encoded({**self.launch, key: bad}))
                self.bind()
        for key, bad in [('cow', True), ('installer_capable', True), ('disk', 'rw'),
                         ('ram_mib', 1536), ('argv_nul_bytes', 779.0), ('argv_nul_bytes', 773),
                         ('runtime_path', '/run/p0/p1-native17-physical-01/linux_direct16'),
                         ('sample', '/run/p0/p1-stock-gpu-g11-01/sample-g11'),
                         ('g02_initrd_sha256', v.sha(b'changed initrd'))]:
            with self.subTest(key=key), self.assertRaises(ValueError):
                plan = dict(self.plan, **{key: bad})
                record = dict(self.launch, expected_run=plan)
                (self.root/'launch.json').write_bytes(binding.encoded(record))
                self.bind()
        self.assertFalse((self.private/'proof-00.json').exists())

    def test_stale_roles_and_qualifying_start(self):
        for pid in (13241, 14339, 14346, 14402, 458, 1787, 1794, 1849, 18722, 20305, 20312, 20368, 9027, 10716, 10723, 10824):
            for role in ('runner_pid', 'server_pid'):
                with self.subTest(role=role), self.assertRaises(ValueError):
                    v.checked_plan(dict(self.binding, **{role: pid}))
            with self.assertRaises(ValueError):
                binding.bind(**dict(self.options, supervisor_pid=pid))
        plan = dict(self.binding, start_utc='2026-12-21T12:39:15Z',
                    runner_starttime=28777577, server_starttime=28777577)
        self.assertEqual(v.checked_plan(plan), plan)
        for key, bad in [('start_utc', '2026-12-21T12:39:14Z'),
                         ('runner_starttime', 24785661), ('runner_starttime', 28777576),
                         ('server_starttime', 28777576), ('http_port', 26416), ('http_port', 26417), ('http_port', 26418), ('http_port', 26419)]:
            with self.subTest(key=key), self.assertRaises(ValueError):
                v.checked_plan(dict(plan, **{key: bad}))

    def test_foreign_seals_never_bind(self):
        for value in ('5006e1f16284961f3c71bc80396c00c04869c507779041df25f20cf9eb801312',
                      '507489d03991c78d26452307e45125c7698c2d9495db49ffce10e453e20383f9',
                      '0e4265d31efd70bbae1c78ffae28b91d5465a3f2a42089c02828a6a3907e6f72',
                      v.sha(b'unpinned build'), *f.b.binding.OLD, None):
            for key in ('native18_sha256', 'launcher_sha256', 'argv_nul_sha256'):
                with self.subTest(key=key), self.assertRaises(ValueError):
                    v.checked_plan(dict(self.binding, **{key: value}))
        p = self.options['binding']
        p.write_bytes(f.b.binding.canonical(dict(self.binding, launcher_sha256=v.sha(b'foreign'))))
        with self.assertRaises(ValueError):
            binding.bind(**dict(self.options, binding_sha256=v.digest(p)))
        self.assertFalse((self.private/'reader.pins.json').exists())

    def test_changed_local_proofs(self):
        reader = self.bind()
        for path in (reader.index,self.pins,self.root/'observer.py',self.root/'launch.json',
                     self.root/'identity.json',self.first/'runner-start.stat.after',
                     self.first/'snapshot.json'):
            old=path.read_bytes()
            path.write_bytes(b'changed')
            with self.subTest(file=path.name),self.assertRaises(ValueError):
                v.Reader(self.pins,self.pin)
            path.write_bytes(old)
        with self.assertRaises(ValueError):
            v.Reader(self.pins,'0'*64)
        with self.assertRaises(ValueError):
            reader.verify('early','../x',self.pin)

    def test_missing_and_changed_anchors(self):
        reader=self.bind()
        p=self.fixture(2,self.ready)
        with self.assertRaises(ValueError):
            reader.verify('readiness',p.name,v.digest(p/'snapshot.json'),True)
        p=self.fixture(3,self.prompt)
        reader.verify('prompt',p.name,v.digest(p/'snapshot.json'),True)
        q=self.fixture(4,self.ready)
        obj = v.json_file(reader.anchor('prompt'))
        obj['supervisor_pid']=500007
        reader.anchor('prompt').write_bytes(binding.encoded(obj))
        with self.assertRaises(ValueError):
            reader.verify('readiness',q.name,v.digest(q/'snapshot.json'),True)

    def test_runtime_and_memory_rejections(self):
        good=group(1)+group(2)
        self.assertEqual(timeline.sequence(good,2)['pairs'],2)
        for old,new in ((b'final=0',b'final=1'),(b'results=1000',b'results=999'),
                        (b'lookups=0',b'lookups=1'),(b'misses=0',b'misses=0 misses=0'),
                        (b'overflow=0',b'overflow=1'),(b'progress ',b'unrelated '),
                        (b'elapsed-ns=198',b'elapsed-ns=99')):
            with self.assertRaises(ValueError):
                timeline.sequence(good.replace(old,new,1),2)
        for bad in (MEM.replace(b'500002', b'20418'),MEM[:-1],MEM.replace(b'18000030',b'18000200')):
            with self.assertRaises(ValueError):
                timeline.memory(bad,self.binding)

if __name__ == '__main__':
    unittest.main()
