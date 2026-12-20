"""Offline G07 closure controls. No capture, raw log output or archive changes."""
from copy import deepcopy
import hashlib
import json
import os
from pathlib import Path
import unittest
from unittest.mock import patch

import verify_g07_closed as v


class Protocol(unittest.TestCase):
    def test_protocol_without_snapshot(self):
        for raw in (b'', v.boot.PROMPT, b'-'*v.BOUNDARIES['pending'],
                    b'\r\nG02_STATUS_READY\r\n'+v.boot.PROMPT):
            with self.assertRaises(ValueError):
                v.serial(raw)
        self.assertEqual((v.boot.stamp(v.END)-v.boot.stamp(v.START)).total_seconds(), 10175)
        self.assertEqual(v.TERMINAL['raw-status'], b'3\n')
        self.assertEqual(len(v.FINAL), 3)
        self.assertFalse(json.loads(v.TERMINAL['completion.json'])['panel_claimed'])

    def test_owner_or_sampling_loss(self):
        first = b'uptime pid starttime MemFree_KiB CmaFree_KiB VmRSS_KiB VmHWM_KiB\n'
        test_id = dict(runner_pid=777, runner_starttime=12301)
        def make(n):
            return f'{123 + n*30}.02 777 12301 500 100 200 240\n'.encode()
        raw = first+b''.join(make(n) for n in range(340))
        self.assertEqual(v.memory(raw, test_id)['samples'], 340)
        for bad in (raw[:-1], raw.replace(make(1),make(2)), raw+make(340),
                    raw.replace(b'500 100',b'100 500',1), raw.replace(b'200 240', b'300 240',1)):
            with self.assertRaises(ValueError):
                v.memory(bad, test_id)

    def test_bounds_without_snapshot(self):
        with self.assertRaises(ValueError):
            v.verify(Path(__file__).parent)
        with self.assertRaises(ValueError):
            v.memory(b'', {})
        with self.assertRaises(ValueError):
            v.runner(b'', 1)
        with self.assertRaises(ValueError):
            v.exchanges([], {k:n for k,(n,_) in v.FINAL.items()}, True, '', '')

    def test_public_transition(self):
        report = json.loads(Path(__file__).with_name('g07-closure.json').read_bytes())
        middle = report['intermediate_stop']
        self.assertEqual(middle['snapshot_sha256'], v.INTERIM)
        self.assertTrue(report['terminal_checkpoint'])
        self.assertFalse(middle['terminal_checkpoint'])
        self.assertEqual(middle['completion_head_status'], 404)
        self.assertTrue(middle['logs_identical_to_terminal'])
        self.assertEqual(middle['raw_status'], report['raw_status'])
        self.assertEqual(middle['end_utc'], report['end_utc'])
        self.assertTrue(v.boot.stamp(v.END) < v.boot.stamp(v.INTERIM_START) <
                        v.boot.stamp(v.INTERIM_END) < v.boot.stamp(v.OBSERVED) < v.boot.stamp(v.FINISHED))
        self.assertEqual(v.receipts(False, False), {})
        self.assertEqual(set(v.receipts(False, True)), {'raw-status', 'end.utc'})
        self.assertEqual(v.receipts(True, False), v.TERMINAL)
        with self.assertRaises(ValueError):
            v.receipts(True, True)
        self.assertEqual(report['milestone_snapshot_sha256']['pending'], v.PENDING)
        self.assertEqual(report['recorded_requests'], 62*25+27+34)
        self.assertEqual(report['runner']['paired_runtime_and_fixed_samples'], 729)
        self.assertEqual(report['memory']['samples'], 340)
        self.assertFalse(report['xorg_ready_verified'])
        for key, data in v.TERMINAL.items():
            self.assertEqual(report['terminal_receipts'][key],
                             dict(size=len(data), sha256=v.digest(data)))


@unittest.skipUnless(os.environ.get('G07_ARCHIVE'), 'requires the offline G07 observation archive')
class Archive(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.root = Path(os.environ['G07_ARCHIVE'])
        cls.end = cls.root/v.LAST
        cls.finals = {k:v.read(cls.end/k, limit) for k,(limit,_) in v.FINAL.items()}
        cls.runner = cls.finals['runner.log']
        cls.rows = cls.runner.decode('ascii').splitlines()
        cls.identity = json.loads((cls.end/'snapshot.json').read_bytes())['identity']
        cls.pid = cls.identity['runner_pid']
        cls.prior = dict(finish=v.INTERIM_END, **{k:len(b) for k,b in cls.finals.items()})

    def test_all_prefixes(self):
        config = Path(os.environ['G07_CONFIG']) if os.environ.get('G07_CONFIG') else None
        result = v.verify(self.root, config)
        published = Path(__file__).with_name('g07-closure.json').read_bytes()
        self.assertEqual(v.digest((json.dumps(result, indent=2, sort_keys=True)+'\n').encode()),
                         v.digest(published))
        self.assertEqual(result['terminal_snapshot_sha256'], v.SNAPSHOT)
        self.assertEqual(result['terminal_requests_sha256'], v.REQUESTS)
        self.assertEqual(result['wall_interval_seconds'], 10175)
        self.assertEqual(result['serial']['status_responses'], 3)
        self.assertFalse(result['serial']['client_dispatch_marker'])
        self.assertEqual(result['runner']['paired_runtime_and_fixed_samples'], 729)
        self.assertEqual(result['runner']['final_runtime']['retired'], 5831241971)
        self.assertEqual(result['runner']['final_runtime']['calls'], 723414)
        self.assertEqual(result['runner']['final_fixed']['emit_success'], 1007294290)
        self.assertFalse(result['runner']['capture_request_logged'])
        self.assertEqual((result['observations'], result['preceding_prefixes']), (64,63))
        self.assertEqual((result['recorded_requests'], result['ranges_observing_growth']), (1611,6))
        r = result['runner']
        self.assertEqual((r['rip'],r['fingerprint_sha256']), (v.RIP,v.CODE))
        self.assertEqual((r['resource_frames'],r['clear_frames'],r['readbacks']), (1596,3,0))
        self.assertEqual(r['gpu_close']['rejected'],0)
        self.assertEqual(result['memory']['samples'],340)
        self.assertFalse(any(result[k] for k in result if k.endswith('_verified')))
        self.assertFalse(result['serial']['ready_marker'])
        text = json.dumps(result)
        for private in ('X.Org', '/run/', '/dev/', 'XAUTH', 'MIT-MAGIC', 'G02_STATUS', 'http://'):
            self.assertNotIn(private, text)

    def test_pending_changes(self):
        data = self.finals['serial.log']
        self.assertEqual(v.serial(data)['status_responses'], 3)
        for bad in (data[:-1], data.replace(b'\r\nG02_STATUS_BEGIN\r\n', b'\r\nG02_STATUS_READY\r\n'),
                    data.replace(b'\r\nG02_STATUS_END\r\n', b'\r\nG02_STATUS_BAD\r\n'),
                    data.replace(b'\r\nG02_STATUS_END', b'\r\nG02_XORG_CLIENT_DISPATCHED'),
                    data+b'\r\n', data.replace(b'\r\nG07_XORG_SEALED', b'\r\nG05_XORG_SEALED')):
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
                v.runner(self.runner.replace(old, new, 1), self.pid)

    def test_terminal_changes(self):
        final = dict(emit_success=1007294290)
        records = self.rows[-10:]
        v.terminal(records, final)
        for i, original, changed in [(0,v.RIP,'0'*16), (0,'opcode=f','opcode=0'), (1,v.CODE,'0'*64),
                                     (1,'complete=1','complete=0'), (3,'cause=reset','cause=flush'),
                                     (5,'rejected=0','rejected=1'), (5,'backend-failures=0','backend-failures=1'),
                                     (6,'failed','complete'), (7,'success=1','success=0'),
                                     (8,'written=0','written=1'), (9,'1007294290','1007294289')]:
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
                v.runner(self.runner.replace(tag,b'bad ',1), self.pid)
        with self.assertRaises(ValueError):
            v.runner(self.runner[:-1], self.pid)

    def test_log_and_owner_seals(self):
        for name in ('runner.log','memory-samples.tsv','serial.log','runner-pid.after','raw-status.after',
                     'completion.json','end.utc','runner-start.stat.before','requests.json','snapshot.json'):
            def altered(path, cap):
                data = v.boot.read(path, cap)
                return b'!'+data[1:] if path.name == name else data
            with patch.object(v, 'read', altered), self.assertRaises(ValueError):
                v.checkpoint(self.end,self.finals,self.prior,hashlib.sha256(),self.identity)
        for key in ('END', 'FINISHED', 'OBSERVED', 'SNAPSHOT', 'REQUESTS'):
            with patch.object(v, key, 'bad'), self.assertRaises(ValueError):
                v.checkpoint(self.end,self.finals,self.prior,hashlib.sha256(),self.identity)
        prior = dict(finish='', **{'runner.log':len(self.runner)})
        with self.assertRaises(ValueError):
            v.checkpoint(self.end,self.finals,prior,hashlib.sha256(),self.identity)
        for key in ('runner_pid','runner_starttime'):
            wrong = dict(self.identity)
            wrong[key] += 1
            with self.assertRaises(ValueError):
                v.memory(self.finals['memory-samples.tsv'],wrong)

    def test_intermediate_stop(self):
        middle = self.root/v.TRANSITION
        first = v.checkpoint(middle, self.finals, {}, hashlib.sha256(), self.identity)
        self.assertEqual(first[1:], (0,27,v.INTERIM,v.INTERIM_REQUESTS))
        last = v.checkpoint(self.end, self.finals, first[0], hashlib.sha256(), self.identity)
        self.assertEqual(last[1:], (0,34,v.SNAPSHOT,v.REQUESTS))
        # Never skip the intermediate checkpoint or accept it as a complete closure.
        with self.assertRaises(ValueError):
            v.checkpoint(self.end,self.finals,{},hashlib.sha256(),self.identity)
        for k in v.FINAL:
            before = dict(first[0])
            before[k] -= 1
            with self.assertRaises(ValueError):
                v.checkpoint(self.end,self.finals,before,hashlib.sha256(),self.identity)
        for name in ('raw-status','end.utc','snapshot.json','requests.json','runner.log'):
            def altered(path, cap):
                data = v.boot.read(path, cap)
                return b'!'+data[1:] if path.name == name else data
            with patch.object(v, 'read', altered), self.assertRaises(ValueError):
                v.checkpoint(middle,self.finals,{},hashlib.sha256(),self.identity)
        reqs = v.stats.parse(v.read(middle/'requests.json',65536))
        for mode in ('early','complete','missing','false-success'):
            altered = deepcopy(reqs)
            if mode == 'missing':
                altered.pop(next(i for i,r in enumerate(altered) if r['name']=='end.utc'))
            if mode == 'false-success':
                next(r for r in altered if r['name']=='completion.json')['status'] = 200
            with self.assertRaises(ValueError):
                v.exchanges(altered,self.prior,mode=='complete',v.INTERIM_START,v.INTERIM_END,
                            interim=mode not in ('early','complete'))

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

    @unittest.skipUnless(os.environ.get('G07_CONFIG'), 'optional independent manifests configuration')
    def test_changed_anchor_config(self):
        with patch.object(v, 'CONFIG', '0'*64), self.assertRaises(ValueError):
            v.verify(self.root, Path(os.environ['G07_CONFIG']))


if __name__ == '__main__':
    unittest.main()
