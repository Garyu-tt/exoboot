"""Three optional tests loaded only by exercise_g11_reader.py --with-coordinates."""
import contextlib
from io import StringIO
import json
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

import g11_interval_fixture as fixture
import test_collection as joined
import verify_physical_g11 as reader
import readback_geometry as adapter
import test_marker as shape


class SyntheticJoin(unittest.TestCase):
    def setUp(self):
        for target in ('socket.socket.connect', 'subprocess.Popen'):
            guard = patch(target, side_effect=AssertionError)
            guard.start()
            self.addCleanup(guard.stop)
        self.assertEqual(adapter.ARGV, reader.ARGV)
        self.case = joined.Joined()
        self.addCleanup(self.case.doCleanups)
        self.case.setUp()
        self.nonce = reader.prefix.binding.NONCE
        self.stage = Path(reader.__file__).resolve().parent
        self.contract = self.stage.parent/'synthetic.json'
        self.root = self.case.t.root.resolve()
        self.checked = self.root/'synthetic-review.json'
        cfg = json.loads(self.case.t.config.read_bytes())
        self.assertTrue(cfg['binding']['start_utc'].startswith('2100-'))
        self.assertEqual(adapter.digest(self.nonce.encode('ascii')),adapter.NONCE_SHA256)
        fake = patch.multiple(adapter,G10_END_UTC='2099-12-31T23:59:58Z',
                              NATIVE18=cfg['binding']['native18_sha256'])
        fake.start()
        self.addCleanup(fake.stop)

    def render(self, ppm):
        with patch.object(fixture, 'PPM', ppm):
            self.case.render(self.case.t.complete)
        data = json.dumps({'verified': True, **self.case.review()}, indent=2)+'\n'
        self.checked.write_bytes(data.encode('ascii'))

    def cli(self):
        args = ['readback_geometry', '--binding-source', str(self.stage/'g11_binding.py'),
                '--collected', str(self.root), '--font', str(shape.LIBRARY.resolve())]
        for key, path in [('review',self.checked), ('config',self.case.t.config.resolve()),
                          ('contract',self.contract)]:
            args.extend(['--'+key, str(path), '--'+key+'-sha256', adapter.digest(path.read_bytes())])
        with patch.object(sys, 'argv', args), contextlib.redirect_stdout(StringIO()) as out:
            status = adapter.main()
        self.assertNotIn(self.nonce, out.getvalue())
        return status, json.loads(out.getvalue())

    def test_correct_glyphs_and_receipt(self):
        self.render(shape.fixture(token=self.nonce))
        code, result = self.cli()
        self.assertEqual(code, 0)
        self.assertTrue(result['sealed_collection_linked'] and result['verified'])
        self.assertEqual(result['geometry']['guest_to_native'], 'mirror_top_bottom')
        self.assertEqual(result['geometry']['unique_nonce_digits'], 32)
        self.assertFalse(result['physical_panel_confirmed'] or result['guest_3d_confirmed'])
        with (self.root/'receipt.json').open('ab') as stream:
            stream.write(b'\n')
        self.assertEqual(self.cli()[0], 2)

    def test_cross_profile(self):
        self.render(shape.fixture(code=0, token=self.nonce))
        code, result = self.cli()
        self.assertEqual(code, 3)
        self.assertFalse(result['verified'])
        self.assertEqual(result['geometry']['guest_to_native'], 'upright')

    def test_wrong_text_and_background(self):
        wrong = self.nonce[:-1]+('0' if self.nonce[-1] != '0' else '1')
        for ppm, reason in [(shape.fixture(token=wrong),'wrong_nonce'),
                            (fixture.PPM,'no_complete_prefix')]:
            self.render(ppm)
            code, result = self.cli()
            self.assertEqual(code, 2)
            self.assertTrue(result['sealed_collection_linked'])
            self.assertFalse(result['verified'])
            self.assertEqual(result['geometry']['result'], reason)
