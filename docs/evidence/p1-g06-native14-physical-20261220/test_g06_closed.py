"""Offline G06 closure controls. No capture, raw log output or archive changes."""
from copy import deepcopy
import hashlib
import json
import os
from pathlib import Path
import unittest
from unittest.mock import patch

import verify_g06_closed as v


class Protocol(unittest.TestCase):
    def test_protocol_without_snapshot(self):
        for raw in (b'', v.boot.PROMPT, b'-'*v.BOUNDARIES['pending'],
                    b'\r\nG02_STATUS_READY\r\n'+v.boot.PROMPT):
            with self.assertRaises(ValueError):
                v.serial(raw)
        self.assertEqual((v.boot.stamp(v.END)-v.boot.stamp(v.START)).total_seconds(), 9108)
        self.assertEqual(v.TERMINAL['raw-status'], b'3\n')
        self.assertEqual(len(v.FINAL), 3)
        self.assertFalse(json.loads(v.TERMINAL['completion.json'])['panel_claimed'])

    def test_owner_or_sampling_loss(self):
        first = b'uptime pid starttime MemFree_KiB CmaFree_KiB VmRSS_KiB VmHWM_KiB\n'
        def make(n):
            return f'{v.TICK//100 + n*30}.02 {v.RUNNER} {v.TICK} 500 100 200 240\n'.encode()
        raw = first+b''.join(make(n) for n in range(304))
        self.assertEqual(v.memory(raw)['samples'], 304)
        for bad in (raw[:-1], raw.replace(make(1),make(2)), raw+make(304),
                    raw.replace(b'500 100',b'100 500',1), raw.replace(b'200 240', b'300 240',1)):
            with self.assertRaises(ValueError):
                v.memory(bad)

    def test_bounds_without_snapshot(self):
        with self.assertRaises(ValueError):
            v.verify(Path(__file__).parent)
        with self.assertRaises(ValueError):
            v.memory(b'')
        with self.assertRaises(ValueError):
            v.runner(b'')
        with self.assertRaises(ValueError):
            v.exchanges([], {k:n for k,(n,_) in v.FINAL.items()}, True, '', '')


@unittest.skipUnless(os.environ.get('G06_ARCHIVE'), 'requires the offline G06 observation archive')
class Archive(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.root = Path(os.environ['G06_ARCHIVE'])
        cls.end = cls.root/v.LAST
        cls.finals = {k:v.read(cls.end/k, limit) for k,(limit,_) in v.FINAL.items()}
        cls.runner = cls.finals['runner.log']
        cls.rows = cls.runner.decode('ascii').splitlines()

    def test_all_prefixes(self):
        config = Path(os.environ['G06_CONFIG']) if os.environ.get('G06_CONFIG') else None
        result = v.verify(self.root, config)
        self.assertEqual(result['terminal_snapshot_sha256'], v.SNAPSHOT)
        self.assertEqual(result['terminal_requests_sha256'], v.REQUESTS)
        self.assertEqual(result['wall_interval_seconds'], 9108)
        self.assertEqual(result['serial']['status_responses'], 1)
        self.assertFalse(result['serial']['client_dispatch_marker'])
        self.assertEqual(result['runner']['paired_runtime_and_fixed_samples'], 661)
        self.assertEqual(result['runner']['final_runtime']['retired'], 5286739919)
        self.assertEqual(result['runner']['final_runtime']['calls'], 657313)
        self.assertEqual(result['runner']['final_fixed']['emit_success'], 883765686)
        self.assertFalse(result['runner']['capture_request_logged'])
        self.assertEqual((result['observations'], result['preceding_prefixes']), (14,13))
        self.assertEqual((result['recorded_requests'], result['ranges_observing_growth']), (359,2))
        r = result['runner']
        self.assertEqual((r['rip'],r['fingerprint_sha256']), (v.RIP,v.CODE))
        self.assertEqual((r['resource_frames'],r['clear_frames'],r['readbacks']), (1816,3,0))
        self.assertEqual(r['gpu_close']['rejected'],0)
        self.assertEqual(result['memory']['samples'],304)
        self.assertFalse(any(result[k] for k in result if k.endswith('_verified')))
        self.assertFalse(result['serial']['ready_marker'])
        text = json.dumps(result)
        for private in ('X.Org', '/run/', '/dev/', 'XAUTH', 'MIT-MAGIC', 'G02_STATUS', 'http://'):
            self.assertNotIn(private, text)

    def test_pending_changes(self):
        data = self.finals['serial.log']
        self.assertEqual(v.serial(data)['status_responses'], 1)
        for bad in (data[:-1], data.replace(b'\r\nG02_STATUS_BEGIN\r\n', b'\r\nG02_STATUS_READY\r\n'),
                    data.replace(b'\r\nG02_STATUS_END\r\n', b'\r\nG02_STATUS_BAD\r\n'),
                    data.replace(b'\r\nG02_STATUS_END', b'\r\nG02_XORG_CLIENT_DISPATCHED'),
                    data+b'\r\n', data.replace(b'\r\nG06_XORG_SEALED', b'\r\nG05_XORG_SEALED')):
            with self.assertRaises(ValueError):
                v.serial(bad)

    def test_presenter_changes(self):
        for old, new in [(b'cause=scanout', b'cause=flush'),
                         (b'cause=disable', b'cause=reset'),
                         (b'readback=0 kind=resource', b'readback=1 kind=resource'),
                         (b'import resource=2', b'import resource=1'),
                         (b'frame=6 producer=6', b'frame=6 producer=5'),
                         (b'gpu-virgl api=gl', b'gpu-virgl api=xx'),
                         (b'kind=resource', b'kind=cursor')]:
            with self.assertRaises(ValueError):
                v.runner(self.runner.replace(old, new, 1))

    def test_terminal_changes(self):
        final = dict(emit_success=883765686)
        records = self.rows[-10:]
        v.terminal(records, final)
        for i, original, changed in [(0,v.RIP,'0'*16), (0,'opcode=64','opcode=0'), (1,v.CODE,'0'*64),
                                     (1,'complete=1','complete=0'), (3,'cause=reset','cause=flush'),
                                     (5,'rejected=0','rejected=1'), (5,'backend-failures=0','backend-failures=1'),
                                     (6,'failed','complete'), (7,'success=1','success=0'),
                                     (8,'written=0','written=1'), (9,'883765686','883765685')]:
            bad = records.copy()
            bad[i] = bad[i].replace(original,changed)
            with self.assertRaises(ValueError):
                v.terminal(bad, final)
        with self.assertRaises(ValueError):
            v.terminal(records+[records[0]], final)

    def test_runtime_changes(self):
        i = next(i for i,s in enumerate(self.rows) if s.startswith('progress '))
        p,r,f = self.rows[i:i+3]
        v.sample(r,f,{},p,0)
        for rr,ff in [(r.replace('status=6','status=5'),f), (r.replace('clock-valid=1','clock-valid=0'),f),
                      (r.replace('counter-overflow=0','counter-overflow=1'), f),
                      (r,f.replace('overflow=0','overflow=1')), (r,f.replace('calls=', 'calls=1')),
                      (r,f.replace('misses=', 'misses=1')), (r,f+' overflow=0')]:
            with self.assertRaises(ValueError):
                v.sample(rr,ff,{},p,0)
        for tag in [b'native syncs=10000 ', b'native-presenter frame=1 ', b'progress retired=']:
            with self.assertRaises(ValueError):
                v.runner(self.runner.replace(tag,b'bad ',1))
        with self.assertRaises(ValueError):
            v.runner(self.runner[:-1])

    def test_log_and_owner_seals(self):
        for name in ('runner.log','memory-samples.tsv','serial.log','runner-pid.after','raw-status.after',
                     'completion.json','end.utc','runner-start.stat.before','requests.json','snapshot.json'):
            def altered(path, cap):
                data = v.boot.read(path, cap)
                return b'!'+data[1:] if path.name == name else data
            with patch.object(v, 'read', altered), self.assertRaises(ValueError):
                v.checkpoint(self.end,self.finals,{},hashlib.sha256())
        for key in ('END', 'FINISHED', 'OBSERVED', 'SNAPSHOT', 'REQUESTS'):
            with patch.object(v, key, 'bad'), self.assertRaises(ValueError):
                v.checkpoint(self.end,self.finals,{},hashlib.sha256())
        prior = dict(finish='', **{'runner.log':len(self.runner)})
        with self.assertRaises(ValueError):
            v.checkpoint(self.end,self.finals,prior,hashlib.sha256())
        for replacement in [b' 20419 19505301 ', b' 20418 19505302 ']:
            with self.assertRaises(ValueError):
                v.memory(self.finals['memory-samples.tsv'].replace(b' 20418 19505301 ',replacement,1))

    def test_request_history(self):
        req = v.stats.parse(v.read(self.end/'requests.json',65536))
        sizes = {k:limit for k,(limit,_) in v.FINAL.items()}
        for k,value in [('status',404), ('requested_range',[1,4]), ('method','HEAD'), ('requested_utc','')]:
            changed = deepcopy(req)
            changed[1][k] = value
            with self.assertRaises(ValueError):
                v.exchanges(changed,sizes,True,v.OBSERVED,v.FINISHED)
        with patch.object(v,'CHAIN','0'*64), self.assertRaises(ValueError):
            v.verify(self.root)

    @unittest.skipUnless(os.environ.get('G06_CONFIG'), 'optional independent manifests configuration')
    def test_changed_anchor_config(self):
        with patch.object(v, 'CONFIG', '0'*64), self.assertRaises(ValueError):
            v.verify(self.root, Path(os.environ['G06_CONFIG']))


if __name__ == '__main__':
    unittest.main()
