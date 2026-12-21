"""Synthetic archives only. No package pin overrides and no guest execution."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

import check_wide_prefix as w

HERE = Path(__file__).resolve().parent
REVIEW = Path(os.environ.get('WIDE_INTERVAL_DIR', HERE)).resolve()
c = w.reader(REVIEW)
EV = c.ROOT.resolve()
p, g = c.shared(EV).sources(EV)
with patch.dict(sys.modules, {'check_prefix': p}):
    fixture = p.module(EV/'p1-stock-plasma-prefix-20261220/test_prefix.py',
                       '6d17a91960ce9735744e6220909f0eef98723a6eb12b05cd2c5e1ac958e740e3')
BINARY = p.digest(b'purely synthetic test identity, not a package')
base = c.w.source(EV/c.w.PLAN, c.w.PLAN_SHA).profile()
old = b''.join(x.encode()+b'\0' for x in base)
wide = old.replace(b'720x1280:90', b'720x1280:0:wide-y')
stages = ('boot', 'prompt', 'ready', 'reply')


class Prefix(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(dir=HERE)
        self.addCleanup(temp.cleanup)
        self.f = fixture.Review()
        self.f.root = Path(temp.name)
        self.build()

    def build(self, wire=None):
        self.f.build(wire=wire)
        for stage in stages:
            self.f.link[stage]['identity'].update(binary_sha256=BINARY, argv_nul_sha256=p.digest(wide))
        self.f.save('argv.nul', wide)

    def check(self, binary=BINARY):
        return w._prefix(c, self.f.root, self.f.seal(), self.f.pin, binary, EV)

    def test_exact_join_bytes_and_session(self):
        for renderer, classification in [(b'softpipe','software'), (b'virgl (Tegra X1)','virgl_candidate'),
                                         (b'virgl (softpipe)','virgl_with_software_backend')]:
            self.build(fixture.response().replace(b'softpipe',renderer))
            f = self.f
            direct = fixture.SESSION.future(f.root, f.pin)
            self.assertTrue(direct['session_checks_passed'])
            self.assertFalse(direct['wayland_client_checked'])
            self.assertEqual(p.stdout(direct), (f.root/'session.json').read_bytes())
            raw = self.check()
            self.assertEqual(raw, p.stdout(p.verify(f.root, f.seal(), f.pin, EV)))
            report = p.parse(raw)
            self.assertEqual(report['kwin_renderer'],classification)
            for flag in [*fixture.SESSION.LIMITS,'source_authenticated','execution_verified_here']:
                self.assertIs(report[flag],False)
            for value in (fixture.NONCE,fixture.HOST,fixture.GUEST,'/run/','P1-PLASMA-'):
                self.assertNotIn(value.encode(),raw)

    def test_all_stages_agree_but_wrong_profile(self):
        for raw in (old,wide.replace(b':wide-y',b':wide'),wide.replace(b'event3',b'event6')):
            self.build()
            self.f.save('argv.nul',raw)
            for stage in stages:
                self.f.link[stage]['identity']['argv_nul_sha256'] = p.digest(raw)
            self.assertTrue(self.f.check()['compatible'])
            with self.assertRaises(ValueError):
                self.check()

    def test_claimed_argv_differs_from_file(self):
        for raw in (old,wide[:-1],wide+b'\0',wide.replace(b'8000000\0',b'8000001\0')):
            self.f.save('argv.nul',raw)
            with self.assertRaises(ValueError):
                self.check()

    def test_mixed_owner_or_stage(self):
        for field in ('argv_nul_sha256','binary_sha256'):
            for stage in stages:
                self.build()
                self.f.link[stage]['identity'][field] = p.digest(b'other')
                with self.assertRaises(ValueError):
                    self.check()
        for stage in stages:
            self.f.link[stage]['identity'].update(binary_sha256=c.REFERENCE, argv_nul_sha256=w.S36)
        self.assertTrue(self.f.check()['compatible'])
        for binary in (BINARY,c.REFERENCE):
            with self.assertRaises(ValueError):
                self.check(binary)

    def test_unchanged_session_requirements(self):
        wire = fixture.response()
        for bad in (wire.replace(b'u 40\n',b'u 50\n'),wire.replace(b'Active=yes',b'Active=no'),
                    wire.replace(b'wayland-0',b'wayland-1'),wire[:-1],wire+wire):
            self.assertNotEqual(bad,wire)
            self.build(bad)
            with self.assertRaises(ValueError):
                self.check()
        self.build()
        self.f.link['session_sha256'] = self.f.save('session.json',b'{}\n')
        with self.assertRaises(ValueError):
            self.check()

    def test_no_invented_exit_or_integrity(self):
        for key,value in [('probe_exit_ns',65),('probe_status',1),('probe_status',False)]:
            self.build()
            self.f.link[key] = value
            with self.assertRaises(ValueError):
                self.check()
        self.build()
        self.f.link['integrity']['sha256'] = p.digest(b'another probe')
        with self.assertRaises(ValueError):
            self.check()

    def test_candidate_gate_stays_closed(self):
        self.assertEqual((len(wide),p.digest(wide)),(1046,w.S36))
        self.assertTrue(p.parse(self.check())['compatible'])
        args = [str(self.f.root),'--link-sha256',self.f.seal(),'--receipt-sha256',self.f.pin,
                '--binary-sha256',BINARY,'--evidence',str(EV)]
        with patch.object(w,'HERE',REVIEW), redirect_stderr(StringIO()), redirect_stdout(StringIO()) as out:
            for tail in ([],['--binary-sha256',BINARY],['--receipt-sha256',self.f.pin]):
                self.assertEqual(w.main(args+tail),2)
            self.assertEqual(out.getvalue(),'')


if __name__ == '__main__':
    unittest.main()
