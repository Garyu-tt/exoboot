"""Synthetic records only, using the existing G10 interval fixture."""
import json
import unittest
from unittest.mock import patch

import check_collection as gate
from test_g10_reader import group
import test_g10_client_interval as cases


class Joined(unittest.TestCase):
    def setUp(self):
        self.t = cases.Interval()
        self.addCleanup(self.t.doCleanups)
        with patch.object(cases.f, 'stat', group):
            self.t.setUp()

    def render(self, runner):
        t, c = self.t, gate.capture
        item = t.render(t.root, runner=runner)
        manifest = lambda names: c.manifest({k:(t.root/k).read_bytes() for k in names})
        record = dict(schema='g10-capture-collection-v1', binding=t.pins,
                      binding_sha256=c.binding.binding_sha(t.pins),
                      identity={k:t.pins[k] for k in c.binding.IDENTITY},
                      reader_sha256=c.READER_SHA, sample=c.binding.SAMPLE, runtime=c.binding.RUNTIME,
                      publication_hashes_checked=True, static_capture_reread_equal=True,
                      stored_identity_reread_equal=True, snapshot_atomic=False, live_owner_checked_here=False,
                      validation=c.validate_g10(**item), files=manifest(c.STATIC_CAPTURE),
                      private_source_hashes=manifest(c.LOGS))
        (t.root/'receipt.json').write_text(json.dumps(record))
        return record

    def review(self):
        t = self.t
        return gate.review(t.config, t.paths, t.root, t.root/'pub')

    def test_completed_and_later_terminal(self):
        t = self.t
        for after in (b'', group(2).replace(b'final=0', b'final=1')+b'stop=example\n'):
            self.render(t.complete+after)
            result = self.review()
            self.assertEqual(result['runtime_through_capture']['samples_checked'], 1)
            self.assertEqual(result['capture_producer'], 8)
            self.assertFalse(result['physical_panel_observed'])

    def test_conflict_after_resource(self):
        t = self.t
        self.render(t.complete)
        good = t.verify(collected=t.root)
        for extra in (group(1), group(2).replace(b'final=0', b'final=1'),
                      group(2).replace(b'accounting-fault=0', b'accounting-fault=1'),
                      b'gpu-virgl api=gl software-renderer=1\n'):
            self.render(t.new+extra+t.complete[len(t.new):])
            self.assertEqual(t.verify(collected=t.root), good)
            with self.assertRaises(ValueError):
                self.review()

    def test_full_accounting_after_resource(self):
        t = self.t
        rows = group(2)
        self.render(t.new+rows+t.complete[len(t.new):])
        valid = self.review()
        self.assertEqual(valid['runtime_through_capture']['samples_checked'], 2)
        self.assertEqual(valid['cache_through_capture']['pairs'], 2)
        for bad in (rows.split(b'fixed-cache-stats')[0], rows.replace(b'miss_pc=0', b'miss_pc=1'),
                    rows.replace(b'calls=2000', b'calls=1999', 1),
                    rows.replace(b'lookups=0', b'lookups=1')):
            self.render(t.new+bad+t.complete[len(t.new):])
            with self.assertRaises(ValueError):
                self.review()

    def test_receipt_must_describe_the_collection(self):
        t = self.t
        for kind, field in [('files', 'frame.json'), ('files', 'capture-status.txt'),
                            ('private_source_hashes', 'serial.log'), ('private_source_hashes', 'runner.log')]:
            record = self.render(t.complete)
            record[kind][field]['sha256'] = '0'*64
            (t.root/'receipt.json').write_text(json.dumps(record))
            with self.assertRaises(ValueError):
                self.review()


if __name__ == '__main__':
    unittest.main()
