"""Transient G12-shaped scalars and arrays. No observations, device or network."""
from copy import deepcopy
from pathlib import Path
import json
import sys
import unittest
from unittest.mock import patch

import readback_geometry as r

import test_marker as shape

TOKEN = shape.TOKEN
RAW = b"# synthetic, intentionally not executable\nNONCE = '"+TOKEN.encode()+b"'\n"
SYNTHETIC_END = '2099-12-31T23:59:58Z'
START = '2100-01-01T00:00:00Z'
MODULES = ('bind_g12_reader', 'check_collection', 'collect_g12_capture', 'g12_binding',
           'g12_templates', 'g12_timeline_02', 'verify_g12_client_interval',
           'verify_g12_prefix', 'verify_g12_readiness', 'verify_g12_setup',
           'verify_g12_xorg', 'verify_physical_g12')


def h(label):
    return r.digest(('synthetic '+label).encode())


def objects():
    pins = dict(runner_pid=73, runner_starttime=28777577, server_pid=74,
                server_starttime=28777579, http_port=26420, host_boot_id=r.BOOT,
                start_utc=START, native18_sha256=r.NATIVE18, launcher_sha256=h('launcher'),
                argv_nul_sha256=r.ARGV)
    contract = dict(schema='g12-offline-sources-v1', observer_sha256=h('observer'),
                    sources={k+'.py':h(k) for k in MODULES}, **{k:pins[k] for k in r.BUILD})
    contract['sources']['g12_binding.py'] = r.digest(RAW)
    config = dict(schema='p1-g12-offline-proof-v1', binding=pins, supervisor_pid=75,
                  observer_identity_sha256=h('observer id'))
    owner = r.digest(json.dumps(config,sort_keys=True).encode())
    config['anchors'] = {k:dict(stage=k, owner_sha256=owner, snapshot_sha256=h(k))
                         for k in ('prompt','readiness')}
    binding = r.digest((json.dumps(pins, sort_keys=True, indent=2)+'\n').encode())
    obs = {k:dict(snapshot_sha256=h(k), observed_utc=f'2100-01-01T00:00:0{i}.000000+00:00')
           for i,k in enumerate(('ready','clients','boundary','resource'))}
    for k,n,p,res in [('ready',3,4,2), ('boundary',3,4,2), ('resource',5,8,3)]:
        obs[k].update(frame=n, producer=p, last_resource_producer=p,resource_frames=res)
    obs['resource'].update(capture_frame=5,capture_producer=8,capture_consumer=8,
                           capture_resource_id=2,capture_resource_frame=3,requested_after_frame=3)
    review = dict(verified=True, phase='collected', owner_sha256=owner, binding_sha256=binding,
                  publication_hashes_checked=True, snapshot_atomic=False, live_owner_checked=False,
                  authenticated_xdpyinfo_status=0, xmessage_supervisor_dispatched=True,
                  xmessage_execution_verified=False, visual_content_reviewed=False,
                  physical_panel_observed=False, guest_3d_confirmed=False, display=0, vt=2,
                  observations=obs, runtime_through_capture={'samples_checked':2},
                  cache_through_capture={'pairs':2}, preclient_producer=4, capture_producer=8,
                  requested_after_frame=3, runner_sha256=h('runner'), serial_sha256=h('serial'))
    markers = [
        f'G02_GUEST_READINESS_BEGIN nonce={TOKEN} records=/run/p1-g02-original-xorg-01',
        'G02_XORG_HELP_STREAM stream=stdout bytes=0',
        'G02_XORG_HELP_STREAM_END stream=stdout',
        'G02_XORG_HELP_STREAM stream=stderr bytes=6666',
        'G02_XORG_HELP_STREAM_END stream=stderr',
        'G02_XORG_HELP_STATUS status=0 timeout_guest_seconds=60',
        f'G02_GUEST_READINESS_COMPLETE nonce={TOKEN} records=/run/p1-g02-original-xorg-01 '
        'server_started=false frame_claimed=false original_root_writable=false',
        'G12_XORG_SEALED',
        f'G02_XORG_START_DISPATCHED nonce={TOKEN} records=/run/p1-g02-original-xorg-01/root/run/g02-x11-01 '
        'ready=false frame_claimed=false',
        f'G02_STATUS_READY nonce={TOKEN}',
        f'G02_XORG_CLIENT_DISPATCHED nonce={TOKEN} display=:0 vt=2 authenticated_xdpyinfo=0 '
        'records=/run/p1-g02-original-xorg-01/root/run/g02-x11-01/clients-01 frame_claimed=false']
    guest = dict(display=0, vt=2, xdpyinfo_status=0, xorg_help_status=0, guest_manifest_checks=2,
                 xmessage_supervisor_dispatched=True, xmessage_execution_verified=False, markers=markers)
    presenter = dict(view=r.VIEW, open=r.OPEN,
        configured='native-presenter capture=configured trigger=SIGUSR2 pid=73 rgba_bytes=3686400 '
                   'physical_panel_observed=false performance_measurement=false',
        requested='native-presenter capture=requested after_frame=3',
        complete='native-presenter capture=complete frame=5 resource=2 producer=8 consumer=8 '
                 'files=frame.ppm,frame.json physical_panel_observed=false performance_measurement=false',
        baseline='native-presenter frame=3 producer=4 consumer=4 resource=2 cursor=0 readback=0 '
                             'kind=resource cause=flush resource_frames=2 cursor_frames=0 clear_frames=1',
        capture='native-presenter frame=5 producer=8 consumer=8 resource=2 cursor=1 readback=1 '
                'kind=resource cause=flush resource_frames=3 cursor_frames=1 clear_frames=1')
    presenter['import'] = 'native-presenter import resource=2 texture=9 size=1280x720 format=1 flags=0'
    frame = dict(schema='p1-hoag-virtual-capture-v1', view=[1280,720], flip_y=1, rotation=0,
                 native_width=720, native_height=1280, kind='resource', presentation_confirmed=True,
                 format='P6 RGB8 top-left', capture_source='composed-back-buffer', pixel_bytes=2764800,
                 physical_panel_observed=False, performance_measurement=False, capture_uploaded_pixels=False,
                 resource_id=2, texture_id=9, cursor_resource_id=1, crop=[0,0,1280,720],
                 frame=5, producer=8, consumer=8, requested_after_frame=3, resource_frame=3, cause='flush',
                 request_seen_monotonic=[300000,42],confirmed_monotonic=[300001,12])
    validation = dict(frame=frame, presenter=presenter, guest=guest, guest_markers_verified=True,
                      preclient_producer=4, visual_content_reviewed=False, physical_panel_observed=False,
                      guest_3d_acceleration_verified=False, pixel_digest_supplied_by_presenter=False)
    receipt = dict(schema='g12-capture-collection-v1', reader_sha256=r.READER, sample=r.SAMPLE,
                   runtime=r.RUNTIME, binding=deepcopy(pins), binding_sha256=binding, snapshot_atomic=False,
                   live_owner_checked_here=False, publication_hashes_checked=True,
                   static_capture_reread_equal=True, stored_identity_reread_equal=True,
                   identity={k:pins[k] for k in r.IDENTITY}, validation=validation,
                   private_source_hashes={k+'.log':dict(bytes=200,sha256=h(k)) for k in ('runner','serial')})
    static = {'capture-status.txt':b'0\n', 'preclient-producer.txt':b'4\n',
              'capture-request.txt':(f'nonce={TOKEN}\npid=73\nstarttime=28777577\n'
                                     f'signal=SIGUSR2\nbinding_sha256={binding}\n').encode()}
    return contract, config, review, receipt, static


class Adapter(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.frame = shape.fixture()

    def setUp(self):
        stub = patch.multiple(r, G11_END_UTC=SYNTHETIC_END, NONCE_SHA256=r.digest(TOKEN.encode()))
        stub.start()
        self.addCleanup(stub.stop)
        self.contract, self.cfg, self.report, self.receipt, self.data = objects()
        self.v = self.receipt['validation']
        self.f = self.v['frame']
        self.p = self.v['presenter']
        self.data['frame.ppm'] = self.frame
        self.source = RAW

    def check(self, alter=None, wrong_pin=None):
        # Re-seal the mock lower layers even after a mutation so inner checks run.
        self.data['frame.json'] = r.canonical(self.f)
        self.receipt['files'] = {k:{'bytes':len(v), 'sha256':r.digest(v)} for k,v in self.data.items()}
        self.v['ppm_sha256'] = self.report['ppm_sha256'] = r.digest(self.data['frame.ppm'])
        self.report['validation_sha256'] = r.digest(r.canonical(self.v))
        raw = r.canonical(self.receipt)
        self.report['receipt_sha256'] = r.digest(raw)
        files = {**self.data, 'receipt.json':raw, 'source':self.source,
                 'font':shape.FONT_BYTES, 'contract':r.canonical(self.contract),
                 'review':r.canonical(self.report), 'config':r.canonical(self.cfg)}
        args = {k:Path(k) for k in ('config','contract','review')}
        args.update({k+'_sha256':r.digest(files[k]) for k in args})
        if wrong_pin:
            args[wrong_pin+'_sha256'] = h('wrong')
        if alter:
            files[alter] = bytes([files[alter][0]^1])+files[alter][1:]
        real_read = r.read
        def fake_read(path, limit):
            if path.name == 'marker_source.py':
                return real_read(path, limit)
            self.assertLessEqual(len(files[path.name]), limit)
            return files[path.name]
        with patch.object(r, 'read', fake_read):
            return r.verify(**args, binding_source=Path('source'), collected=Path('synthetic'), font=Path('font'))

    def test_scoped_success(self):
        data = self.check()
        self.assertTrue(data['verified'])
        self.assertEqual(data['geometry']['guest_to_native'], 'mirror_top_bottom')
        for key in ('physical_panel_confirmed','guest_3d_confirmed'):
            self.assertFalse(data[key])
        for hidden in (TOKEN, r.BOOT, START, 'G02_', 'pid=', 'SIGUSR2'):
            self.assertNotIn(hidden, json.dumps(data))

    def test_wrong_bytes(self):
        for key in ('config','contract','review'):
            with self.subTest(key=key), self.assertRaises(ValueError):
                self.check(wrong_pin=key)
        for key in (*r.STATIC, 'receipt.json', 'source'):
            with self.subTest(key=key), self.assertRaises(ValueError):
                self.check(alter=key)
        with self.assertRaises(ValueError):
            r.parse(b'{"view":1,"view":1}')

    def test_reader_scope_and_order(self):
        for obj,k,bad in [
                (self.contract,'native18_sha256',h('other')),
                (self.contract,'argv_nul_sha256',h('old argv')),
                (self.cfg,'observer_identity_sha256',h('other')),
                (self.receipt['identity'],'runner_pid',74),
                (self.receipt['binding'],'runner_starttime',False),
                (self.receipt,'schema','g09-capture-collection-v1'),
                (self.report,'verified',1), (self.report,'phase','resource'),
                (self.report,'publication_hashes_checked',False),
                (self.report,'cache_through_capture',dict(pairs=True)),
                (self.report,'xmessage_execution_verified',True),
                (self.report,'serial_sha256',h('other')),
                (self.report['observations']['boundary'],'producer',5),
                (self.report['observations']['resource'],'frame',4),
                (self.report['observations']['ready'],'observed_utc',SYNTHETIC_END),
                (self.report['observations']['clients'],'snapshot_sha256',h('ready')),
                (self.v['guest'],'xdpyinfo_status',False),
                (self.data,'capture-status.txt',b'1\n'),
                (self.data,'capture-request.txt',self.data['capture-request.txt'].replace(b'73',b'76')),
                (self.data,'preclient-producer.txt',b'2\n')]:
            with self.subTest(key=k), patch.dict(obj, {k:bad}), self.assertRaises(ValueError):
                self.check()

    def test_tampered_nonce(self):
        markers = self.v['guest']['markers']
        for i in (0,6,8,9,10):
            with self.subTest(index=i), patch.dict(self.v['guest'],
                    markers=[s if j!=i else s.replace(TOKEN,'0'*32) for j,s in enumerate(markers)]), \
                    self.assertRaises(ValueError):
                self.check()
        self.source = RAW.replace(TOKEN.encode(), b'0123456789abcdef'*2)
        self.contract['sources']['g12_binding.py'] = r.digest(self.source)
        with self.assertRaises(ValueError):
            self.check()

    def test_virtual_and_frame_conflicts(self):
        for k,bad in [('view',[1280,720.0]), ('flip_y',True), ('flip_y',0), ('rotation',90),
                      ('schema','p1-composed-resource-capture-v1'), ('native_width',1280),
                      ('kind','cursor'), ('cause','cursor'), ('resource_id',5), ('texture_id',2),
                      ('crop',[1,0,1280,720]), ('capture_uploaded_pixels',True),
                      ('requested_after_frame',2), ('producer',7), ('resource_frame',2)]:
            with self.subTest(field=k), patch.dict(self.f, {k:bad}), self.assertRaises(ValueError):
                self.check()
        for k,old,new in [('import','flags=0','flags=3'), ('import','texture=9','texture=29'),
                          ('view','flip_y=1','flip_y=0'), ('open','rotation=0','rotation=90'),
                          ('configured','pid=73','pid=71'), ('complete','producer=8','producer=7'),
                          ('capture','readback=1','readback=0'),
                          ('baseline','producer=4','producer=3'),
                          ('baseline','readback=0','readback=1'),
                          ('baseline','cause=flush','cause=disable')]:
            with self.subTest(field=k), patch.dict(self.p, {k:self.p[k].replace(old,new)}), \
                    self.assertRaises(ValueError):
                self.check()

    def test_missing_closure_or_nonce_pin(self):
        for key,bad in [('G11_END_UTC',None),('G11_END_UTC',START),('NONCE_SHA256',h('other'))]:
            with self.subTest(field=key), patch.object(r,key,bad), self.assertRaises(ValueError):
                self.check()

    def test_first_resource_exactly(self):
        obs = self.report['observations']
        for k,bad in [('producer',9),('frame',6),('resource_frames',3),('last_resource_producer',3)]:
            for role in ('ready','boundary'):
                with self.subTest(role=role,key=k), patch.dict(obs[role],{k:bad}), self.assertRaises(ValueError):
                    self.check()
        for k,bad in [('producer',7),('frame',4),('last_resource_producer',7),('resource_frames',4),
                      ('capture_producer',9),('capture_consumer',9),('capture_frame',4),
                      ('capture_resource_id',3),('capture_resource_frame',4),('requested_after_frame',4)]:
            with self.subTest(key=k), patch.dict(obs['resource'],{k:bad}), self.assertRaises(ValueError):
                self.check()
        with patch.dict(self.p, pre_request_resource=self.p['baseline']), self.assertRaises(ValueError):
            self.check()
        # A self-consistent later resource was preceded by one missed flush.
        with patch.dict(self.p,capture=self.p['capture'].replace(
                'resource_frames=3 cursor_frames=1','resource_frames=4 cursor_frames=0')), \
             patch.dict(obs['resource'],capture_resource_frame=4,resource_frames=4), \
             patch.dict(self.f,resource_frame=4), self.assertRaises(ValueError):
            self.check()

    def test_quiescent_boundary_then_capture_and_clear(self):
        # A later disable increases frame/producer but not last_resource_producer.
        with patch.dict(self.report['observations']['resource'],frame=7,producer=10):
            self.assertTrue(self.check()['verified'])
        for field in ('producer','frame'):
            with patch.dict(self.report['observations']['resource'],{field:12}), self.assertRaises(ValueError):
                self.check()

    def test_baseline_state_and_later_progress(self):
        obs = self.report['observations']
        cases = [('cursor','cursor',2,1,0), ('clear','disable',0,0,1), ('clear','reset',0,0,1)]
        for kind,cause,rid,cursor,clears in cases:
            row = (f'native-presenter frame=3 producer=4 consumer=4 resource={rid} cursor=0 readback=0 '
                   f'kind={kind} cause={cause} resource_frames=2 cursor_frames={cursor} clear_frames={clears}')
            with self.subTest(cause=cause), patch.dict(self.p, baseline=row), \
                 patch.dict(obs['ready'],last_resource_producer=3), \
                 patch.dict(obs['boundary'],last_resource_producer=3), \
                 patch.dict(obs['resource'],frame=8,producer=13,resource_frames=5,last_resource_producer=12):
                self.assertTrue(self.check()['verified'])

    def test_time_and_mixed_markers(self):
        for bad in ([300000,41],[300001,1000000000],[True,10],[-1,0]):
            with patch.dict(self.f,confirmed_monotonic=bad), self.assertRaises(ValueError):
                self.check()
        self.v['guest']['markers'].append('G10_XORG_SEALED')
        with self.assertRaises(ValueError):
            self.check()

    def test_resealed_frame_content(self):
        for frame,reason in [(shape.fixture(code=0),'different_orientation'),
                             (shape.fixture(token=TOKEN[:-1]+'1'),'wrong_nonce'),
                             (shape.fixture(cover=(385,50,430,68)),'nonce_unreadable')]:
            self.data['frame.ppm'] = frame
            result = self.check()
            self.assertTrue(result['sealed_collection_linked'])
            self.assertFalse(result['verified'])
            self.assertEqual(result['geometry']['result'], reason)

    def test_crop_and_origin(self):
        self.data['frame.ppm'] = shape.fixture(linear=False)
        self.f['crop'] = [57,38,1280,720]
        self.p['import'] = self.p['import'].replace('1280x720','1399x811').replace('flags=0','flags=1')
        result = self.check()
        self.assertTrue(result['verified'])
        self.assertEqual(result['geometry']['expected_filter'], 'nearest')
        self.assertEqual(result['geometry']['logical_storage_indices'][0], [114,720])


if __name__ == '__main__':
    unittest.main()
