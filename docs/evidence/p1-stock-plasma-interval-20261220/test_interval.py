"""Synthetic S36 files only. No controls, sample archives or private roots."""
from contextlib import redirect_stdout
from io import StringIO
import json
from pathlib import Path
import re
import sys
import tempfile
import unittest
from unittest.mock import patch

import check_interval as c


p,g = c.sources()
with patch.object(sys,'dont_write_bytecode',True), patch.dict(
        sys.modules,{'check_prefix':p, 'check_submits':g}):
    pre = p.module(c.ROOT/c.PREFIX/'test_prefix.py',
                   '6d17a91960ce9735744e6220909f0eef98723a6eb12b05cd2c5e1ac958e740e3')
    for name,pin in (
        ('test_submits','82cbb2bec51f30810cd051852403a0e702a1e720e483e75e38de0fdd01fda297'),
        ('test_backing','cd3d61ad62cce015190d73fcf243024d31701056effaf1a552dd0738b61cf130'),
        ('test_sg_quota','e387cbe3b67533faade8e7e414239883078e70adaf4b42eac33638ee8df35cc0'),
        ('test_installed','02db05e56ce9f961af916e7e1d91a017363b9076a094b68023992cfde09952eb')):
        sys.modules[name] = p.module(c.ROOT/c.GPU/(name+'.py'),pin)
    test = sys.modules['test_submits']
    installed = sys.modules['test_installed']
    plan = p.module(c.ROOT/'p1-stock-installed1280-candidate-20261220'/'candidate.py',
                    'df692708cbc41ec2b08cc27ee2b58b304317ccdcd3450e8584b8c3c564d16844')
    ARGV = installed.encode(plan.profile())
    TARGET = plan.target(ARGV)

NS = test.NS


class Joint(unittest.TestCase):
    def setUp(self):
        private = tempfile.TemporaryDirectory(dir=Path(__file__).parent)
        self.addCleanup(private.cleanup)
        self.folder = Path(private.name)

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
                ARGV, installed.header(net=False), mode=mode, tail=tail)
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
        stats = g.archive(self.folder,self.seals['interval_sha256'],binary,f.pin,
                          backing=mode==1,backing_v2=mode==2)
        f.save('prefix.json',p.stdout(prefix))
        f.save('submits.json',p.stdout(stats))
        return stats

    def test_stricter_inner_delta(self):
        self.assertEqual((TARGET['bytes'],TARGET['sha256']),(1040,c.S36))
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
            stats = g.archive(self.folder,self.seals['interval_sha256'],test.BIN,self.seals['receipt_sha256'])
            (self.folder/'submits.json').write_bytes(p.stdout(stats))
            with self.subTest(left=left,right=right):
                if reject:
                    with self.assertRaises(ValueError):
                        c._interval(**self.seals)
                else:
                    self.assertTrue(c._interval(**self.seals)['compatible'])

    def test_incomplete_third_callback(self):
        for mode in (0,1,2):
            self.bundle(mode=mode)
            log = (self.folder/'runner.log').read_bytes()
            fourth = [m.start() for m in re.finditer(rb'(?m)^progress ',log)][3]
            interval = self.folder/'interval.json'
            meta = p.parse(interval.read_bytes())
            meta['right']['before']['runner_bytes'] = fourth-1
            interval.write_bytes(p.stdout(meta))
            self.seals['interval_sha256'] = p.digest(interval.read_bytes())
            stats = g.archive(self.folder,self.seals['interval_sha256'],test.BIN,
                              self.seals['receipt_sha256'],backing=mode==1,backing_v2=mode==2)
            (self.folder/'submits.json').write_bytes(p.stdout(stats))
            with self.subTest(mode=mode),self.assertRaises(ValueError):
                c._interval(**self.seals)

    def test_growth_only_after_reply(self):
        tail = test.sample(2)+test.sample(3)+test.sample(4,nonempty=3,size=24)+test.sample(5)
        stats = self.bundle(tail=tail)
        self.assertEqual(stats['inside_receipt_time_bounds']['delta']['nonempty'],2)
        with self.assertRaises(ValueError):
            c._interval(**self.seals)

    def test_individually_valid_wrong_owner_or_plan(self):
        for update in (dict(stale='binary_sha256'),dict(stale='argv_nul_sha256'),
                       dict(collision=True),dict(other_plan=True)):
            self.bundle(**update)
            with self.subTest(**update),self.assertRaises(ValueError):
                c._interval(**self.seals)

    def test_backing_contracts(self):
        for mode in (1,2):
            self.bundle(mode=mode)
            self.assertEqual(c._interval(**self.seals)['backing_version'],mode)
            self.seals['backing'] = 0
            with self.assertRaises(ValueError):
                c._interval(**self.seals)

    def test_pins_and_stdout(self):
        self.bundle()
        for key in ('link_sha256','receipt_sha256','interval_sha256','binary_sha256'):
            with self.subTest(key=key),self.assertRaises(ValueError):
                c._interval(**dict(self.seals,**{key:p.digest(b'other')}))
        for filename in ('prefix.json','submits.json','runner.log','session.json','serial.log'):
            file = self.folder/filename
            raw = file.read_bytes()
            file.write_bytes(raw+b' ')
            with self.subTest(file=filename),self.assertRaises(ValueError):
                c._interval(**self.seals)
            file.write_bytes(raw)

    def test_cli(self):
        original = installed.bundle
        h = 'cf842a4d4f7721aa663f188078007f66d289011bffccff9f963f690be3beb938'
        with patch.object(installed,'bundle',lambda *a,**kw:original(*a,binary=h,**kw)):
            self.bundle()
        argv = ['local',str(self.folder)]
        for name,value in self.seals.items():
            if name.endswith('_sha256'):
                argv.extend(['--'+name.replace('_','-'),value])
        with redirect_stdout(StringIO()) as success,patch.object(sys,'argv',argv):
            self.assertEqual(c.main(),0)
        self.assertTrue(json.loads(success.getvalue())['compatible'])
        for flags in (['--backing=1','--backing','0'],
                      ['--evidence','unused','--evidence',str(c.ROOT)],
                      *[['--'+name+'-sha256',p.digest(b'wrong')]
                        for name in ('binary','link','interval','receipt')]):
            both = argv[:2] + flags + argv[2:]
            with self.subTest(flags=flags), redirect_stdout(StringIO()) as out, patch.object(sys,'argv',both):
                self.assertEqual(c.main(),2)
                self.assertEqual(json.loads(out.getvalue()),{'compatible':False})
        (self.folder/'submits.json').write_bytes(b'synthetic mismatch')
        with redirect_stdout(StringIO()) as failed,patch.object(sys,'argv',argv):
            self.assertEqual(c.main(),2)
        self.assertEqual(json.loads(failed.getvalue()),{'compatible':False})


if __name__ == '__main__':
    unittest.main()
