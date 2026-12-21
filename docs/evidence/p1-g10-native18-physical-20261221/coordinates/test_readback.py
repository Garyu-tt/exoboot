"""Transient G10-shaped scalars and arrays. No observations, device or network."""
from copy import deepcopy
from pathlib import Path
import json
import sys
import unittest
from unittest.mock import patch

import readback_geometry as r

G = r.HERE if (r.HERE/'test_marker.py').exists() else r.HERE.parent/'g10-geometry'
sys.path.insert(0, str(G))
import test_marker as shape

TOKEN = shape.TOKEN
RAW = b"# synthetic, intentionally not executable\nNONCE = '"+TOKEN.encode()+b"'\n"
START = '2026-12-20T23:26:17Z'
MODULES = ('bind_g10_reader', 'check_collection', 'collect_g10_capture', 'g10_binding',
           'g10_templates', 'g10_timeline_02', 'verify_g10_client_interval',
           'verify_g10_prefix', 'verify_g10_readiness', 'verify_g10_setup',
           'verify_g10_xorg', 'verify_physical_g10')


def h(label):
    return r.digest(('synthetic '+label).encode())


def objects():
    pins = dict(runner_pid=73, runner_starttime=24789617, server_pid=74,
                server_starttime=24789619, http_port=26418, host_boot_id=r.BOOT,
                start_utc=START, native18_sha256=h('native'), launcher_sha256=h('launcher'),
                argv_nul_sha256=r.ARGV)
    contract = dict(schema='g10-offline-sources-v1', observer_sha256=h('observer'),
                    sources={k+'.py':h(k) for k in MODULES}, **{k:pins[k] for k in r.BUILD})
    contract['sources']['g10_binding.py'] = r.digest(RAW)
    config = dict(schema='p1-g10-offline-proof-v1', binding=pins, supervisor_pid=75,
                  observer_identity_sha256=h('observer id'))
    owner = r.digest(json.dumps(config,sort_keys=True).encode())
    config['anchors'] = {k:dict(stage=k, owner_sha256=owner, snapshot_sha256=h(k))
                         for k in ('prompt','readiness')}
    binding = r.digest((json.dumps(pins, sort_keys=True, indent=2)+'\n').encode())
    obs = {k:dict(snapshot_sha256=h(k), observed_utc=f'2026-12-21T00:00:0{i}.000000+00:00')
           for i,k in enumerate(('ready','clients','boundary','resource'))}
    for k,n,p in [('ready',2,3), ('boundary',2,3), ('resource',3,4)]:
        obs[k].update(frame=n, producer=p, last_resource_producer=p)
    review = dict(verified=True, phase='collected', owner_sha256=owner, binding_sha256=binding,
                  publication_hashes_checked=True, snapshot_atomic=False, live_owner_checked=False,
                  authenticated_xdpyinfo_status=0, xmessage_supervisor_dispatched=True,
                  xmessage_execution_verified=False, visual_content_reviewed=False,
                  physical_panel_observed=False, guest_3d_confirmed=False, display=0, vt=2,
                  observations=obs, runtime_through_capture={'samples_checked':2},
                  cache_through_capture={'pairs':2}, preclient_producer=3, capture_producer=8,
                  requested_after_frame=3, runner_sha256=h('runner'), serial_sha256=h('serial'))
    markers = [
        f'G02_GUEST_READINESS_BEGIN nonce={TOKEN} records=/run/p1-g02-original-xorg-01',
        f'G02_GUEST_READINESS_COMPLETE nonce={TOKEN} records=/run/p1-g02-original-xorg-01 '
        'server_started=false frame_claimed=false original_root_writable=false',
        'G10_XORG_SEALED',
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
        pre_request_resource='native-presenter frame=3 producer=4 consumer=4 resource=2 cursor=0 readback=0 '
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
                 request_seen_monotonic=[250000,42],confirmed_monotonic=[250001,12])
    validation = dict(frame=frame, presenter=presenter, guest=guest, guest_markers_verified=True,
                      preclient_producer=3, visual_content_reviewed=False, physical_panel_observed=False,
                      guest_3d_acceleration_verified=False, pixel_digest_supplied_by_presenter=False)
    receipt = dict(schema='g10-capture-collection-v1', reader_sha256=r.READER, sample=r.SAMPLE,
                   runtime=r.RUNTIME, binding=deepcopy(pins), binding_sha256=binding, snapshot_atomic=False,
                   live_owner_checked_here=False, publication_hashes_checked=True,
                   static_capture_reread_equal=True, stored_identity_reread_equal=True,
                   identity={k:pins[k] for k in r.IDENTITY}, validation=validation,
                   private_source_hashes={k+'.log':dict(bytes=200,sha256=h(k)) for k in ('runner','serial')})
    static = {'capture-status.txt':b'0\n', 'preclient-producer.txt':b'3\n',
              'capture-request.txt':(f'nonce={TOKEN}\npid=73\nstarttime=24789617\n'
                                     f'signal=SIGUSR2\nbinding_sha256={binding}\n').encode()}
    return contract, config, review, receipt, static


class Adapter(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.frame = shape.fixture()

    def setUp(self):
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
                (self.report['observations']['boundary'],'producer',4),
                (self.report['observations']['resource'],'frame',4),
                (self.report['observations']['ready'],'observed_utc',START[:11]+'23:26:10Z'),
                (self.report['observations']['clients'],'snapshot_sha256',h('ready')),
                (self.v['guest'],'xdpyinfo_status',False),
                (self.data,'capture-status.txt',b'1\n'),
                (self.data,'capture-request.txt',self.data['capture-request.txt'].replace(b'73',b'76')),
                (self.data,'preclient-producer.txt',b'2\n')]:
            with self.subTest(key=k), patch.dict(obj, {k:bad}), self.assertRaises(ValueError):
                self.check()

    def test_tampered_nonce(self):
        markers = self.v['guest']['markers']
        for i in (0,1,3,4,5):
            with self.subTest(index=i), patch.dict(self.v['guest'],
                    markers=[s if j!=i else s.replace(TOKEN,'0'*32) for j,s in enumerate(markers)]), \
                    self.assertRaises(ValueError):
                self.check()
        self.source = RAW.replace(TOKEN.encode(), b'0123456789abcdef'*2)
        self.contract['sources']['g10_binding.py'] = r.digest(self.source)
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
                          ('pre_request_resource','producer=4','producer=3')]:
            with self.subTest(field=k), patch.dict(self.p, {k:self.p[k].replace(old,new)}), \
                    self.assertRaises(ValueError):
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
