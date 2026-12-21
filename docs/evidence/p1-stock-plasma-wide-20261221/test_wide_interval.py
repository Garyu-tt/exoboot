"""Synthetic only. No inputs from a running guest, shell or display."""
import json
from pathlib import Path
import re
import sys
import tempfile
import unittest
from unittest.mock import patch

import check_wide_interval as c

cross=c.shared(c.ROOT)
with patch.dict(sys.modules,{'check_interval':cross}):
    template=c.w.source((c.ROOT/c.CROSS).with_name('test_interval.py'),
        'fe44939937ce3a46450e4ddbaaa555a845ffc374d53e85aa5cb94f2d64d36cab')
p,g,pre,test,installed,NS=(template.p,template.g,template.pre,template.test,
                           template.installed,template.NS)
ARGV=template.ARGV.replace(b'720x1280:90',b'720x1280:0:wide-y')
WIDE_HEADER=installed.header(net=False).replace(g.OPEN.encode(),(c.w.VIEW+'\n'+c.w.OPEN).encode())


class Joint(unittest.TestCase):
    def setUp(self):
        private = tempfile.TemporaryDirectory(dir=Path(__file__).parent)
        self.addCleanup(private.cleanup)
        self.folder = Path(private.name)
        mock = patch.object(c.w,'BINARY_SHA',test.BIN)
        mock.start()
        self.addCleanup(mock.stop)

    def bundle(self, mode=0, start=99500000000, reply=103900000000, renderer=b'softpipe',
               stale=None, collision=False, other_plan=False, tail=None, boot=99250000000):
        # Deliberately skip the upstream fixture's setUp. Its temporary path
        # would be under the original tree. Use only its synthetic builder.
        f = pre.Review()
        f.root = self.folder
        if other_plan:
            meta, binary, argv, log = installed.bundle()
        else:
            meta, binary, argv, log = installed.bundle(
                ARGV, WIDE_HEADER, mode=mode, tail=tail)
        owner = meta['identity']
        with patch.object(pre,'HOST',owner['host_boot_id']),patch.object(pre,'GUEST',owner['guest_boot_id']):
            f.build(wire=pre.response().replace(b'softpipe',renderer))
        f.meta.update(host_pid=owner['host_pid'],host_start_ticks=owner['host_start_ticks'],
                      start_monotonic_ns=start,end_monotonic_ns=105*NS)
        f.receipt()
        result = pre.SESSION.future(self.folder,f.pin)
        f.link['session_sha256'] = f.save('session.json',p.stdout(result))
        for stage,t in [('boot',boot),('prompt',99300000000),('ready',99450000000),('reply',reply)]:
            event = f.link[stage]
            event['monotonic_ns'] = t
            ident = event['identity']
            for key in ('host_pid','host_start_ticks','argv_nul_sha256','binary_sha256'):
                ident[key] = owner[key]
            if stale:
                ident[stale] = p.digest(b'other runner')
            if collision:
                ident.update(serial_dev=owner['runner_dev'],serial_ino=owner['runner_ino'])
        f.link['integrity']['monotonic_ns'] = 99400000000
        f.link['first_input_ns'] = 99350000000
        f.link['probe_exit_ns'] = 104500000000
        self.seals = dict(folder=self.folder,link_sha256=f.seal(),receipt_sha256=f.pin,
                          interval_sha256=f.save('interval.json',p.stdout(meta)),
                          binary_sha256=binary,backing=mode)
        f.save('argv.nul',argv)
        f.save('runner.log',log)
        # All inter-checker negative controls must first pass BOTH originals.
        prefix = p.verify(self.folder,self.seals['link_sha256'],f.pin)
        stats = c.w.archive(self.folder,self.seals['interval_sha256'],binary,f.pin,evidence=c.ROOT)
        f.save('prefix.json',p.stdout(prefix))
        f.save('submits.json',p.stdout(stats))
        return stats

    def test_stricter_inner_delta(self):
        self.assertEqual((len(ARGV),g.sha(ARGV)),(1046,c.S36))
        stats = self.bundle()
        self.assertEqual(stats['pair']['delta']['nonempty'],4)
        self.assertEqual(stats['inside_receipt_time_bounds']['delta']['nonempty'],2)
        result = c._interval(**self.seals)
        pair = result['device_submits_before_reply']
        self.assertEqual((pair['first_group'],pair['last_group'],pair['eligible_samples']),(3,4,2))
        self.assertEqual(pair['delta'],dict(nonempty=1,completed=2,resets=0,**{'payload-bytes':8}))
        self.assertEqual(pair['first_bounds_ns_after_start'],[600000000,2700000000])
        self.assertEqual(pair['last_bounds_ns_after_start'],[1600000000,3700000000])
        self.assertEqual(pair['reply_ns_after_start'],4400000000)

    def test_renderer_stays_separate(self):
        for text,kind in [(b'softpipe','software'),(b'virgl (Tegra X1)','virgl_candidate'),
                          (b'virgl (softpipe)','virgl_with_software_backend')]:
            self.bundle(renderer=text)
            result = c._interval(**self.seals)
            self.assertEqual(result['kwin_renderer'],kind)
            self.assertIs(result['kwin_virgl_candidate'],kind=='virgl_candidate')
            for key in [*g.NO_CLAIMS,'hardware_acceleration_confirmed','guest_process_overlap_proved',
                        'client_renderer_measured','physical_session_verified']:
                self.assertIs(result[key],False)
            for word in ('/run/', '/dev/', pre.NONCE, test.ID['host_boot_id'], test.ID['guest_boot_id']):
                self.assertNotIn(word,json.dumps(result))

    def test_receipt_pair_after_reply(self):
        for reply in (102100000000,103200000000):
            self.bundle(reply=reply)
            with self.assertRaises(ValueError):
                c._interval(**self.seals)
        self.bundle(reply=103200000001)
        self.assertTrue(c._interval(**self.seals)['compatible'])

    def test_left_equality(self):
        self.bundle(start=100100000000)
        with self.assertRaises(ValueError):
            c._interval(**self.seals)
        self.bundle(start=100099999999)
        self.assertTrue(c._interval(**self.seals)['compatible'])

    def test_guest_output_cannot_precede_runtime_clock(self):
        for boot in (10*NS,97100000000):
            self.bundle(boot=boot)
            with self.assertRaises(ValueError):
                c._interval(**self.seals)

    def test_incompatible_original_lengths(self):
        self.bundle()
        log = (self.folder/'runner.log').read_bytes()
        first = p.parse((self.folder/'interval.json').read_bytes())['left']['prefix_bytes']
        starts = [m.start() for m in re.finditer(rb'(?m)^runtime-stats ',log)]
        third, fourth = starts[2:4]
        # Each of the exact cuts below can occur in isolation. Together
        # they would force origin <=98.2 s and >=99.1 s in this fixture.
        for left,right,reject in [(len(log),len(log),True), (None,first,True),
                                  (None,fourth-1,True), (None,fourth,False),
                                  (third,None,False), (third+1,None,True),
                                  (None,third,True), (third,fourth,True)]:
            self.bundle()
            interval = self.folder/'interval.json'
            meta = p.parse(interval.read_bytes())
            if left is not None:
                meta['left']['after']['runner_bytes'] = left
            if right is not None:
                meta['right']['before']['runner_bytes'] = right
            interval.write_bytes(p.stdout(meta))
            self.seals['interval_sha256'] = p.digest(interval.read_bytes())
            stats = c.w.archive(self.folder,self.seals['interval_sha256'],test.BIN,self.seals['receipt_sha256'])
            (self.folder/'submits.json').write_bytes(p.stdout(stats))
            with self.subTest(left=left,right=right):
                if reject:
                    with self.assertRaises(ValueError):
                        c._interval(**self.seals)
                else:
                    self.assertTrue(c._interval(**self.seals)['compatible'])

    def test_closed_before_report(self):
        self.bundle()
        with self.assertRaises((ValueError, KeyError)):
            c.verify(**self.seals)

    def test_invalid_claims(self):
        self.bundle()
        for field in ('panel_orientation_verified','physical_session_verified',
                      'hardware_acceleration_confirmed','guest_process_overlap_proved'):
            self.assertIs(c._interval(**self.seals)[field],False)
        for option in (1,2,True,False):
            with self.assertRaises(ValueError):
                c._interval(**dict(self.seals,backing=option))

    def test_reject_older_and_mixed_archives(self):
        self.bundle()
        for field in ('argv_nul_sha256','binary_sha256','host_start_ticks','host_boot_id'):
            with self.subTest(field=field), self.assertRaises((ValueError,KeyError)):
                self.bundle(stale=field)
                c._interval(**self.seals)
        with self.assertRaises(ValueError):
            self.bundle(collision=True)
            c._interval(**self.seals)
        with self.assertRaises(ValueError):
            self.bundle(other_plan=True)

    def test_reject_tampered_output(self):
        self.bundle()
        for key in ('prefix','submits'):
            path=self.folder/(key+'.json')
            good=path.read_bytes()
            path.write_bytes(good+b' ')
            with self.assertRaises(ValueError):
                c._interval(**self.seals)
            path.write_bytes(good)

if __name__=='__main__':
    unittest.main()
