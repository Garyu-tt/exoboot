"""Offline G04 closure controls. No capture, raw log output or archive changes."""
from copy import deepcopy
import hashlib
import json
import os
from pathlib import Path
import unittest
from unittest.mock import patch

import verify_g04_closed as v


class Protocol(unittest.TestCase):
    def test_exact_status_tail(self):
        # The real pending prefix is tested independently below.
        with patch.object(v, 'digest', return_value=v.PENDING), patch.object(v.xorg, 'transcript', return_value=1):
            prefix = b'-'*71765
            self.assertFalse(v.serial(prefix+v.DRM)['ready_marker'])
            for tail in [b'', v.DRM[:-1], v.DRM+b'\n', v.DRM*2, v.DRM.replace(b'1205',b'1201'),
                         v.DRM.replace(b'109',b'207'), b'echo '+v.DRM]:
                with self.assertRaises(ValueError):
                    v.serial(prefix+tail)

    def test_bounds_without_snapshot(self):
        with self.assertRaises(ValueError):
            v.verify(Path(__file__).parent)
        with self.assertRaises(ValueError):
            v.memory(b'')
        with self.assertRaises(ValueError):
            v.runner(b'')
        with self.assertRaises(ValueError):
            v.exchanges([], {k:n for k,(n,_) in v.FINAL.items()}, True, '', '')


@unittest.skipUnless(os.environ.get('G04_ARCHIVE'), 'requires the offline G04 observation archive')
class Archive(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.root = Path(os.environ['G04_ARCHIVE'])
        cls.end = cls.root/v.LAST
        cls.finals = {k:v.read(cls.end/k, limit) for k,(limit,_) in v.FINAL.items()}
        cls.runner = cls.finals['runner.log']
        cls.rows = cls.runner.decode('ascii').splitlines()

    def test_all_prefixes(self):
        result = v.verify(self.root)
        self.assertEqual((result['observations'], result['preceding_prefixes']), (53,52))
        self.assertEqual((result['recorded_requests'], result['ranges_observing_growth']), (1334,8))
        r = result['runner']
        self.assertEqual((r['rip'],r['fingerprint_sha256']), (v.RIP,v.CODE))
        self.assertEqual((r['resource_frames'],r['clear_frames'],r['readbacks']), (1629,3,0))
        self.assertEqual(r['gpu_close']['rejected'],1)
        self.assertEqual(result['memory']['samples'],314)
        self.assertFalse(any(result[k] for k in result if k.endswith('_verified')))
        self.assertFalse(result['serial']['ready_marker'])
        text = json.dumps(result)
        for private in ('X.Org', '/run/', '/dev/', 'XAUTH', 'MIT-MAGIC', 'G02_STATUS', 'http://'):
            self.assertNotIn(private, text)

    def test_terminal_changes(self):
        final = dict(emit_success=923070272)
        records = self.rows[-10:]
        v.terminal(records, final)
        for i, original, changed in [(0,v.RIP,'0'*16), (0,'opcode=f','opcode=0'), (1,v.CODE,'0'*64),
                                     (1,'complete=1','complete=0'), (3,'cause=reset','cause=flush'),
                                     (5,'rejected=1','rejected=0'), (5,'backend-failures=0','backend-failures=1'),
                                     (6,'failed','complete'), (7,'success=1','success=0'),
                                     (8,'written=0','written=1'), (9,'923070272','923070271')]:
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
        prior = dict(finish='', **{'runner.log':len(self.runner)})
        with self.assertRaises(ValueError):
            v.checkpoint(self.end,self.finals,prior,hashlib.sha256())
        for replacement in [b' 6360 18172235 ', b' 6359 18172234 ']:
            with self.assertRaises(ValueError):
                v.memory(self.finals['memory-samples.tsv'].replace(b' 6359 18172235 ',replacement,1))

    def test_request_history(self):
        req = v.stats.parse(v.read(self.end/'requests.json',65536))
        sizes = {k:limit for k,(limit,_) in v.FINAL.items()}
        for k,value in [('status',404), ('requested_range',[1,4]), ('method','HEAD'), ('requested_utc','')]:
            changed = deepcopy(req)
            changed[1][k] = value
            with self.assertRaises(ValueError):
                v.exchanges(changed,sizes,True,'2026','2027')
        with patch.object(v,'CHAIN','0'*64), self.assertRaises(ValueError):
            v.verify(self.root)


if __name__ == '__main__':
    unittest.main()
