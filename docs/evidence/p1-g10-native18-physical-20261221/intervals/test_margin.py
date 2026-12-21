#!/usr/bin/env python3
"""Public scalar regressions and synthetic tests of the optional cross-check."""
import json
from pathlib import Path
import sys
import unittest

HERE = Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import margin as m


def example():
    body = b''
    for i in (1,2):
        fields = f'final={i-1} retired={20*i} calls={i}'
        body += (f'runtime-stats {fields} clock-valid=1 elapsed-ns={1000300*i} '
                 'counter-overflow=0 accounting-fault=0\n'
                 f'fixed-cache-stats version=2 {fields} overflow=0\n').encode()
        if i==1:
            body += (b'native-presenter frame=1 producer=1 consumer=1 resource=4 cursor=5 '
                     b'readback=0 kind=resource cause=flush\n')
    return body


class Tests(unittest.TestCase):
    def setUp(self):
        self.raw = m.load(HERE/'cuts.csv',798,m.SAMPLES)
        self.rows = m.decode(self.raw)

    def test_numeric(self):
        result = m.calculate(self.rows)
        self.assertEqual(result['first_flush_after_client']['new_primary'],
                         [[1760863110,221805,3580080],[1776868669,224112,3613187]])
        self.assertEqual(result['early_poll_window_sum'], [280135327,34792,601174])
        self.assertEqual(result['first_flush_to_disable'],
                         [[64039475,11004,133770],[80049403,13671,166919]])
        self.assertEqual(result, json.loads((HERE/'result.json').read_bytes()))

    def test_corners(self):
        result = m.calculate(self.rows)
        for key, ends in [('first_flush_after_client',(993,994)),('last_flush_after_client',(1001,1002))]:
            for anchor, start in [('new_primary',(772,773)), ('cursor',(754,755)),
                                  ('post_client_cut',(951,)), ('ready_cut',(780,))]:
                values = [[self.rows[j][k]-self.rows[i][k] for k in range(3)]
                          for i in start for j in ends]
                self.assertEqual(result[key][anchor], [[op(col) for col in zip(*values)] for op in (min,max)])

    def test_bad_samples(self):
        for bad in [self.raw[:-1],self.raw.replace(b'442,',b'441,'),
                    self.raw.replace(b'438211',b'4382129'),self.raw.replace(b'6034888564',b'1'),
                    self.raw.replace(b'1001058,',b'01001058,'),self.raw+b'\n']:
            with self.assertRaises(ValueError):
                m.decode(bad)
        with self.assertRaises(ValueError):
            m.load(HERE/'cuts.csv',798,m.TERMINAL)

    def test_optional_check(self):
        args = ({1:(20,1,1),2:(40,2,2)},{1:(1,'resource','flush',4,5)},(2,1,40,2))
        src = example()
        m.check_stream(src,*args)
        for a,b in [(b'readback=0',b'readback=1'),(b'consumer=1',b'consumer=2'),
                    (b'cause=flush',b'cause=scanout'),(b'clock-valid=1',b'clock-valid=0'),
                    (b'final=0',b'final=1'),(b'elapsed-ns=1000300',b'elapsed-ns=1500001'),
                    (b'overflow=0',b'overflow=1'),(b'calls=1',b'calls=2'),
                    (b'retired=40',b'retired=12')]:
            with self.assertRaises(ValueError):
                m.check_stream(src.replace(a,b,1),*args)


if __name__ == '__main__':
    unittest.main()
