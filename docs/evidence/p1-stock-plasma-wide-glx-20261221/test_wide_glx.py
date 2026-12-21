"""Artificial archives only. No package overrides, application run or guest data."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

import check_wide_glx as w

EV = w.ROOT.resolve()
C = w.interval_reader(EV)
P, G = C.shared(EV).sources(EV)
ORIGINAL = w._application(C, EV, G)
with patch.dict(sys.modules, {'check_interval':C.shared(EV)}):
    base = P.module((EV/C.CROSS).with_name('test_interval.py'),
                    'fe44939937ce3a46450e4ddbaaa555a845ffc374d53e85aa5cb94f2d64d36cab')
with patch.dict(sys.modules, {'review_application':ORIGINAL,'test_submits':base.test,
                              'audit_stock':P.module(EV/'p1-stock-plasma-route-20261220/audit_stock.py',w.AUDIT_SHA)}):
    with patch.object(sys, 'path', sys.path[:]):
        sys.modules['review_stock'] = P.module(EV/w.APP/'review_stock.py',w.STOCK_SHA)
        glx = P.module(EV/w.APP/'test_application.py',
                       '7d2d4ce36fbe08693e490b6de2e7309204c3ddac25d914e15f50d64d921d8b55')
NS = 10**9
ARGV = base.ARGV.replace(b'720x1280:90',b'720x1280:0:wide-y')
HEADER = base.installed.header(net=False).replace(G.OPEN.encode(),(C.w.VIEW+'\n'+C.w.OPEN).encode())


class Joined(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(dir=Path(__file__).parent)
        self.addCleanup(temp.cleanup)
        self.folder = Path(temp.name)

    def build(self, empty=1, renderer=b'virgl', reply=104400000000):
        # The first submit sample precedes the acquisition. All empty device
        # requests are outside groups 4..5, so the two bounds are distinguishable.
        tail = b''.join(base.test.sample(n, nonempty=2*n-1-empty, size=8*(2*n-1-empty))
                        for n in range(2,11))
        interval, binary, argv, log = base.installed.bundle(ARGV, HEADER, binary=C.w.BINARY_SHA, tail=tail)
        for edge in ('before','after'):
            interval['right'][edge]['monotonic_ns'] += 5*NS
        owner = interval['identity']
        f = base.pre.Review()
        f.root = self.folder
        with patch.object(base.pre,'HOST',owner['host_boot_id']), patch.object(base.pre,'GUEST',owner['guest_boot_id']):
            wire = base.pre.response().replace(b'softpipe',renderer)
            wire = wire.replace(b'40 kwin_wayland',b'420 kwin_wayland').replace(b'u 40\n',b'u 420\n')
            wire = wire.replace(b'1000 40\n',b'1000 420\n')
            f.build(wire=wire)
        f.meta.update(host_pid=owner['host_pid'],host_start_ticks=owner['host_start_ticks'],
                      start_monotonic_ns=101*NS,end_monotonic_ns=105*NS)
        f.receipt()
        f.link['session_sha256'] = f.save('session.json', P.stdout(base.pre.SESSION.future(self.folder,f.pin)))
        for key,t in [('boot',99250000000),('prompt',99300000000),('ready',99450000000),('reply',reply)]:
            f.link[key]['monotonic_ns'] = t
            for field in ('host_pid','host_start_ticks','argv_nul_sha256','binary_sha256'):
                f.link[key]['identity'][field] = owner[field]
        f.link['integrity']['monotonic_ns'] = 99400000000
        f.link.update(first_input_ns=99350000000,probe_exit_ns=104500000000)
        f.save('argv.nul',argv)
        f.save('runner.log',log)
        self.keys = dict(folder=self.folder,link_sha256=f.seal(),receipt_sha256=f.pin,
                         interval_sha256=f.save('interval.json',P.stdout(interval)),binary_sha256=binary,evidence=EV)
        f.save('prefix.json',P.stdout(P.verify(self.folder,self.keys['link_sha256'],f.pin,EV)))
        result = C.w.archive(self.folder,self.keys['interval_sha256'],binary,f.pin,evidence=EV)
        f.save('submits.json',P.stdout(result))
        self.app, files = glx.build()
        self.app['plasma_receipt_sha256'] = f.pin
        for name in ('application.stdout','application.stderr','application.env','control.trace'):
            f.save(name,files[name])

    def seal(self):
        data = P.stdout(self.app)
        (self.folder/'application.json').write_bytes(data)
        return G.sha(data)

    def check(self):
        return w.verify(application_sha256=self.seal(), **self.keys)

    def test_old_guest_only_and_old_outer_incompatible(self):
        self.build()
        args = (self.folder,self.seal(),self.keys['receipt_sha256'])
        self.assertIsNone(ORIGINAL.verify(*args)['enclosing_host_check'])
        with self.assertRaisesRegex(ValueError,'GPU or statistics options'):
            ORIGINAL.verify(*args,self.keys['interval_sha256'],C.w.BINARY_SHA)
        self.assertIs(ORIGINAL.host,G)
        before = sys.path[:]
        report = self.check()
        self.assertEqual(sys.path,before)
        self.assertIs(ORIGINAL.host,G)
        self.assertEqual(report['interval_review_sha256'],P.digest(P.stdout(C.verify(**self.keys))))
        self.assertEqual(report['glx']['subject_fenced_submits'],2)
        for field in ('hardware_acceleration_confirmed','specific_draw_verified','panel_update_verified',
                      'native_wayland_client_proved','xwayland_peer_verified','physical_session_verified'):
            self.assertIs(report['glx'][field],False)
        self.assertFalse(report['pre_reply_device_delta_attributed_to_application'])
        for text in ('/run/', 'DISPLAY', 'kwin_wayland', base.pre.NONCE, self.app['owner']['guest_boot_id']):
            self.assertNotIn(text,json.dumps(report))

    def test_outer_empty_requests_are_charged_even_outside_inner_pair(self):
        for empty in (0,1,2):
            self.build(empty=empty)
            inner = C.verify(**self.keys)['device_submits_before_reply']
            self.assertEqual((inner['first_group'],inner['last_group']),(4,5))
            self.assertEqual((inner['delta']['completed'],inner['delta']['nonempty']),(2,2))
            if empty == 2:
                with self.assertRaises(ValueError):
                    self.check()
            else:
                result = self.check()['glx']['enclosing_host_check']
                self.assertEqual(result['subject_nonempty_min'],2-empty)
                self.assertEqual(result['empty_submits_in_enclosing_interval'],empty)

    def test_outer_time_bounds_strict(self):
        self.build()
        for key,value in [('host_start_ns',100200000000),('host_end_ns',107100000000),
                          ('host_start_ns',101*NS),('host_end_ns',105*NS)]:
            with patch.dict(self.app,{key:value}), self.assertRaises(ValueError):
                self.check()
        self.app.update(host_start_ns=100200000001,host_end_ns=107099999999)
        self.check()

    def test_valid_join_insufficient_for_application(self):
        self.build(renderer=b'softpipe')
        self.assertTrue(C.verify(**self.keys)['compatible'])
        with self.assertRaises(ValueError):
            self.check()
        self.build()
        for field,value in [('plasma_receipt_sha256',G.sha(b'another receipt')),
                            ('owner',dict(self.app['owner'],host_start_ticks=1234567)),
                            ('trace',dict(self.app['trace'],dropped=1))]:
            with patch.dict(self.app,{field:value}), self.assertRaises(ValueError):
                self.check()

    def test_original_trace_constraints(self):
        self.build()
        raw = glx.body(glx.trace())
        for data in (raw.replace(b'ctx_id=9',b'ctx_id=3'),raw.replace(b'(  200)',b'(  420)'),
                     raw.replace(b'type=0x1100',b'type=0x1200')):
            self.assertNotEqual(data,raw)
            (self.folder/'control.trace').write_bytes(data)
            self.app['trace']['sha256'] = G.sha(data)
            with self.assertRaises(ValueError):
                self.check()

    def test_joint_required_even_for_valid_glx(self):
        self.build(reply=104200000000)
        adapted = w._application(C,EV,C.w._parser(EV))
        self.assertTrue(adapted.verify(self.folder,self.seal(),self.keys['receipt_sha256'],
                        self.keys['interval_sha256'],C.w.BINARY_SHA)['enclosing_host_check'])
        with self.assertRaises(ValueError):
            self.check()
        self.build()
        with patch.dict(self.keys,binary_sha256=C.REFERENCE), self.assertRaises(ValueError):
            self.check()
        for name in ('prefix.json','submits.json','runner.log','argv.nul'):
            path = self.folder/name
            original = path.read_bytes()
            path.write_bytes(original+b' ')
            with self.assertRaises(ValueError):
                self.check()
            path.write_bytes(original)

    def test_cli_with_all_five_pins(self):
        self.build()
        args = [str(self.folder),'--application-sha256',self.seal(),'--evidence',str(EV)]
        for field in ('link','receipt','interval','binary'):
            args += ['--'+field+'-sha256',self.keys[field+'_sha256']]
        with redirect_stdout(StringIO()) as out, redirect_stderr(StringIO()):
            self.assertEqual(w.main(args),0)
            self.assertEqual(json.loads(out.getvalue()),self.check())
            self.assertEqual(w.main(args+args[-2:]),2)


if __name__ == '__main__':
    unittest.main()
