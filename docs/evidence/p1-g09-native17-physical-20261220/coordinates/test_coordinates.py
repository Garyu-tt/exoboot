"""Coordinates and glyph masks only. Never create or alter any frame or photo."""
import ctypes as C
import hashlib
import json
import os
from pathlib import Path
import unittest

import marker_source as s

W, H = 1280, 720
N = W*H


def linked():
    """In-memory fields only. Invalid identity and absent pixels keep this non-operational."""
    record = sample()
    identity = dict(host_boot_id='unit', runner_pid=0, runner_starttime=0, start_utc='unit')
    record['binding'].update(identity)
    record.update(identity=identity, snapshot_atomic=False, live_owner_checked_here=False)
    record['validation'].update(preclient_producer=3)
    record['validation']['frame'].update(producer=8, requested_after_frame=3, frame=4)
    record['binding_sha256'] = hashlib.sha256(
        (json.dumps(record['binding'], sort_keys=True, indent=2)+'\n').encode()).hexdigest()
    report = dict(verified=True, phase='collected', publication_hashes_checked=True,
                  binding_sha256=record['binding_sha256'], ppm_sha256='fixture',
                  validation_sha256=hashlib.sha256(
                      json.dumps(record['validation'], sort_keys=True).encode()).hexdigest(),
                  capture_producer=8, requested_after_frame=3, preclient_producer=3,
                  observations={'ready':dict(producer=3),'clients':{},'boundary':dict(producer=3),
                                'resource':dict(frame=3,producer=6,last_resource_producer=6)})
    report.update(receipt_sha256=s.digest(b'unit'), authenticated_xdpyinfo_status=0,
                  xmessage_supervisor_dispatched=True, xmessage_execution_verified=False,
                  runtime_through_capture=dict(samples_checked=1), cache_through_capture=dict(pairs=1))
    return record, report


class ClientInterval(unittest.TestCase):
    def test_digest_and_cli_status(self):
        record, report = linked()
        raw = json.dumps(report).encode()
        received = s.interval_report(raw,s.digest(raw))
        s.link(record,received,'fixture')
        with self.assertRaises(ValueError):
            s.interval_report(raw+b'\n',s.digest(raw))
        other = b'{"verified":true,'+raw[1:]
        with self.assertRaises(ValueError):
            s.interval_report(other,s.digest(other))
        for key,value in [('verified',1),('phase','resource'),('publication_hashes_checked',False)]:
            data = json.dumps({**report,key:value}).encode()
            with self.subTest(field=key),self.assertRaises(ValueError):
                s.interval_report(data,s.digest(data))

    def test_require_complete_collection_report(self):
        _, report = linked()
        for key,value in [('receipt_sha256',None), ('receipt_sha256','short'),
                          ('authenticated_xdpyinfo_status',False), ('authenticated_xdpyinfo_status',1),
                          ('xmessage_supervisor_dispatched',False), ('xmessage_execution_verified',True),
                          ('runtime_through_capture',dict(samples_checked=0)),
                          ('cache_through_capture',dict(pairs=True)),
                          ('cache_through_capture',dict(pairs=2))]:
            data = json.dumps({**report,key:value}).encode()
            with self.subTest(field=key),self.assertRaises(ValueError):
                s.interval_report(data,s.digest(data))
        del report['receipt_sha256']
        data = json.dumps(report).encode()
        with self.assertRaises(ValueError):
            s.interval_report(data,s.digest(data))

    def test_no_other_binding_import_or_frame(self):
        for path, key, value in [((),'binding_sha256','changed'), ((),'snapshot_atomic',0),
                                  ((),'live_owner_checked_here',True), (('identity',),'runner_pid',False),
                                  (('binding',),'runner_starttime',1), (('validation',),'ppm_sha256','old'),
                                  (('validation','presenter'),'import','changed'),
                                  (('validation','frame'),'texture_id',18)]:
            record, report = linked()
            obj = record
            for name in path:
                obj = obj[name]
            obj[key] = value
            with self.subTest(field=key),self.assertRaises(ValueError):
                s.link(record,report,'fixture')
        record, report = linked()
        with self.assertRaises(ValueError):
            s.link(record,report,'other')

    def test_independent_boundary_and_request(self):
        for where,key,value in [('', 'preclient_producer',2), ('','capture_producer',9),
                                 ('','requested_after_frame',2), ('','validation_sha256','changed'),
                                 ('','binding_sha256','changed'), ('','ppm_sha256','other'),
                                 ('ready','producer',True), ('boundary','producer',6),
                                 ('resource','last_resource_producer',3), ('resource','producer',8),
                                 ('resource','frame',4)]:
            record, report = linked()
            obj = report['observations'][where] if where else report
            obj[key] = value
            with self.subTest(where=where,key=key),self.assertRaises(ValueError):
                s.link(record,report,'fixture')
        record, report = linked()
        del report['observations']['clients']
        with self.assertRaises(ValueError):
            s.link(record,report,'fixture')


def sample(width=1280, height=720, flags=1, crop=None):
    """Minimal synthetic fields for the join function. No usable collection or pixel data."""
    return dict(schema='g09-capture-collection-v1', sample='/run/p0/p1-stock-gpu-g09-01/sample-g09',
                runtime='/run/p0/p1-native17-physical-01/linux_direct16',
                binding=dict(argv_nul_sha256=s.ARGV, http_port=26417),
                publication_hashes_checked=True, static_capture_reread_equal=True,
                stored_identity_reread_equal=True,
                files={'frame.ppm':dict(bytes=2764816, sha256='fixture')},
                validation=dict(ppm_sha256='fixture', guest_markers_verified=True,
                    frame=dict(capture_source='composed-back-buffer', format='P6 RGB8 top-left',
                               presentation_confirmed=True, rotation=90, native_width=720,
                               native_height=1280, resource_id=3, texture_id=17,
                               crop=[0,0,W,H] if crop is None else crop),
                    presenter={'import': f'native-presenter import resource=3 texture=17 size={width}x{height} '
                                         f'format=2 flags={flags}'}))


class Coordinates(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.m = s.analyzer()
        fn = C.CDLL(os.environ['CHECK_SO']).coordinate_test
        fn.argtypes = [C.c_uint]*5 + [C.POINTER(C.c_uint32), C.c_size_t]
        fn.restype = C.c_int
        cls.probe = staticmethod(fn)

    def test_every_center(self):
        actual = (C.c_uint32*N)()
        expected = (C.c_uint32*N)(*(self.m.native_index(x,y,0) for y in range(H) for x in range(W)))
        for tw,th,left,top in ((W,H,0,0),(1399,811,57,38)):
            for flag in (0,1):
                with self.subTest(texture=(tw,th), y_0_top=flag):
                    self.assertEqual(self.probe(tw,th,left,top,flag,actual,N), 0)
                    self.assertEqual(bytes(actual), bytes(expected))
                    for x, y in ((0,0), (1279,0), (0,719), (1279,719), (40,40), (559,179)):
                        offset = actual[y*W+x]
                        self.assertEqual((offset//3 % H, offset//(3*H)), (719-y,x))
                        for incorrect in (1,2,3):
                            self.assertNotEqual(offset,self.m.native_index(x,y,incorrect))

    def test_mask_and_nonce(self):
        font = self.m.glyphs(Path(os.environ['P1_XFONT']).read_bytes(),False)
        self.assertTrue(self.m.XMSG.endswith('49bd56d30f5c4a7fa10b399bb32f6ee1'))
        rows = self.m.text_rows(font,self.m.XMSG)
        self.assertEqual((len(self.m.XMSG),len(rows),len(rows[0])),(71,13,426))
        self.assertEqual(sum(map(sum,rows)),993)
        self.assertEqual(s.digest(b''.join(rows)),
                         '94e2330f065c4018520b360b7ec29ea3c8403eeab6a6eb8d0c4f6639a8129d8e')
        self.assertEqual(sum(sum(row[-192:]) for row in rows),552)
        points = (C.c_uint32*N)()
        self.assertEqual(self.probe(W,H,0,0,1,points,N),0)
        # Three possible origins within the requested area. No assumption
        # about the actual glyph origin chosen by Xt or the window manager.
        for x0,y0 in ((40,40),(57,52),(134,167)):
            ink = {(x0+x,y0+y) for y,row in enumerate(rows) for x,bit in enumerate(row) if bit}
            expect = {(719-y,x) for x,y in ink}
            observed = {points[y*W+x]//3 for x,y in ink}
            self.assertEqual({(p%H,p//H) for p in observed},expect)
            self.assertEqual(len(observed),993)
            self.assertTrue(all(540 <= col <= 679 and 40 <= row <= 559 for col,row in expect))

    def test_crop_and_y_origin(self):
        for flag, first, last in [(0,38,757), (1,772,53)]:
            selected = s.selection(sample(1399,811,flag,[57,38,W,H]), 'fixture')
            self.assertFalse(selected['full_texture'])
            self.assertEqual(s.texel(selected,0,0),(57,first))
            self.assertEqual(s.texel(selected,1279,719),(1336,last))
            with self.assertRaises(ValueError):
                s.texel(selected,1280,0)
        self.assertTrue(s.selection(sample(),'fixture')['full_texture'])

    def test_reject_incompatible_metadata(self):
        for receipt in (sample(crop=[0,0,640,360]), sample(crop=[0,1,W,H]),
                        sample(crop=[False,0,W,H]), sample(1280,719), sample(flags=2)):
            with self.assertRaises(ValueError):
                s.selection(receipt, 'fixture')
        for field,value in [('texture_id',18), ('resource_id',5), ('rotation',270),
                            ('native_width',1280), ('presentation_confirmed',1)]:
            receipt = sample()
            receipt['validation']['frame'][field] = value
            with self.assertRaises(ValueError):
                s.selection(receipt, 'fixture')
        with self.assertRaises(ValueError):
            s.selection(sample(),'other')

    def test_refuse_g08_origin(self):
        for key,value in [('schema','g08-capture-collection-v1'),
                          ('sample','/run/p0/p1-stock-gpu-g08-01/sample-g08'),
                          ('runtime','/run/p0/p1-native16-physical-01/linux_direct16'),
                          ('http_port',26416), ('http_port',26417.0),
                          ('argv_nul_sha256','0878ff285250143f465b0769c119f86311529b3f861525aa93f35ded00e7b2a8')]:
            receipt = sample()
            obj = receipt['binding'] if key in receipt['binding'] else receipt
            obj[key] = value
            with self.subTest(field=key), self.assertRaises(ValueError):
                s.selection(receipt, 'fixture')

    def test_require_publication_and_repeated_reads(self):
        for key in ('publication_hashes_checked', 'static_capture_reread_equal',
                    'stored_identity_reread_equal'):
            for value in (1, False, 'true', None):
                record = sample()
                record[key] = value
                with self.assertRaises(ValueError):
                    s.selection(record, 'fixture')

    @unittest.skipUnless(os.environ.get('G01_SAMPLE'), 'historical G01 reference')
    def test_archived_g01_geometry_has_no_g09_marker(self):
        root = Path(os.environ['G01_SAMPLE'])
        ppm = s.read(root / 'capture-01/frame.ppm', 2764816)
        self.assertEqual(hashlib.sha256(ppm).hexdigest(),
                         '7677f26fb783deb4dac9247f684a0b6612751255e5d941892d826f23dcbe7a80')
        metadata = json.loads(s.read(root / 'capture-01/frame.json', 4096),
                              object_pairs_hook=s.pairs)
        self.assertEqual(metadata['crop'], [0, 0, W, H])
        self.assertEqual((metadata['resource_id'], metadata['texture_id']), (2, 1))
        line = b'native-presenter import resource=2 texture=1 size=1280x720 format=2 flags=1'
        self.assertIn(line, s.read(root / 'runner.log', 16 << 20).splitlines())
        width, height, rgb = self.m.ppm(ppm)
        self.assertEqual((width, height), (H, W))
        font = self.m.glyphs(s.read(Path(os.environ['P1_XFONT']), 1 << 20), False)
        with self.assertRaisesRegex(ValueError, 'no unique complete stock'):
            self.m.x_check(rgb, font)

    def test_rotation_and_reflection(self):
        m = self.m
        for code in range(8):
            origin, right, down = [m.unit_map(code,*point) for point in ((0,0),(1,0),(0,1))]
            a,b = right[0]-origin[0],right[1]-origin[1]
            c,d = down[0]-origin[0],down[1]-origin[1]
            self.assertEqual(a*d-b*c, 1 if code in (0,3,5,6) else -1)
        for i,expected in enumerate(['cw90','anti_transpose','transpose','ccw90']):
            self.assertEqual(s.classify(m,i)['guest_to_native'],expected)
            self.assertEqual(s.classify(m,i)['matches_requested_orientation'],i==0)
        self.assertEqual(s.classify(m,0)['guest_to_handheld_if_unmodified'],'upright')
        # A G03-like net mapping, conditional on a correct clockwise buffer.
        # A swap after that buffer would present guest (u,1-v) in portrait.
        self.assertEqual(m.PANEL[m.compose(5,4)], 'mirror_top_bottom')
        self.assertEqual(m.PANEL[m.compose(2,6)], 'anti_transpose')
        self.assertEqual(m.PANEL[m.compose(6,7)], 'mirror_top_bottom')


if __name__ == '__main__':
    unittest.main()
