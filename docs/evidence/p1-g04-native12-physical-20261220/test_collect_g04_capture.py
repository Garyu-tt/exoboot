"""Offline regression tests. No physical commands, signals or HTTP connections."""
import collections
import email.message
import io
import json
import os
from pathlib import Path
import tarfile
import tempfile
import unittest
from unittest.mock import patch

import collect_g04_capture as c
import g04_binding as b


BASE = Path(__file__).resolve().parent
READER = Path(os.environ.get('G04_READER', BASE / 'observe_s34_http.py'))
if not READER.is_file():
    roots = [*BASE.parents, BASE.parent / 'exoboot']
    READER = next((p / 'tools/p1/observe_s34_http.py' for p in roots
                   if (p / 'tools/p1/observe_s34_http.py').is_file()), READER)
G01 = os.environ.get('G01_SAMPLE')
G02 = os.environ.get('G02_SAMPLE')
HELP_PREFIX = os.environ.get('G03_HELP_PREFIX')
PINS = dict(runner_pid=27122, runner_starttime=23450111, start_utc='2026-12-20T01:00:00Z',
            host_boot_id='6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6',
            server_pid=27152, server_starttime=23450999, http_port=26412,
            native12_sha256=b.sha(b'test-runtime'), argv_nul_sha256=b.sha(b'test-argv'),
            launcher_sha256=b.sha(b'test-launcher'))
TEST_STDERR = ('?'*6665+'\n').encode()
HELP_SHA = b.sha(TEST_STDERR)
BLOCK = ('G02_XORG_HELP_STREAM stream=stdout bytes=0\n'
         f'{b.sha(b"")}  {c.GUEST_ROOT}/Xorg-help.stdout\n\n'
         'G02_XORG_HELP_STREAM_END stream=stdout\n'
         'G02_XORG_HELP_STREAM stream=stderr bytes=6666\n'
         f'{HELP_SHA}  {c.GUEST_ROOT}/Xorg-help.stderr\n' + TEST_STDERR.decode() +
         '\nG02_XORG_HELP_STREAM_END stream=stderr\n')
SEALS = '\n'.join(c.SEAL_ROWS)
INVENTORY = '\n'.join(c.DEVICE_ROWS+c.ELF_ROWS)

# Synthetic stream following the pinned presenter and immutable guest scripts.
# The two-colour byte pattern has no visual meaning.
PPM = c.HEADER + b'\x00\x01\x02\x03\x04\x05' * (c.PIXELS // 6)
META = dict(schema='p1-composed-resource-capture-v1', kind='resource', cause='flush',
            native_width=720, native_height=1280, rotation=90, resource_id=2,
            texture_id=9, cursor_resource_id=1, crop=[0, 0, 1280, 720], frame=5,
            resource_frame=3, producer=8, consumer=8, requested_after_frame=3,
            request_seen_monotonic=[170000, 42], confirmed_monotonic=[170001, 12],
            pixel_bytes=2764800, format='P6 RGB8 top-left',
            capture_source='composed-back-buffer', capture_uploaded_pixels=False,
            physical_panel_observed=False, performance_measurement=False,
            presentation_confirmed=True)
RUNNER = b'''profile=16 ram-mib=1536 kernel=15128968 initrd=9015808
virtio-blk mode=ro bytes=3221225472 virtio_mmio.device=512@0xf0000000:5
virtio-blk backend=zstd compressed-bytes=682305938 overlay-file-bytes=0 overlay-cap=0 metadata-workspace-bytes=2653264 original-sha256=32cf6249beec88a14072c836c8da97bfd145e6f7ecbd71a21310e3988010b202
native-presenter open native=720x1280 guest=1280x720 rotation=90 vendor=NVIDIA Corporation renderer=NVIDIA Tegra X1 (rev B) (nvgpu)/integrated cpu_upload=0 readback=0
native-presenter capture=configured trigger=SIGUSR2 pid=27122 rgba_bytes=3686400 physical_panel_observed=false performance_measurement=false
native-presenter frame=1 producer=1 consumer=1 resource=0 cursor=0 readback=0 kind=clear cause=reset resource_frames=0 cursor_frames=0 clear_frames=1
native-presenter import resource=2 texture=9 size=1280x720 format=2 flags=1
native-presenter frame=2 producer=3 consumer=3 resource=2 cursor=0 readback=0 kind=resource cause=scanout resource_frames=1 cursor_frames=0 clear_frames=1
native-presenter frame=3 producer=4 consumer=4 resource=2 cursor=0 readback=0 kind=resource cause=flush resource_frames=2 cursor_frames=0 clear_frames=1
native-presenter capture=requested after_frame=3
native-presenter import resource=1 texture=6 size=64x64 format=2 flags=1
native-presenter frame=4 producer=7 consumer=7 resource=2 cursor=1 readback=0 kind=cursor cause=cursor resource_frames=2 cursor_frames=1 clear_frames=1
native-presenter frame=5 producer=8 consumer=8 resource=2 cursor=1 readback=1 kind=resource cause=flush resource_frames=3 cursor_frames=1 clear_frames=1
native-presenter capture=complete frame=5 resource=2 producer=8 consumer=8 files=frame.ppm,frame.json physical_panel_observed=false performance_measurement=false
'''
SERIAL = f'''P1GPU-OBSERVED:{c.FIXTURE} bound=1 card=1 advertised-virgl=1 render-node=1
P1GPU-DRIVER-PASS:{c.FIXTURE}
P1GPU-END:{c.FIXTURE}
skrillex-stock-gpu# \x1b[6necho test-readiness
G02_GUEST_READINESS_BEGIN nonce={c.NONCE} records={c.GUEST_ROOT}
{INVENTORY}
{BLOCK}G02_XORG_HELP_STATUS status=0 timeout_guest_seconds=60
G02_GUEST_READINESS_COMPLETE nonce={c.NONCE} records={c.GUEST_ROOT} server_started=false frame_claimed=false original_root_writable=false
G04_XORG_SEALED
{SEALS}
G02_XORG_START_DISPATCHED nonce={c.NONCE} records={c.X11} ready=false frame_claimed=false
G02_STATUS_BEGIN
G02_STATUS_END
skrillex-stock-gpu# echo G02_STATUS_BEGIN
G02_STATUS_BEGIN
0
G02_STATUS_READY nonce={c.NONCE}
G02_STATUS_END
{SEALS}
G02_XORG_CLIENT_DISPATCHED nonce={c.NONCE} display=:0 vt=2 authenticated_xdpyinfo=0 records={c.X11}/clients-01 frame_claimed=false
'''.replace('\n', '\r\n').encode()
REQUEST = b.intent(PINS)


def fixture():
    return dict(meta_raw=json.dumps(META, separators=(',', ':')).encode(), ppm=PPM,
                runner=RUNNER, serial=SERIAL, request=REQUEST, status=b'0\n',
                baseline_raw=b'3\n', pins=PINS)


class Binding(unittest.TestCase):
    def test_strict_missing_or_malformed_pins(self):
        for key in PINS:
            clipped = dict(PINS)
            del clipped[key]
            with self.assertRaises(ValueError):
                b.render(clipped)
            with self.assertRaises(ValueError):
                b.render(dict(PINS, **{key: None}))
        for key, value in [('runner_pid', -1), ('runner_pid', True), ('runner_pid', '1; echo bad'),
                           ('runner_starttime', '23450111'), ('http_port', 65536), ('http_port', 80),
                           ('server_starttime', 12), ('server_pid', 27122), ('server_pid', 1),
                           ('host_boot_id', 'f43b3ed6-7d7a-46aa-90ad-b17ad501cc11'),
                           ('start_utc', '2026-12-20T00:57:57Z'), ('http_port', 26403),
                           ('runner_starttime', 18109372),
                           ('start_utc', '2026-02-31T12:00:00Z'), ('start_utc', '2026-12-19T21:35:29Z'),
                           ('host_boot_id', '1234'), ('launcher_sha256', '0'*64),
                           ('launcher_sha256', PINS['argv_nul_sha256']),
                           ('native12_sha256', 'A'*64), ('extra', 0)]:
            with self.subTest(key=key, value=value), self.assertRaises(ValueError):
                b.render(dict(PINS, **{key: value}))
        for old in b.OLD:
            with self.assertRaises(ValueError):
                b.render(dict(PINS, native12_sha256=old))
        with self.assertRaises(ValueError):
            b.load(BASE/'binding.template.json')
        with tempfile.TemporaryDirectory() as tmp:
            p = Path(tmp)/'binding.json'
            p.write_bytes(b'{"runner_pid":27122,'+b.canonical(PINS)[1:])
            with self.assertRaisesRegex(ValueError, 'duplicate'):
                b.load(p)
            p.write_bytes(b.canonical(PINS))
            self.assertEqual(b.load(p), PINS)

    def test_binding_shared_by_both_scripts(self):
        files = b.render(PINS)
        self.assertEqual(files['binding.json'], b.canonical(PINS))
        for phase in ('request', 'export'):
            raw = files[phase+'_g04_capture_once.sh']
            for required in (b.binding_sha(PINS), b.RUNTIME, *b.PAYLOADS.values(),
                             *[str(v) for v in PINS.values()]):
                self.assertIn(required.encode(), raw)
            self.assertNotIn(b'\r', raw)
            self.assertNotIn(b'native11', raw)
            self.assertEqual(raw.count(b'kill -USR2 '), int(phase == 'request'))

    @unittest.skipUnless(HELP_PREFIX, 'optional physical help block from private G03 prefix')
    def test_physical_help_block_only(self):
        serial = Path(HELP_PREFIX).read_bytes()
        self.assertEqual(b.sha(serial), 'ede0b9ccb46b941585cd6d4b7d82380965371c11143c127c1aa97bcea138e2f8')
        self.assertEqual(c.verified_help(serial)['stderr_bytes'], 6666)
        start = serial.index(b'G02_XORG_HELP_STREAM stream=stdout')
        end = serial.index(b'G02_XORG_HELP_STATUS')
        physical = SERIAL.replace(BLOCK.replace('\n','\r\n').encode(), serial[start:end])
        self.assertEqual(c.guest_evidence(physical)['help_readback']['stderr_sha256'], c.HELP_STDERR)
        with self.assertRaises(ValueError):
            c.verified_help(physical.replace(b'-showDefaultModulePath', b'-showDefaultModuleXath'))
        with self.assertRaises(ValueError):
            c.guest_evidence(serial)


class Synthetic(unittest.TestCase):
    def setUp(self):
        # The synthetic help stream has its own test-only pin. Production has
        # only the byte-identical physical and independent Xorg stderr digest.
        p = patch.object(c, 'HELP_STDERR', HELP_SHA)
        p.start()
        self.addCleanup(p.stop)


class Validation(Synthetic):
    def test_guest_g04_seals_help_and_no_recovery(self):
        for prefix in (b'G03_CARD_RESUME\n', b'G02_GUEST_READINESS_REFUSED reason=card_device\n',
                       b'G04_XORG_REFUSED\n', b'G03_XORG_SEALED\n'):
            self.rejects(serial=prefix+SERIAL)
        for marker in (b'G04_XORG_SEALED', b'G02_XORG_HELP_STREAM stream=stdout',
                       b'G02_XORG_HELP_STREAM_END stream=stderr',
                       *[x.encode() for x in c.SEAL_ROWS+list(c.ELF_ROWS)]):
            for new in (b'echo '+marker, marker+b'\n'+marker, b''):
                with self.subTest(marker=marker, new=new):
                    self.rejects(serial=SERIAL.replace(marker, new, 1))
        self.rejects(serial=SERIAL.replace(b'?'*3, b'!?@', 1))
        self.rejects(serial=SERIAL.replace(b'virtio-mmio.1/virtio1', b'virtio-mmio.1/virtio0'))
        self.rejects(serial=SERIAL.replace(b'G04_XORG_SEALED', b'G03_XORG_SEALED'))
        self.rejects(runner=RUNNER.replace(b'overlay-cap=0', b'overlay-cap=1'))
        self.rejects(runner=RUNNER+b'virtio-blk mode=rw\n')

    def test_binding_tamper(self):
        for key in b.HASHES:
            self.rejects(pins=dict(PINS, **{key: b.sha(b'other')}))
        self.rejects(pins=dict(PINS, server_starttime=PINS['server_starttime']+1))
        self.rejects(pins=dict(PINS, http_port=PINS['http_port']+1))

    def rejects(self, **changes):
        with self.assertRaises(ValueError):
            c.validate_g04(**{**fixture(), **changes})

    def test_synthetic_success_is_scoped(self):
        result = c.validate_g04(**fixture())
        self.assertEqual(META, result['frame'])
        self.assertTrue(result['guest_markers_verified'])
        self.assertEqual(result['guest']['xdpyinfo_status'], 0)
        self.assertFalse(result['guest']['xmessage_execution_verified'])
        self.assertIn('producer=3 ', result['presenter']['baseline'])
        self.assertIn('producer=4 ', result['presenter']['pre_request_resource'])
        self.assertIn('producer=8 ', result['presenter']['capture'])
        self.assertIn('texture=9 ', result['presenter']['import'])
        for key in ('visual_content_reviewed', 'physical_panel_observed',
                    'guest_3d_acceleration_verified', 'preclient_timing_independently_verified',
                    'pixel_digest_supplied_by_presenter'):
            self.assertIs(result[key], False)

    def test_signal_identity_and_outcome(self):
        for old in [b'27122', b'23450111', b'SIGUSR2', c.NONCE.encode(), b'nonce=']:
            with self.subTest(old=old):
                self.rejects(request=REQUEST.replace(old, b'bad'))
        for value in (b'1\n', b'0', b'0\n0\n', b'00\n'):
            self.rejects(status=value)

    def test_invalid_or_unobserved_baseline(self):
        for value in (b'0\n', b'3', b'03\n', b'2\n', b'4\n', b'7\n', b'8\n', b'1'*11 + b'\n'):
            with self.subTest(value=value):
                self.rejects(baseline_raw=value)

    def test_guest_tamper_echo_or_missing(self):
        for old, new in [
                (b'P1GPU-DRIVER-PASS:', b'echo P1GPU-DRIVER-PASS:'),
                (b'P1GPU-END:', b'P1GPU-END:bad'),
                (b'render-node=1', b'render-node=0'),
                (b'skrillex-stock-gpu# ', b'prompt '),
                (b'f90b527b65', b'bad'),
                (b'status=0 timeout', b'status=1 timeout'),
                (b'G02_GUEST_READINESS_COMPLETE', b'G02_GUEST_READINESS_REFUSED'),
                (b'G02_XORG_START_DISPATCHED', b'echo G02_XORG_START_DISPATCHED'),
                (b'G02_STATUS_READY', b'echo G02_STATUS_READY'),
                (b'G02_STATUS_END', b''),
                (b'G02_STATUS_READY nonce=', b'G02_STATUS_READY nonce=other'),
                (b'G02_XORG_CLIENT_DISPATCHED', b'echo G02_XORG_CLIENT_DISPATCHED'),
                (b'G02_STATUS_READY', b'G02_XORG_EXIT status=1\nG02_STATUS_READY'),
                (b'display=:0', b'display=:65536'),
                (b'vt=2', b'vt=1'),
                (b'authenticated_xdpyinfo=0', b'authenticated_xdpyinfo=1'),
                (b'authenticated_xdpyinfo=0', b'authenticated_xdpyinfo=0 authenticated_xdpyinfo=1'),
                (b'clients-01', b'clients-02')]:
            with self.subTest(old=old, new=new):
                self.assertIn(old, SERIAL)
                self.rejects(serial=SERIAL.replace(old, new))

    def test_incomplete_duplicate_and_unordered_guest_lines(self):
        self.rejects(serial=SERIAL[:-1])
        self.rejects(serial=SERIAL + SERIAL.split(b'\n')[-2] + b'\n')
        rows = SERIAL.split(b'\n')
        rows[6], rows[7] = rows[7], rows[6]
        self.rejects(serial=b'\n'.join(rows))

    def test_earlier_status_poll_cannot_supersede_latest_negative(self):
        serial = SERIAL.replace(b'G02_XORG_CLIENT_DISPATCHED',
                                b'G02_STATUS_BEGIN\nG02_STATUS_END\nG02_XORG_CLIENT_DISPATCHED')
        self.rejects(serial=serial)

    def test_eligible_frame_cannot_be_skipped(self):
        skipped = RUNNER.replace(b'kind=cursor cause=cursor resource_frames=2 cursor_frames=1',
                                 b'kind=resource cause=flush resource_frames=3 cursor_frames=0')
        with self.assertRaisesRegex(ValueError, 'unexpected readback'):
            c.validate_g04(**{**fixture(), 'runner': skipped})

    def test_presenter_changes(self):
        for old, new in [
                (b'pid=27122', b'pid=27123'),
                (b'mode=ro', b'mode=rw'),
                (b'initrd=9015808', b'initrd=3896968'),
                (b'cpu_upload=0', b'cpu_upload=1'),
                (b'texture=9', b'texture=6'),
                (b'size=1280x720', b'size=1279x720'),
                (b'producer=4 consumer=4', b'producer=3 consumer=4'),
                (b'consumer=7', b'consumer=5'),
                (b'capture=requested', b'error stage=swap\nnative-presenter capture=requested'),
                (b'after_frame=3', b'after_frame=4'),
                (b'frame=4 producer', b'frame=3 producer'),
                (b'cursor_frames=1', b'cursor_frames=0'),
                (b'resource_frames=3', b'resource_frames=2'),
                (b'readback=1', b'readback=0'),
                (b'kind=cursor', b'kind=resource'),
                (b'producer=8', b'producer=8 producer=8'),
                (b'capture=complete', b'capture=failed'),
                (b'files=frame.ppm', b'files=other.ppm')]:
            with self.subTest(old=old, new=new):
                self.assertIn(old, RUNNER)
                self.rejects(runner=RUNNER.replace(old, new))
        self.rejects(runner=RUNNER[:-1])
        self.rejects(runner=RUNNER + RUNNER.split(b'\n')[-2] + b'\n')

    def test_metadata(self):
        for key, value in [
                ('unknown', 0), ('kind', 'clear'), ('cause', 'cursor'), ('cause', 'scanout'),
                ('resource_id', True), ('rotation', 90.0), ('capture_uploaded_pixels', 0),
                ('cursor_resource_id', 1 << 32), ('texture_id', 0), ('producer', 7),
                ('consumer', 7), ('frame', 6), ('resource_frame', 2),
                ('requested_after_frame', 5), ('confirmed_monotonic', [170000, 41]),
                ('request_seen_monotonic', [1, 1000000000]), ('crop', [1, 0, 1280, 720]),
                ('crop', [0, 0, 0, 1]), ('physical_panel_observed', True),
                ('presentation_confirmed', False), ('performance_measurement', True)]:
            with self.subTest(key=key):
                self.rejects(meta_raw=json.dumps({**META, key: value}).encode())
        self.rejects(meta_raw=b'{"frame":5,' + fixture()['meta_raw'][1:])

    def test_image_shape_uniform_or_reused(self):
        for image in (PPM[:-1], PPM + b'\n', b'P5' + PPM[2:], c.HEADER + bytes(c.PIXELS)):
            self.rejects(ppm=image)
        with patch.object(c, 'G01_SHA', c.digest(PPM)):
            self.rejects()

    @unittest.skipUnless(G01, 'optional archived sample-g01')
    def test_archived_g01_frame_only(self):
        g = Path(G01)
        ppm = (g / 'capture-01/frame.ppm').read_bytes()
        meta = (g / 'capture-01/frame.json').read_bytes()
        runner = (g / 'runner.log').read_bytes()
        self.assertEqual(c.digest(ppm), c.G01_SHA)
        m = c.validate_frame(meta, ppm, runner, 0)
        self.assertEqual((m['frame'], m['resource_frame']), (291, 289))
        self.rejects(meta_raw=meta, ppm=ppm, runner=runner)

    @unittest.skipUnless(G02, 'optional archived G02 closed HTTP sample')
    def test_archived_g02_partial_is_not_g04(self):
        g = Path(G02)
        self.rejects(serial=(g / 'serial.log').read_bytes())
        self.rejects(runner=(g / 'runner.log').read_bytes())


class FakeEndpoint:
    """In-memory only. Exercise the real sealed S34 range reader."""
    def __init__(self):
        self.files = {
            'runner-pid': b'27122\n',
            'runner-start.stat': b'27122 (test) R ' + b'0 ' * 18 + b'23450111 1\n',
            'start.utc': b'2026-12-20T01:00:00Z\n',
            'host-boot-id': (PINS['host_boot_id'] + '\n').encode(),
            'frame.ppm': PPM, 'frame.json': fixture()['meta_raw'],
            'capture-request.txt': REQUEST, 'capture-status.txt': b'0\n',
            'preclient-producer.txt': b'3\n', 'runner.log': RUNNER + b'private-runner\n',
            'serial.log': SERIAL + b'private-serial\n',
        }
        self.calls = collections.Counter()
        self.mutate = None
        self.bad_range = False

    def open(self, request, timeout):
        name = request.full_url.removeprefix('http://172.31.0.2:26412/')
        method = request.get_method()
        self.calls[name, method] += 1
        data = self.files[name]
        if name == self.mutate and self.calls[name, method] == 2:
            data = data[:-1] + b'!'
        n = len(data)
        headers = email.message.Message()
        headers['X-Private'] = 'private-http'
        if method == 'GET':
            requested = request.get_header('Range')
            count = min(n, c.LOGS.get(name, n))
            if requested != f'bytes=0-{count-1}':
                raise AssertionError('unexpected byte range')
            headers['Content-Range'] = f'bytes 0-{count-1}/{n + int(self.bad_range)}'
            data = data[:count]
        elif method != 'HEAD':
            raise AssertionError('unexpected HTTP operation')
        headers['Content-Length'] = str(len(data))
        response = io.BytesIO(data if method == 'GET' else b'')
        response.headers = headers
        response.status = 206 if method == 'GET' else 200
        return response


class Collection(Synthetic):
    def setUp(self):
        super().setUp()
        self.assertEqual(c.digest(READER.read_bytes()), c.READER_SHA)
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.out = Path(tmp.name).resolve() / 'private'
        self.endpoint = FakeEndpoint()
        opener = patch.object(c.urllib.request, 'build_opener', return_value=self.endpoint)
        opener.start()
        self.addCleanup(opener.stop)

    def test_collection_exact_allowlist_and_no_overwrite(self):
        receipt = c.collect(READER, self.out, PINS)
        self.assertFalse(receipt['live_owner_checked_here'])
        self.assertFalse(receipt['snapshot_atomic'])
        self.assertEqual(len(self.endpoint.calls), 22)
        for name in self.endpoint.files:
            for method in ('GET', 'HEAD'):
                self.assertEqual(self.endpoint.calls[name, method], 1 if name in c.LOGS else 2)
        archive = self.out / 'capture-evidence.tgz'
        self.assertEqual((self.out / 'archive.sha256').read_text().split()[0],
                         c.digest(archive.read_bytes()))
        with tarfile.open(archive, 'r:gz') as f:
            names = ['frame.json', 'frame.ppm', 'capture-status.txt',
                     'capture-request.txt', 'preclient-producer.txt', 'receipt.json']
            self.assertEqual(f.getnames(), sorted(names))
            for member in f:
                self.assertTrue(member.isfile())
                data = f.extractfile(member).read()
                self.assertNotIn(b'private-', data)
                if member.name == 'receipt.json':
                    self.assertEqual(json.loads(data), receipt)
                else:
                    self.assertEqual(data, self.endpoint.files[member.name])
                    self.assertEqual(receipt['files'][member.name]['sha256'], c.digest(data))
        with self.assertRaises(FileExistsError):
            c.collect(READER, self.out, PINS)

    def test_publication_digests(self):
        pub = b''.join((b.sha(self.endpoint.files[name])+'  /run/p0/p1-stock-gpu-g04-01/live-http-01/'+name+'\n').encode()
                       for name in c.STATIC_CAPTURE)+b'G04_EXPORT_LINKED_5\n'
        good = c.collect(READER, self.out, PINS, pub)
        self.assertTrue(good['publication_hashes_checked'])
        self.assertEqual(good['binding_sha256'], b.binding_sha(PINS))
        bad = self.out.with_name('bad')
        with self.assertRaisesRegex(ValueError, 'publication'):
            c.collect(READER, bad, PINS, b'!'+pub[1:])
        self.assertFalse((bad/'capture-evidence.tgz').exists())

    def test_static_change_rejected(self):
        for name in self.endpoint.files.keys() - c.LOGS.keys():
            with self.subTest(name=name):
                self.endpoint.calls.clear()
                self.endpoint.mutate = name
                out = self.out.with_name(name)
                with self.assertRaisesRegex(Exception, 'changed|differs|invalid'):
                    c.collect(READER, out, PINS)
                self.assertTrue((out / 'requests.json').is_file())
                self.assertFalse((out / 'capture-evidence.tgz').exists())
                self.assertFalse((out / 'receipt.json').exists())

    def test_identity_mismatch(self):
        self.endpoint.files['runner-start.stat'] = b'27122 (test) R ' + b'0 ' * 18 + b'23450112 1\n'
        with self.assertRaisesRegex(Exception, 'stat PID/starttime differs'):
            c.collect(READER, self.out, PINS)
        self.assertNotIn(('frame.ppm', 'GET'), self.endpoint.calls)

    def test_reject_bad_http_range(self):
        self.endpoint.bad_range = True
        with self.assertRaisesRegex(Exception, 'static length changed'):
            c.collect(READER, self.out, PINS)
        self.assertFalse((self.out / 'capture-evidence.tgz').exists())

    def test_logs_with_truncated_prefix_rejected(self):
        for name in c.LOGS:
            with self.subTest(name=name), patch.dict(c.LOGS, {name: 100}):
                out = self.out.with_name(name)
                with self.assertRaisesRegex(ValueError, 'whole log prefix exceeds bound'):
                    c.collect(READER, out, PINS)
                self.assertFalse((out / 'receipt.json').exists())
                self.assertFalse((out / 'capture-evidence.tgz').exists())

    def test_failed_validation_retains_raw_private_evidence(self):
        self.endpoint.files['serial.log'] = b'echo G02_XORG_CLIENT_DISPATCHED\n'
        with self.assertRaisesRegex(ValueError, 'P1GPU'):
            c.collect(READER, self.out, PINS)
        self.assertEqual((self.out / 'serial.log').read_bytes(), self.endpoint.files['serial.log'])
        self.assertTrue((self.out / 'requests.json').is_file())
        self.assertFalse((self.out / 'receipt.json').exists())
        self.assertFalse((self.out / 'capture-evidence.tgz').exists())

    def test_reader_seal_before_io(self):
        bad_reader = self.out.with_name('invalid.py')
        bad_reader.write_bytes(b'raise AssertionError()')
        with self.assertRaisesRegex(ValueError, 'reader seal'):
            c.collect(bad_reader, self.out, PINS)
        self.assertFalse(self.endpoint.calls)


if __name__ == '__main__':
    unittest.main()
