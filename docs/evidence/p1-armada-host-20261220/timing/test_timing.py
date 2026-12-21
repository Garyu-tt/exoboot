# SPDX-License-Identifier: GPL-3.0-or-later
"""Only synthetic presenter streams and fabricated timestamps."""
import hashlib
import io
import json
from pathlib import Path
import tempfile
import unittest

import summarize as s

HERE = Path(__file__).resolve().parent
OPEN = ('native-presenter open native=720x1280 guest=1280x720 rotation=90 '
        'vendor=test renderer=test cpu_upload=0 readback=0\n')
CONFIG = ('native-presenter capture=configured trigger=owner-api pid=42 rgba_bytes=3686400 '
          'physical_panel_observed=false performance_measurement=false\n')
REQUEST = 'native-presenter capture=requested after_frame=4\n'
COMPLETE = ('native-presenter capture=complete frame=5 resource=2 producer=11 consumer=11 '
            'files=frame.ppm,frame.json physical_panel_observed=false performance_measurement=false\n')
FAIL = 'native-presenter capture=failed stage=readback_gl code=1280\n'
PUBLISH_FAIL = 'native-presenter capture=failed stage=clock code=5\n'
ENABLE = 'native-presenter qualification_readback=1 bytes=3686400\n'
DISABLE = 'native-presenter qualification_readback=0 bytes=0\n'
CLOSE = 'native-presenter close frames=9 success=1 resource_frames=7 cursor_frames=1 clear_frames=1\n'


def fixture(mode='capture'):
    rows = [OPEN,'other subsystem\n']
    if mode!='qualification':
        rows.append(CONFIG)
    counts = [0,0,0]
    for n,start in enumerate((0,1000,1500,2000,3000,4000,6000,7000,9000),1):
        p = 2*n+1  # non-consecutive EGL counters are legitimate
        k,c,kind,cause = {1:(3,4,'clear','reset'), 2:(1,0,'resource','scanout'),
                          3:(2,2,'cursor','cursor')}.get(n,(1,1,'resource','flush'))
        counts[k-1] += 1
        rb = int(n==5)
        cap = int(rb and mode!='qualification')
        if rb:
            rows.append(REQUEST if cap else ENABLE)
            if mode=='gl': rows.append(FAIL)
        legacy = rb if mode!='gl' else 0
        lead = f'frame={n} producer={p} consumer={p}'
        rows.append(f'native-presenter {lead} resource={0 if n==1 else 2} cursor=0 readback={legacy} '
                    f'kind={kind} cause={cause} resource_frames={counts[0]} '
                    f'cursor_frames={counts[1]} clear_frames={counts[2]}\n')
        if cap and mode!='gl':
            rows.append(PUBLISH_FAIL if mode=='publish' else COMPLETE)
        active = int(n!=8)
        stamps = [active*((start+offset)*1000) for offset in (0,10,20,21,30,60)]
        row = (f'present-timing version=1 {lead} kind={k} cause={c} readback={rb} '
               f'capture={cap} clock={active} ')
        rows.append(row+' '.join(f'{key}={value}' for key,value in zip(s.TIME.split(),stamps))+'\n')
        if rb and not cap: rows.append(DISABLE)
    rows.append(CLOSE)
    return ''.join(rows)


def run(text,*args):
    return s.summarize(io.BytesIO(text.encode()),*args)


class Timing(unittest.TestCase):
    def test_rate_and_latencies(self):
        for mode in ('capture','gl','publish','qualification'):
            r = run(fixture(mode))
            self.assertEqual(r['included'],dict(clear=1,cursor=1,resource=5))
            self.assertEqual(r['clock_faults'],1)
            self.assertEqual(r['readback_attempts'],1)
            self.assertEqual(r['capture_attempts'],int(mode!='qualification'))
            self.assertEqual(r['resource_swaps_per_second'],666.666667)
            self.assertEqual(r['resource_gap_ns'],dict(n=2,p50=1000000,p95=2000000,p99=2000000))
            for field,value in zip(s.STAGES,(10000,10000,9000,30000,60000)):
                self.assertEqual(r['latency_ns']['resource'][field],dict(n=5,p50=value,p95=value,p99=value))
            self.assertFalse(r['input_to_photon_measured'] or r['application_fps_measured'])

    def test_windows(self):
        text = fixture()
        self.assertEqual(run(text,2,4)['resource_swaps_per_second'],1000)
        self.assertIsNone(run(text,4,6)['resource_swaps_per_second'])
        self.assertIsNone(run(text,7,9)['resource_swaps_per_second'])
        self.assertIsNone(run(text,5,5)['latency_ns']['resource']['swap']['p50'])
        for bounds in ((0,1),(4,1),(1,10),(10,10)):
            with self.assertRaises(ValueError): run(text,*bounds)
        self.assertEqual(s.distribution(range(100,0,-1)),dict(n=100,p50=50,p95=95,p99=99))

    def test_complete_order_required(self):
        text = fixture()
        rows = text.splitlines(keepends=True)
        for i,row in enumerate(rows):
            if row.startswith(('native-presenter','present-timing')):
                for variant in ('',row+row):
                    with self.subTest(i=i,duplicate=bool(variant)), self.assertRaises(ValueError):
                        run(''.join(rows[:i]+[variant]+rows[i+1:]))
        for bad in (text[:-1], text+CLOSE, text.replace('success=1','success=0'),
                    text.replace('frame=8 ','frame=9 '),text.replace('producer=7 ','producer=5 '),
                    text.replace('consumer=7 ','consumer=6 '),text.replace('consumer=5 ','consumer=8 ')):
            with self.assertRaises(ValueError): run(bad)

    def test_numeric_and_identity(self):
        changes = [('version=1 frame=3','version=1 frame=4'),('version=1','version=2'),
                   ('kind=3 cause=4','kind=1 cause=4'),('kind=1 cause=1','kind=1 cause=0'),
                   ('producer=5 consumer=5 kind','producer=5 consumer=6 kind'),
                   ('resource_frames=1','resource_frames=2'),('readback=1 capture=1','readback=0 capture=1'),
                   ('capture=1 clock','capture=0 clock'),('capture=0 clock=0','capture=0 clock=1'),
                   ('clock=0 enter_ns=0','clock=0 enter_ns=1'),('clock=1','clock=2'),
                   ('clock=1','clock=1 clock=1'),('fence_begin_ns=10000','fence_begin_ns=30000'),
                   ('enter_ns=1000000','enter_ns=100'),('producer=3','producer=03'),
                   ('enter_ns=0','enter_ns=18446744073709551616'),
                   ('requested after_frame=4','requested after_frame=3'),
                   ('capture=complete frame=5','capture=complete frame=6')]
        text = fixture()
        for before,after in changes:
            self.assertIn(before,text)
            with self.subTest(change=before), self.assertRaises(ValueError):
                run(text.replace(before,after,1))

    def test_failed_attempt_cannot_be_hidden(self):
        text = fixture('gl')
        for bad in [text.replace(FAIL,''),text.replace('readback=1 capture=1','readback=0 capture=0'),
                    text.replace('resource=2 cursor=0 readback=0','resource=2 cursor=0 readback=1')]:
            with self.assertRaises(ValueError): run(bad)
        with self.assertRaises(ValueError): run(fixture('qualification').replace(ENABLE,''))

    def test_digest(self):
        with tempfile.TemporaryDirectory(dir=HERE) as tmp:
            path = Path(tmp)/'synthetic.log'
            raw = fixture().encode()
            path.write_bytes(raw)
            sha = hashlib.sha256(raw).hexdigest()
            self.assertEqual(s.verify(path,digest=sha)['stream_sha256'],sha)
            with self.assertRaises(ValueError): s.verify(path,digest='0'*64)


if __name__ == '__main__':
    unittest.main()
