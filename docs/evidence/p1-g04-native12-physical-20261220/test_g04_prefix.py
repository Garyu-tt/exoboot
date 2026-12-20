"""Negative checks against the early Native12 snapshot and the G03 first prompt."""
import json
import os
from pathlib import Path
import tempfile
import unittest

import verify_g04_prefix as v


class Prefix(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.early=Path(os.environ['G04_EARLY'])
        cls.log=(cls.early/'runner.log').read_bytes()
        g03=Path(os.environ['G03_CLOSED_SERIAL']).read_bytes()
        if v.digest(g03)!='fef469b304c08a2718d3654af7549b51835b92f0257497f70bb75e05ca452ce5':
            raise ValueError('historical fixture')
        cls.prompt=g03[:g03.index(v.PROMPT)+len(v.PROMPT)+4]

    def test_driver(self):
        self.assertTrue(v.first_prompt(self.prompt)['driver_pass'])
        for src,replacement in [(b'P1GPU-BEGIN:',b'x'),(b'P1GPU-END:',b'echo P1GPU-END:'),
                                (b'advertised-virgl=1',b'advertised-virgl=0'),(b'render-node=1',b'render-node=0'),
                                (b'stage=gpu-insmod exit=0',b'stage=gpu-insmod exit=1'),
                                (b'virtio-mmio.1/virtio1 driver=',b'virtio-mmio.0/virtio1 driver='),
                                (b'connected\r\n',b'disconnected\r\n'),
                                (b'P1GPU-DRIVER-PASS:',b'echo P1GPU-DRIVER-PASS:')]:
            with self.subTest(field=src), self.assertRaises(ValueError):
                v.first_prompt(self.prompt.replace(src,replacement))
        for broken in (self.prompt+b'echo',self.prompt+self.prompt,self.prompt[:-1]):
            with self.assertRaises(ValueError):
                v.first_prompt(broken)

    def test_real_prefix(self):
        self.assertEqual(v.verify(self.early)['runtime']['retired'],112053072)
        with self.assertRaises(ValueError):
            v.verify(self.early,True)

    def test_runtime_changes(self):
        for old,new in [(b'accounting-fault=0',b'accounting-fault=1'),
                        (b'counter-overflow=0',b'counter-overflow=1'),
                        (b'profile=16',b'profile=15'),(b'pid=6359',b'pid=6360'),
                        (b'overlay-cap=0',b'overlay-cap=1'),
                        (b'retired=8003579',b'retired=90000000')]:
            with self.subTest(field=old), self.assertRaises(ValueError):
                v.progress(self.log.replace(old,new))
        with self.assertRaises(ValueError):
            v.progress(self.log+b'\nstop=unexpected\n')

    def test_snapshot_identity(self):
        with tempfile.TemporaryDirectory() as tmp:
            d=Path(tmp)
            for p in self.early.iterdir():
                if p.is_file():
                    (d/p.name).write_bytes(p.read_bytes())
            self.assertEqual(v.verify(d),v.verify(self.early))
            for name in ('runner-pid.after','host-boot-id.before','runner-start.stat.before',
                         'start.utc.after','serial.log','runner.log','memory-samples.tsv'):
                path=d/name
                old=path.read_bytes()
                path.write_bytes(b'0'+old)
                with self.subTest(name=name), self.assertRaises(ValueError):
                    v.verify(d)
                path.write_bytes(old)
            f=d/'snapshot.json'
            rec=json.loads(f.read_bytes())
            rec['identity']['runner_starttime']+=1
            f.write_text(json.dumps(rec))
            with self.assertRaises(ValueError):
                v.verify(d)


if __name__=='__main__':
    unittest.main()
