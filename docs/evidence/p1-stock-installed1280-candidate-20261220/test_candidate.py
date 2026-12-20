"""Synthetic negative controls, the aggregate receipt and an optional private prefix."""
import json
import os
from pathlib import Path
import tempfile
import unittest

import candidate as c


def nul(argv):
    return b''.join(a.encode('ascii')+b'\0' for a in argv)


class Stock(unittest.TestCase):
    def setUp(self):
        self.report = json.loads(Path(__file__).with_name('report.json').read_bytes())

    def test_exact_profile(self):
        plan = c.target(nul(c.profile()))
        self.assertEqual(self.report['proposed_target'], plan)
        self.assertEqual(plan['bytes'], 1040)
        self.assertEqual(plan['sha256'], 'fdbb834aa9efd8de741ffcfb0e60666f1116df6a17f2857148ea6fd03f0a8814')
        self.assertNotIn('--net-user', c.profile())
        self.assertNotIn('rdinit=', c.SYSTEM)

    def test_single_changes_fail(self):
        args = c.profile()
        for i, a in enumerate(args):
            with self.subTest(field=i), self.assertRaises((ValueError, KeyError)):
                c.target(nul(args[:i]+[a+'x']+args[i+1:]))
        raw = nul(args)
        for old, new in [(b'event6', b'event3'), (b'/s30/', b'/s31/'), (b'=128\0', b'=256\0'),
                         (b's36-01', b's35-01'), (b'12000000000', b'12000000001'),
                         (b'--runtime-stats', b'--runtime-stats\0--net-user'),
                         (b'console=tty0 ', b''), (b'--serial-stdin\0', b'')]:
            self.assertIn(old, raw)
            with self.subTest(old=old), self.assertRaises((ValueError, KeyError)):
                c.target(raw.replace(old, new))

    def test_report_limits(self):
        self.assertEqual(self.report['package']['binary_sha256'], c.BINARY)
        self.assertEqual(self.report['package']['skrillex'], c.SKR)
        self.assertEqual(self.report['package']['exoboot_source'], c.EXO)
        self.assertEqual(self.report['package']['streams'], 322)
        for key in ('disk_read', 'disk_written', 'accounting_fault', 'guest_3d',
                    'physical_execution', 'target_authorized'):
            self.assertFalse(self.report[key])
        self.assertEqual(self.report['original_inputs'], {k:list(v) for k,v in c.interval.STOCK.items()})

    def test_reject_partial_or_artificial(self):
        for data in (b'', b'a'*32768, b' elapsed-ns=1 \n'*5,
                     b''.join(f' elapsed-ns={i} \n'.encode() for i in range(1, 6))):
            with self.assertRaises(ValueError):
                c.normalized(data)

    def test_file_and_link(self):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d)/'data'
            p.write_bytes(b'abc')
            c.seal(p, 3, c.sha(b'abc'))
            for n, h in ((4, c.sha(b'abc')), (3, c.sha(b'abd'))):
                with self.assertRaises(ValueError):
                    c.seal(p, n, h)
            alt = Path(d)/'alias'
            alt.symlink_to(p)
            with self.assertRaises(ValueError):
                c.seal(alt, 3, c.sha(b'abc'))

    @unittest.skipUnless(os.environ.get('STOCK_CONTROL'), 'set STOCK_CONTROL for private CPU rows')
    def test_control(self):
        d = Path(os.environ['STOCK_CONTROL'])
        raw = (d/'runner.log').read_bytes()
        self.assertEqual(c.normalized(raw), c.control(d))
        for before, after in ((b'accounting-fault=0', b'accounting-fault=1'),
                              (b'installed1280', b'profile16'), (b'retired=262144', b'retired=262143'),
                              (b'initrd-at=4df01000', b'initrd-at=4fb66000'),
                              (b' elapsed-ns=', b' elapsed-ns=0'), (b'written=0', b'written=1')):
            self.assertIn(before, raw)
            with self.assertRaises(ValueError):
                c.normalized(raw.replace(before, after, 1))
