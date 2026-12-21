"""Cross-check the real interval verifier's synthetic case. No production inputs."""
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import collect_g07_capture as capture
import g07_binding as binding
import test_g07_client_interval as intervals
import marker_source as marker
from test_coordinates import sample


class SyntheticCollector(unittest.TestCase):
    @patch('socket.socket.connect', side_effect=AssertionError)
    @patch('subprocess.Popen', side_effect=AssertionError)
    def test_collector_join_and_missing_marker(self, *_):
        self.assertEqual(Path(tempfile.gettempdir()).resolve(), Path.cwd())
        test = intervals.Interval()
        self.addCleanup(test.doCleanups)
        test.setUp()
        item = test.render(test.root)
        proof = test.verify(collected=test.root)
        raw = json.dumps({'verified': True, **proof}, indent=2).encode()+b'\n'
        report = marker.interval_report(raw, marker.digest(raw))
        validation = capture.validate_g07(**item)
        # Minimal in-memory fields only. Never write a collection receipt.
        record = sample()
        record.update(binding=test.pins, binding_sha256=binding.binding_sha(test.pins),
                      identity={key:test.pins[key] for key in binding.IDENTITY},
                      validation=validation, files=capture.manifest({'frame.ppm':item['ppm']}),
                      snapshot_atomic=False, live_owner_checked_here=False)
        sha = capture.digest(item['ppm'])
        marker.link(record, report, sha)
        self.assertTrue(marker.selection(record, sha)['full_texture'])
        m = marker.analyzer()
        font = m.glyphs(Path(os.environ['P1_XFONT']).read_bytes(), False)
        with self.assertRaisesRegex(ValueError, 'no unique complete stock'):
            m.x_check(m.ppm(item['ppm'])[2], font)


if __name__ == '__main__':
    unittest.main()
