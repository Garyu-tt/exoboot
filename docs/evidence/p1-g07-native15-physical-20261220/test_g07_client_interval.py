"""Synthetic snapshots only. No delivery, process inspection, signals or network."""
import json
import os
import unittest
from unittest.mock import patch

import test_g07_proofs as f
import g07_interval_fixture as t
import verify_g07_client_interval as v


class Interval(unittest.TestCase):
    # Reuse the synthetic G07 anchors, never the optional private inputs.
    fixture, save, anchor = f.Chain.fixture, f.Chain.save, f.Chain.anchor
    patch = f.Chain.patch

    def setUp(self):
        with patch.dict(os.environ):
            os.environ.pop('G07_PAYLOAD_DIR', None)
            f.Chain.setUp(self)
        self.anchor(1, 'prompt', f.b.verify, True)
        self.anchor(2, 'readiness', f.r.verify)
        self.anchor(3, 'manifests', f.v.verify, 'manifests')
        cmd = b'synthetic-only'
        self.patch(patch.object(v, 'CLIENTS', (len(cmd)+1, v.digest(cmd+b'\n'))))
        self.echo = cmd[:2]+b'\r\r\n'+cmd[2:]+b'\r\n'
        self.marker = b'G02_XORG_CLIENT_DISPATCHED '+t.SERIAL.split(b'G02_XORG_CLIENT_DISPATCHED ')[1]
        self.serial = self.ok+self.echo+v.SEALS+self.marker
        self.pins = self.cfg['binding']
        frames = t.RUNNER[t.RUNNER.index(b'native-presenter frame=1'):]
        self.complete = self.runner+frames
        self.start = self.complete.split(b'native-presenter frame=3')[0]
        self.new = self.complete.split(b'native-presenter capture=requested')[0]
        self.paths = [self.fixture(4, self.ok, self.start),
                      self.fixture(5, self.serial, self.start),
                      self.fixture(6, self.serial+f.PROMPT, self.start),
                      self.fixture(7, self.serial+f.PROMPT, self.new)]

    def render(self, path, **changes):
        item = t.fixture()
        item.update(pins=self.pins, request=f.b.binding.intent(self.pins),
                    serial=self.serial+f.PROMPT, runner=self.complete)
        item.update(changes)
        files = dict(zip(f.c.STATIC_CAPTURE, (item[k] for k in
            ('meta_raw','ppm','request','status','baseline_raw'))))
        root = f.b.binding.SAMPLE.rsplit('/',1)[0]+'/live-http-01/'
        publication = [v.digest(data)+'  '+root+name for name, data in files.items()]
        (path/'pub').write_text('\n'.join(publication+['G07_EXPORT_LINKED_5'])+'\n')
        for k, data in files.items():
            (path/k).write_bytes(data)
            (path/(k+'.after')).write_bytes(data)
        for k in ('serial', 'runner'):
            (path/(k+'.log')).write_bytes(item[k])
        return item

    def verify(self, paths=None, collected=None):
        return v.verify(self.config, self.paths if paths is None else paths, collected,
                        None if collected is None else collected/'pub')

    def test_good(self):
        for i, stage in enumerate(v.STAGES, 1):
            report = self.verify(self.paths[:i])
            self.assertEqual(report['phase'], stage)
            self.assertEqual(report['preclient_producer'], 3)
        self.assertEqual(report['authenticated_xdpyinfo_status'], 0)
        self.assertFalse(report['xmessage_execution_verified'])
        self.assertNotIn('G02_', json.dumps(report))
        item = self.render(self.root)
        proof = self.verify(collected=self.root)
        validation = f.c.validate_g07(**item)
        self.assertEqual(proof['binding_sha256'], f.b.binding.binding_sha(self.pins))
        self.assertEqual(proof['validation_sha256'], v.digest(json.dumps(validation, sort_keys=True).encode()))
        self.assertEqual(proof['capture_producer'], 8)
        self.assertEqual(proof['requested_after_frame'], 3)

    def test_wrong_display_and_unapproved_echo_used_to_pass(self):
        for serial in (self.serial.replace(b'display=:0', b'display=:9'),
                       self.serial.replace(self.echo,b'wrong\r\n'),
                       self.serial.replace(self.echo,b'\r\n')):
            f.c.guest_evidence(serial)
            with self.assertRaises(ValueError):
                v.clients(serial, self.ok, 0)

    def test_incomplete_or_conflicting_client(self):
        for serial in (self.serial[:-1], self.serial+self.marker, self.serial+b'extra',
                       self.serial+b'G02_XMESSAGE_EXIT\r\n',
                       self.serial.replace(v.SEALS+self.marker, self.marker),
                       self.serial.replace(b'xdpyinfo=0', b'xdpyinfo=1'),
                       self.serial.replace(b'vt=2', b'vt=1')):
            with self.assertRaises(ValueError):
                v.clients(serial, self.ok, 0)

    def test_asynchronous_prompt(self):
        for after in (b'', f.b.PROMPT[:4], f.b.PROMPT, f.PROMPT):
            self.assertEqual(v.clients(self.serial+after, self.ok, 0)['display'], 0)
        v.clients(self.serial, self.ok.removesuffix(f.v.QUERY), 0)

    def test_existing_capture_cannot_date_pre_request_resource(self):
        # The old validator accepts this completed capture even if frame 3
        # was present already in the first non-atomic dispatch observation.
        example = self.render(self.root)
        proof = f.c.validate_g07(**example)
        self.assertFalse(proof['preclient_timing_independently_verified'])
        paths = [self.paths[0]]+[self.fixture(n, self.serial, self.new) for n in (10,11,12)]
        with self.assertRaisesRegex(ValueError, 'no new resource'):
            self.verify(paths, self.root)

    def test_boundary_and_prefix(self):
        for paths in (self.paths[:-1]+[self.paths[-2]],
                      self.paths[:1]+[self.fixture(15, self.serial, self.complete)],
                      self.paths[:2]+[self.paths[-1],self.paths[-2]],
                      self.paths[:2]+[self.fixture(8, self.serial, self.start+b'native-presenter frame=3')],
                      self.paths[:2]+[self.fixture(9, self.serial, self.start, memory=b'fork\n')],
                      self.paths[:2]+[self.fixture(10, self.serial, self.complete)],
                      self.paths[:2]+[self.fixture(11, self.serial, self.start.replace(b'producer=3',b'producer=2'))]):
            with self.assertRaises(ValueError):
                self.verify(paths)
        # Partial runner data on the clients observation is not the independent boundary.
        paths = self.paths.copy()
        paths[1] = self.fixture(12, self.serial, self.start[:-4])
        with self.assertRaises(ValueError):
            self.verify(paths[:2])  # would roll back before the ready prefix
        self.assertEqual(self.verify([paths[0], self.fixture(13, self.serial, self.start+b'nat'),
                                      self.fixture(14, self.serial, self.new)])['phase'], 'boundary')

    def test_no_cursor_credit_or_premature_readback(self):
        latest = self.new.replace(b'kind=resource cause=flush resource_frames=2 cursor_frames=0',
                                  b'kind=cursor cause=cursor resource_frames=1 cursor_frames=1')
        for n, runner in enumerate((latest, self.new.replace(b'frame=3 ', b'frame=4 '),
                                    self.new.replace(b'cause=flush', b'cause=disable'),
                                    self.new.replace(b'resource_frames=2', b'resource_frames=3'),
                                    self.new.replace(b'resource=2 cursor=0 readback=0 kind=resource cause=flush',
                                                     b'resource=2 cursor=0 readback=1 kind=resource cause=flush'),
                                    self.new+b'native-presenter capture=requested after_frame=3\n'), 10):
            with self.subTest(case=n), self.assertRaises(ValueError):
                self.verify(self.paths[:-1]+[self.fixture(n,self.serial+f.PROMPT,runner)])

    def test_capture_must_extend_and_have_one_request(self):
        req = b'native-presenter capture=requested after_frame=3\n'
        for change in (dict(baseline_raw=b'1\n'), dict(status=b'1\n'),
                       dict(serial=self.serial), dict(runner=self.complete.replace(req,req*2)),
                       dict(runner=self.complete.replace(b'frame=5 ',b'frame=6 ')),
                       dict(runner=self.complete.replace(b'readback=1', b'readback=0')),
                       dict(runner=self.complete.replace(b'kind=cursor',b'kind=resource')),
                       dict(runner=self.complete.replace(b'cpu_upload=0', b'cpu_upload=1'))):
            self.render(self.root, **change)
            with self.assertRaises(ValueError):
                self.verify(collected=self.root)
        for name in ('pub','frame.ppm.after','capture-status.txt.after'):
            self.render(self.root)
            (self.root/name).write_bytes(b'changed')
            with self.assertRaises(ValueError):
                self.verify(collected=self.root)


if __name__ == '__main__':
    unittest.main()
