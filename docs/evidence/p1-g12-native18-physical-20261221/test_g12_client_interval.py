"""Synthetic snapshots only. No delivery, process inspection, signals or network."""
import json
import unittest
from unittest.mock import patch

import test_g12_proofs as f
import g12_interval_fixture as t
import verify_g12_client_interval as v


class Interval(unittest.TestCase):
    fixture, save, anchor = f.Chain.fixture, f.Chain.save, f.Chain.anchor
    patch = f.Chain.patch

    def setUp(self):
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
        self.start = self.complete.split(b'native-presenter import resource=1')[0]
        self.new = self.complete.split(b'native-presenter capture=requested')[0]
        self.paths = [self.fixture(4, self.ok, self.start),
                      self.fixture(5, self.serial, self.start),
                      self.fixture(6, self.serial+f.PROMPT, self.start),
                      self.fixture(7, self.serial+f.PROMPT, self.complete)]

    def render(self, path, **changes):
        item = t.fixture()
        item.update(pins=self.pins, request=f.b.binding.intent(self.pins),
                    serial=self.serial+f.PROMPT, runner=self.complete)
        item.update(changes)
        files = dict(zip(f.c.STATIC_CAPTURE, (item[k] for k in
            ('meta_raw','ppm','request','status','baseline_raw'))))
        root = f.b.binding.SAMPLE.rsplit('/',1)[0]+'/live-http-01/'
        publication = [v.digest(data)+'  '+root+name for name, data in files.items()]
        (path/'pub').write_bytes(('\n'.join(publication+['G12_EXPORT_LINKED_5'])+'\n').encode())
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
            self.assertEqual(report['preclient_producer'], 4)
        self.assertEqual(report['authenticated_xdpyinfo_status'], 0)
        self.assertFalse(report['xmessage_execution_verified'])
        self.assertNotIn('G02_', json.dumps(report))
        item = self.render(self.root)
        proof = self.verify(collected=self.root)
        validation = f.c.validate_g12(**item)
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

    def test_existing_capture_cannot_date_boundary(self):
        item = self.render(self.root)
        proof = f.c.validate_g12(**item)
        self.assertFalse(proof['preclient_timing_independently_verified'])
        self.assertNotIn('pre_request_resource', proof['presenter'])
        self.assertIn('producer=4 ', proof['presenter']['baseline'])
        early = self.start.split(b'native-presenter frame=3')[0]
        paths = [self.fixture(10, self.ok, early), self.fixture(11, self.serial, self.start),
                 self.fixture(12, self.serial, self.new)]
        with self.assertRaisesRegex(ValueError, 'changed preclient baseline'):
            self.verify(paths)

    def test_same_call_without_cursor_and_later_frame(self):
        # The very first flush can consume the pending request. A later swap
        # can already be visible in the independent fourth observation.
        prefix = self.complete.split(b'native-presenter frame=4 ')[0]
        swap = self.complete[self.complete.index(b'native-presenter frame=5 '):]
        swap = swap.replace(b'frame=5 ', b'frame=4 ').replace(b'cursor_frames=1', b'cursor_frames=0')
        after = (b'native-presenter frame=5 producer=10 consumer=11 resource=2 cursor=1 readback=0 '
                 b'kind=resource cause=flush resource_frames=4 cursor_frames=0 clear_frames=1\n')
        raw = prefix + swap + after
        item = self.render(self.root, runner=raw, meta_raw=json.dumps(dict(t.META, frame=4)).encode())
        self.assertEqual(f.c.validate_g12(**item)['frame']['frame'], 4)
        result = self.verify(self.paths[:3]+[self.fixture(8, self.serial+f.PROMPT, raw)], self.root)
        o = result['observations']
        self.assertEqual(o['ready']['producer'], o['boundary']['producer'])
        self.assertEqual(o['ready']['resource_frames'], 2)
        self.assertEqual(o['resource']['capture_resource_frame'], 3)
        self.assertEqual(o['resource']['resource_frames'], 4)
        self.assertEqual(o['resource']['capture_frame'], 4)
        self.assertEqual(o['resource']['requested_after_frame'], 3)
        self.assertEqual(o['resource']['capture_producer'], 8)
        self.assertEqual(o['resource']['last_resource_producer'], 10)
        self.assertFalse(result['visual_content_reviewed'] or result['xmessage_execution_verified'])

    def test_request_after_newer_resource_or_cursor(self):
        item = self.render(self.root)
        self.assertEqual(f.c.validate_g12(**item)['preclient_producer'], 4)
        # Exact G10 timing. A new resource was already presented before
        # acceptance, then a later resource was captured correctly.
        with self.assertRaises(ValueError):
            f.c.validate_g12(**dict(item, baseline_raw=b'3\n'))
        with self.assertRaises(ValueError):
            v.capture.observation(self.complete, self.pins['runner_pid'], 3)
        request = b'native-presenter capture=requested after_frame=3\n'
        lines = self.complete.splitlines(keepends=True)
        i = lines.index(request)
        lines[i:i+2] = [lines[i+1], request.replace(b'=3', b'=4')]
        raw = b''.join(lines)
        meta = json.dumps(dict(t.META, requested_after_frame=4)).encode()
        with self.assertRaises(ValueError):
            f.c.validate_g12(**dict(item, runner=raw, meta_raw=meta))
        with self.assertRaises(ValueError):
            self.verify(self.paths[:3]+[self.fixture(8, self.serial+f.PROMPT, raw)])

    def test_boundary_can_be_cursor_or_clear(self):
        for kind, cause, rid in (('cursor', 'cursor', 2), ('clear', 'disable', 0), ('clear', 'reset', 0)):
            term = (f'native-presenter frame=4 producer=7 consumer=7 resource={rid} cursor=0 readback=0 '
                    f'kind={kind} cause={cause} resource_frames=2 cursor_frames={int(kind=="cursor")} '
                    f'clear_frames={1+int(kind=="clear")}\n').encode()
            note = v.capture.observation(self.start+term, self.pins['runner_pid'])
            self.assertEqual((note['producer'], note['last_resource_producer'], note['resource_frames']), (7,4,2))

    def test_foreign_request_or_guest(self):
        item = self.render(self.root)
        for key in ('runner_pid', 'server_pid'):
            pins = {**item['pins'], key:500007}
            with self.assertRaises(ValueError):
                f.c.validate_g12(**dict(item, pins=pins))
        for row in (b'G11_XORG_SEALED', b'/run/g11/readiness.sh: OK', b'G10_XORG_SEALED', b'/run/g10/readiness.sh: OK',
                    f.b.binding.PREVIOUS_NONCE.encode(), b'G12_XORG_REFUSED'):
            # The collector rejects actual guest records. The interval reader
            # separately rejects text spliced onto the unfinished prompt.
            with self.subTest(row=row, position='record'), self.assertRaises(ValueError):
                f.c.validate_g12(**dict(item, serial=self.serial+row+b'\r\n'))
            with self.subTest(row=row, position='prompt'), self.assertRaises(ValueError):
                v.clients(item['serial']+row+b'\r\n', self.ok, 0)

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
        req = b'native-presenter capture=requested after_frame=3\n'
        cursor_only = self.complete.split(b'native-presenter frame=5')[0]
        failure = b'native-presenter capture=failed stage=closed_without_resource code=125\n'
        complete = self.complete.splitlines(keepends=True)[-1]
        bad = [self.new, self.new+req, cursor_only, cursor_only+failure,
               self.complete[:-1], self.complete[:-len(complete)], self.complete+complete,
               self.complete.replace(req,req*2), self.complete.replace(req,b''),
               self.complete.replace(req,req+b'native-presenter import resource=1 texture=6 size=64x64 format=2 flags=1\n')]
        for old, new in [
            (b'frame=4 ', b'frame=5 '), (b'cause=flush resource_frames=3', b'cause=disable resource_frames=3'),
            (b'resource_frames=3', b'resource_frames=4'), (b'readback=1', b'readback=0'),
            (b'readback=0 kind=cursor', b'readback=1 kind=cursor'),
            (b'kind=cursor cause=cursor resource_frames=2 cursor_frames=1',
             b'kind=resource cause=flush resource_frames=3 cursor_frames=0'),
            (b'cursor=1 readback=1', b'cursor=7 readback=1'),
            (b'resource=2 cursor=1 readback=1', b'resource=0 cursor=1 readback=1'),
            (b'producer=8 consumer=8 files=', b'producer=8 consumer=9 files='),
            (b'producer=8 consumer=8', b'producer=8 consumer=7'),
            (b'after_frame=3', b'after_frame=4')]:
            self.assertIn(old, self.complete)
            bad.append(self.complete.replace(old, new))
        for n, runner in enumerate(bad, 10):
            with self.subTest(case=n), self.assertRaises(ValueError):
                self.verify(self.paths[:-1]+[self.fixture(n,self.serial+f.PROMPT,runner)])

    def test_reset_requires_new_import(self):
        clear = (b'native-presenter frame=4 producer=7 consumer=7 resource=0 cursor=0 readback=0 '
                 b'kind=clear cause=reset resource_frames=2 cursor_frames=0 clear_frames=2\n')
        imports = b''.join(x for x in self.complete.splitlines(keepends=True)
                           if x.startswith(b'native-presenter import '))
        prefix = self.complete.split(b'native-presenter frame=4 ')[0] + clear
        swap = self.complete[self.complete.index(b'native-presenter frame=5 '):]
        swap = swap.replace(b'cursor_frames=1 clear_frames=1', b'cursor_frames=0 clear_frames=2')
        with self.assertRaises(ValueError):
            v.capture.observation(prefix+swap, self.pins['runner_pid'], 4)
        note = v.capture.observation(prefix+imports+swap, self.pins['runner_pid'], 4)
        self.assertEqual(note['capture_producer'], 8)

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
