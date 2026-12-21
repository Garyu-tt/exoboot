"""Synthetic records only, using the existing G12 interval fixture."""
import json
import unittest
from unittest.mock import patch

import check_collection as gate
from test_g12_reader import group
import test_g12_client_interval as cases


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
        record = dict(schema='g12-capture-collection-v1', binding=t.pins,
                      binding_sha256=c.binding.binding_sha(t.pins),
                      identity={k:t.pins[k] for k in c.binding.IDENTITY},
                      reader_sha256=c.READER_SHA, sample=c.binding.SAMPLE, runtime=c.binding.RUNTIME,
                      publication_hashes_checked=True, static_capture_reread_equal=True,
                      stored_identity_reread_equal=True, snapshot_atomic=False, live_owner_checked_here=False,
                      validation=c.validate_g12(**item), files=manifest(c.STATIC_CAPTURE),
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

    def with_intermediate(self, n, rows):
        t = self.t
        runner = t.new+rows+t.complete[len(t.new):]
        serial = t.serial+cases.f.PROMPT
        t.paths[-1] = t.fixture(n, serial, runner)
        self.render(runner)

    def test_conflict_before_completion(self):
        # The fourth observation now includes completion. Profile conflicts
        # can therefore be rejected by the observation reader itself.
        for n, extra in enumerate((group(1), group(2).replace(b'final=0', b'final=1'),
                       group(2).replace(b'accounting-fault=0', b'accounting-fault=1'),
                       b'gpu-virgl api=gl software-renderer=1\n'), 10):
            self.with_intermediate(n, extra)
            with self.assertRaises(ValueError):
                self.review()

    def test_full_accounting_before_completion(self):
        rows = group(2)
        self.with_intermediate(10, rows)
        valid = self.review()
        self.assertEqual(valid['runtime_through_capture']['samples_checked'], 2)
        self.assertEqual(valid['cache_through_capture']['pairs'], 2)
        for n, bad in enumerate((rows.split(b'fixed-cache-stats')[0], rows.replace(b'miss_pc=0', b'miss_pc=1'),
                     rows.replace(b'calls=2000', b'calls=1999', 1),
                     rows.replace(b'lookups=0', b'lookups=1')), 11):
            self.with_intermediate(n, bad)
            with self.assertRaises(ValueError):
                self.review()

    def test_verified_publication_cannot_move_capture(self):
        t = self.t
        for key in ('producer', 'frame', 'requested_after_frame', 'resource_frame', 'resource_id', 'consumer'):
            receipt = self.render(t.complete)
            receipt['validation']['frame'][key] += 1
            (t.root/'receipt.json').write_text(json.dumps(receipt))
            with self.subTest(field=key), self.assertRaises(ValueError):
                self.review()

    def test_same_observations_cannot_switch_owner_after_check(self):
        t = self.t
        record = self.render(t.complete)
        record['identity']['runner_pid'] += 1
        (t.root/'receipt.json').write_text(json.dumps(record))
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
