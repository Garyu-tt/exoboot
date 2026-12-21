"""Synthetic archives only. No observation module is executed."""
from pathlib import Path
import json
import os
import unittest
from unittest.mock import patch
import bind_g07_reader as binding
import verify_physical_g07 as v
import g07_timeline_02 as timeline
import test_g07_proofs as f
import verify_g07_client_interval as clients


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
        identity = binding.encoded(dict(schema='p1-g07-http-identity-v1',**ident))
        self.cfg['observer_identity_sha256'] = v.sha(identity)
        (self.root/'identity.json').write_bytes(identity)
        self.wrapper = b'unit source, never executed'
        self.patch(patch.object(v,'OBSERVER',v.sha(self.wrapper)))
        (self.root/'observer.py').write_bytes(self.wrapper)
        self.plan = dict(sample=f.b.binding.SAMPLE,runtime='Native15',runtime_path=f.b.binding.RUNTIME,
                         argv_nul_bytes=773,argv_nul_sha256=v.ARGV,hosted_layout='installed1280',
                         installer_capable=False,cow=False,ram_mib=1280,instructions=12000000000,
                         calls=1650000,disk='ro',
                         g02_initrd_sha256='4b73e7e01cb10f5cb97404595df34eda785f2cd8ed673e85ed40cfae93b465b3')
        self.launch = dict(schema='p1-g07-observation-loop-v1',identity=ident,
                           identity_sha256=v.sha(identity),observer_sha256=v.OBSERVER,
                           base_url=f.b.BASE,g06_snapshot_sha256=v.G06,g06_closed_utc=f.b.G06_CLOSED,
                           expected_run=self.plan)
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
        setup = self.manifests.split(b'G07_XORG_SEALED\r\n')[0]+b'G07_XORG_SEALED\r\n'+f.PROMPT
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
                        ('initial_sha256',v.G06),('stat_sha256',v.sha(b'old')),
                        ('initial','../other'),('private',Path('relative'))]:
            with self.subTest(key=key),self.assertRaises(ValueError):
                binding.bind(**{**self.options,key:bad})
        self.assertFalse((self.private/'proof-00.json').exists())
        self.plan['runtime']='Native14'
        (self.root/'launch.json').write_bytes(binding.encoded(self.launch))
        with self.assertRaises(ValueError):
            self.bind()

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

    @unittest.skipUnless(os.environ.get('G07_PAYLOAD_DIR'), 'optional approved G07 source bytes')
    def test_actual_payload_echo_without_delivery(self):
        cmd = (Path(os.environ['G07_PAYLOAD_DIR'])/'clients.txt').read_bytes()
        from g07_interval_fixture import SERIAL
        serial = self.ok+cmd[:12]+b'\r\r\n'+cmd[12:-1]+b'\r\n'+clients.SEALS+SERIAL
        self.assertFalse(clients.clients(serial,self.ok,0)['xmessage_execution_verified'])
        with self.assertRaises(ValueError):
            clients.clients(serial.replace(f.c.NONCE.encode(),f.b.STALE[0]),self.ok,0)


if __name__ == '__main__':
    unittest.main()
