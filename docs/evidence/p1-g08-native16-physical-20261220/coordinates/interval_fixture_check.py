"""Replay synthetic G08 collections only. No process, display or HTTP operations."""
import contextlib
import io
import json
import os
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

import marker_source as marker
import verify_physical_g08 as reader
import g08_interval_fixture as fixture
import test_collection as joined


class SyntheticCollector(unittest.TestCase):
    def setUp(self):
        for target in ('socket.socket.connect', 'subprocess.Popen'):
            guard = patch(target, side_effect=AssertionError)
            guard.start()
            self.addCleanup(guard.stop)
        self.assertEqual(reader.ARGV, marker.ARGV)
        self.assertEqual(reader.prefix.binding.PAYLOADS['clients'],
                         'ff86f48a3396d15b21f505cb95e0ed4de2d56e0622539573080c95a97e4f3bd0')
        self.assertEqual(reader.CODE['check_collection.py'],
                         '3de7e7c9178691fe03d56031381092e43d820a532377332e832d12bc14e82025')
        self.assertEqual(reader.CODE['verify_g08_client_interval.py'],
                         'd229e5c0de27b0b409a09fcefa7d4bfae8872bf8c914fdb944ae90f174bdea88')
        self.assertEqual(reader.CODE['collect_g08_capture.py'],
                         '195c7ce96ba159067b28cae47de86cf9bf478095c2396a126e7a4a4f9a5c91ec')
        self.font_path = Path(os.environ['P1_XFONT'])
        self.m = marker.analyzer()
        self.assertEqual(self.m.XMSG[-32:], reader.prefix.binding.NONCE)
        self.font = self.m.glyphs(self.font_path.read_bytes(), False)
        self.case = joined.Joined()
        self.addCleanup(self.case.doCleanups)
        self.case.setUp()
        self.root = self.case.t.root

    def glyph_frame(self, reflected=False):
        # Build a test buffer independently of native_index and classify.
        pixels = bytearray(b'\x10\x20\x40' * (720*1280))
        for y, row in enumerate(self.m.text_rows(self.font, self.m.XMSG), 52):
            for x, bit in enumerate(row, 57):
                if bit:
                    u, v = 719-y, (1279-x if reflected else x)
                    offset = (v*720+u)*3
                    pixels[offset:offset+3] = b'\xff'*3
        return b'P6\n720 1280\n255\n' + pixels

    def render(self, frame):
        with patch.object(fixture, 'PPM', frame):
            self.case.render(self.case.t.complete)
        proof = self.case.review()
        raw = json.dumps({'verified': True, **proof}, indent=2).encode()+b'\n'
        (self.root/'interval.json').write_bytes(raw)
        return marker.digest(raw)

    def run_cli(self, interval_sha):
        args = ['marker_source', str(self.root/'receipt.json'), str(self.root/'frame.ppm'),
                str(self.font_path), '--interval', str(self.root/'interval.json'),
                '--interval-sha256', interval_sha]
        with patch.object(sys, 'argv', args), contextlib.redirect_stdout(io.StringIO()) as out:
            status = marker.main()
        return status, json.loads(out.getvalue())

    def test_collector_join_and_missing_marker(self):
        code, result = self.run_cli(self.render(fixture.PPM))
        self.assertEqual(code, 2)
        self.assertFalse(result['coordinate_check'])
        with self.assertRaisesRegex(ValueError, 'no unique complete stock'):
            self.m.x_check(self.m.ppm(fixture.PPM)[2], self.font)

    def test_correct_orientation_and_receipt(self):
        seal = self.render(self.glyph_frame())
        code, result = self.run_cli(seal)
        self.assertEqual(code, 0)
        self.assertEqual(result['guest_to_native'], 'cw90')
        self.assertEqual(result['expected_native_indices'], [[667,57], [667,482], [655,57]])
        self.assertEqual(result['measured_native_indices'], result['expected_native_indices'])
        self.assertEqual((result['ink_positions'], result['nonce_ink_positions']), (980,539))
        self.assertFalse(result['physical_panel_confirmed'])
        self.assertFalse(result['guest_3d_confirmed'])
        self.assertNotIn(reader.prefix.binding.NONCE, json.dumps(result))
        self.assertEqual(self.run_cli('0'*64)[0], 2)
        # Identical receipt values with different bytes must not pass.
        with (self.root/'receipt.json').open('ab') as stream:
            stream.write(b'\n')
        self.assertEqual(self.run_cli(seal)[0], 2)

    def test_wrong_orientation_is_a_distinct_failure(self):
        code, result = self.run_cli(self.render(self.glyph_frame(reflected=True)))
        self.assertEqual(code, 3)
        self.assertTrue(result['coordinate_check'])
        self.assertFalse(result['matches_requested_orientation'])
        self.assertEqual(result['guest_to_native'], 'anti_transpose')
        self.assertEqual(result['measured_native_indices'], [[667,1222], [667,797], [655,1222]])
        self.assertFalse(result['physical_panel_confirmed'])


if __name__ == '__main__':
    unittest.main()
