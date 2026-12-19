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

import collect_g03_capture as c


BASE = Path(__file__).resolve().parent
READER = Path(os.environ.get('G03_READER', BASE / 'observe_s34_http.py'))
if not READER.is_file():
    roots = [*BASE.parents, BASE.parent / 'exoboot']
    READER = next((p / 'tools/p1/observe_s34_http.py' for p in roots
                   if (p / 'tools/p1/observe_s34_http.py').is_file()), READER)
G01 = os.environ.get('G01_SAMPLE')
G02 = os.environ.get('G02_SAMPLE')
CARD_PREFIX = os.environ.get('G03_CARD_PREFIX')
HELP_PREFIX = os.environ.get('G03_HELP_PREFIX')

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
native-presenter open native=720x1280 guest=1280x720 rotation=90 vendor=NVIDIA Corporation renderer=NVIDIA Tegra X1 (rev B) (nvgpu)/integrated cpu_upload=0 readback=0
native-presenter capture=configured trigger=SIGUSR2 pid=24731 rgba_bytes=3686400 physical_panel_observed=false performance_measurement=false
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
skrillex-stock-gpu# \x1b[6n/bin/busybox sh /p1/diag-g02/readiness.sh {c.NONCE}
G02_GUEST_READINESS_BEGIN nonce={c.NONCE} records={c.GUEST_ROOT}
file=/usr/lib/xorg/Xorg bytes=2535552 sha256=f90b527b655f1cd38311e42360e3131d6b034ddac14129427063a9f1c1c6a705
G02_XORG_HELP_STATUS status=0 timeout_guest_seconds=60
G02_GUEST_READINESS_COMPLETE nonce={c.NONCE} records={c.GUEST_ROOT} server_started=false frame_claimed=false original_root_writable=false
G02_XORG_START_DISPATCHED nonce={c.NONCE} records={c.X11} ready=false frame_claimed=false
G02_STATUS_BEGIN
G02_STATUS_END
skrillex-stock-gpu# echo G02_STATUS_BEGIN
G02_STATUS_BEGIN
0
G02_STATUS_READY nonce={c.NONCE}
G02_STATUS_END
G02_XORG_CLIENT_DISPATCHED nonce={c.NONCE} display=:0 vt=2 authenticated_xdpyinfo=0 records={c.X11}/clients-01 frame_claimed=false
'''.replace('\n', '\r\r\n').encode()
REQUEST = f'nonce={c.NONCE}\npid=24731\nstarttime=16894479\nsignal=SIGUSR2\n'.encode()


def fixture():
    return dict(meta_raw=json.dumps(META).encode(), ppm=PPM, runner=RUNNER, serial=SERIAL,
                request=REQUEST, status=b'0\n', baseline_raw=b'3\n')


def resumed_suffix():
    # The probe prefix ends in a prompt without an LF. First finish its
    # echoed command line, then append only synthetic post-probe output.
    tail = SERIAL[SERIAL.index(b'file=/usr/lib/xorg/Xorg '):]
    return (b'echo G03_CARD_RC=$?)\r\r\n' + c.GUEST_ROOT.encode() +
            b'/resume-01/card.sh: OK\r\nG03_CARD_RESUME\r\n' +
            tail.replace(b'G02_XORG_START_DISPATCHED',
                         b'G03_CARD_RC=0\r\nG03_XORG_PREPARED\r\nG03_XORG_SEALED\r\n'
                         b'G02_XORG_START_DISPATCHED'))


class CardRecovery(unittest.TestCase):
    @unittest.skipUnless(HELP_PREFIX, 'optional physical Xorg -help prefix')
    def test_guest_help_readback(self):
        serial = Path(HELP_PREFIX).read_bytes()
        self.assertEqual(c.verified_help(serial + b'echo later\n')['stderr_bytes'], 6666)
        changed = serial.replace(b'-showDefaultModulePath', b'-showDefaultModuleXath', 1)
        for bad in (serial[:-1], changed, serial[1:]):
            with self.assertRaisesRegex(ValueError, 'physical Xorg help prefix'):
                c.verified_help(bad)
        with patch.object(c, 'HELP_PREFIX_SHA', c.digest(changed)):
            with self.assertRaisesRegex(ValueError, 'Xorg help readback'):
                c.verified_help(changed)

    def setUp(self):
        prefix = (SERIAL[:SERIAL.index(b'file=/usr/lib/xorg/Xorg ')] +
                  b'G02_GUEST_READINESS_REFUSED reason=card_device records=' +
                  c.GUEST_ROOT.encode() + b'\r\nG03_CARD_BEGIN\r\nG03_CARD_END\r\n'
                  b'skrillex-stock-gpu# \x1b[6n')
        self.prefix = prefix.rjust(c.CARD_PREFIX_BYTES, b'\n')
        self.tail = resumed_suffix()

    def synthetic(self, data):
        # Substitute only the digest of the synthetic fixture. The real pin
        # is independently exercised by the optional private prefix test.
        with patch.object(c, 'CARD_PREFIX_SHA', c.digest(self.prefix)):
            return c.guest_evidence(data)

    def test_scoped_recovery(self):
        self.assertIsNone(c.guest_evidence(SERIAL)['recovery'])
        proof = self.synthetic(self.prefix + self.tail)
        self.assertEqual(proof['recovery'], {'reason': 'card_device', 'prefix_bytes': 56635,
                                            'prefix_sha256': c.digest(self.prefix)})
        self.assertEqual(proof['markers'].count(c.CARD_REFUSAL), 1)
        self.assertEqual([x for x in proof['markers'] if x.startswith('G03_')],
                         list(c.CARD_SEQUENCE))
        self.assertFalse(proof['xmessage_execution_verified'])

    def test_unpinned_prefix_and_partial_recovery(self):
        with self.assertRaisesRegex(ValueError, 'card probe prefix'):
            c.guest_evidence(self.prefix + self.tail)
        for data in (b' ' + self.prefix[1:] + self.tail, self.prefix[:-1] + self.tail,
                     self.prefix + self.tail[:-1], self.prefix + SERIAL,
                     SERIAL + b'G03_CARD_RC=0\n', SERIAL + b'G02_XORG_REFUSED\n'):
            with self.assertRaises(ValueError):
                self.synthetic(data)

    def test_incomplete_echo_duplicate_and_changed_markers(self):
        for prefix in (b'/run/', b'G03_CARD_RESUME', b'file=/usr/lib/xorg/Xorg ', b'G02_XORG_HELP_STATUS',
                       b'G02_GUEST_READINESS_COMPLETE', b'G03_CARD_RC=', b'G03_XORG_PREPARED',
                       b'G03_XORG_SEALED', b'G02_XORG_START_DISPATCHED', b'G02_STATUS_READY',
                       b'G02_XORG_CLIENT_DISPATCHED'):
            line, = [x for x in self.tail.split(b'\n') if x.startswith(prefix)]
            for change in (b'', b'echo ' + line, line + b'\n' + line, line.rstrip(b'\r') + b'!'):
                with self.subTest(prefix=prefix, change=change), self.assertRaises(ValueError):
                    self.synthetic(self.prefix + self.tail.replace(line + b'\n', change + b'\n'))

    def test_failed_or_reordered_continuation(self):
        for extra in (c.CARD_REFUSAL.encode(), b'G02_GUEST_READINESS_REFUSED reason=other',
                      b'G02_XORG_REFUSED phase=start', b'G03_CARD_REFUSED', b'G02_GUEST_MARKER_REFUSED'):
            with self.subTest(extra=extra), self.assertRaises(ValueError):
                self.synthetic(self.prefix + self.tail + extra + b'\n')
        with self.assertRaises(ValueError):
            self.synthetic(self.prefix + self.tail.replace(b'G03_CARD_RC=0', b'G03_CARD_RC=1'))
        rows = self.tail.split(b'\n')
        milestones = [i for i, row in enumerate(rows)
                      if row.startswith((b'/run/', b'G03_', b'file=', b'G02_XORG_', b'G02_GUEST_',
                                         b'G02_STATUS_READY'))]
        self.assertEqual(len(milestones), 11)
        for a, b in zip(milestones, milestones[1:]):
            mutated = rows.copy()
            mutated[a], mutated[b] = mutated[b], mutated[a]
            with self.subTest(a=a, b=b), self.assertRaises(ValueError):
                self.synthetic(self.prefix + b'\n'.join(mutated))

    @unittest.skipUnless(CARD_PREFIX, 'optional private G03 serial prefix through card probe')
    def test_private_prefix_synthetic_suffix(self):
        prefix = Path(CARD_PREFIX).read_bytes()
        self.assertEqual(len(prefix), 56635)
        self.assertEqual(c.digest(prefix),
                         'ced4f255c8dc236b23747d1fdb0d04cdd209c6717e89ac4df286bab87b6d1f48')
        result = c.validate_g03(**{**fixture(), 'serial': prefix + self.tail})
        self.assertEqual(result['guest']['recovery']['prefix_sha256'], c.digest(prefix))
        self.assertFalse(result['physical_panel_observed'])
        with self.assertRaisesRegex(ValueError, 'card probe prefix'):
            c.guest_evidence(prefix[:-1] + b' ' + self.tail)


class Validation(unittest.TestCase):
    def rejects(self, **changes):
        with self.assertRaises(ValueError):
            c.validate_g03(**{**fixture(), **changes})

    def test_synthetic_success_is_scoped(self):
        result = c.validate_g03(**fixture())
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
        for old in [b'24731', b'16894479', b'SIGUSR2', c.NONCE.encode(), b'nonce=']:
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
            c.validate_g03(**{**fixture(), 'runner': skipped})

    def test_presenter_changes(self):
        for old, new in [
                (b'pid=24731', b'pid=24732'),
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
    def test_archived_g02_partial_is_not_g03(self):
        g = Path(G02)
        self.rejects(serial=(g / 'serial.log').read_bytes())
        self.rejects(runner=(g / 'runner.log').read_bytes())


class FakeEndpoint:
    """In-memory only. Exercise the real sealed S34 range reader."""
    def __init__(self):
        self.files = {
            'runner-pid': b'24731\n',
            'runner-start.stat': b'24731 (test) R ' + b'0 ' * 18 + b'16894479 1\n',
            'start.utc': b'2026-12-19T21:35:29Z\n',
            'host-boot-id': (c.IDENTITY['host_boot_id'] + '\n').encode(),
            'frame.ppm': PPM, 'frame.json': fixture()['meta_raw'],
            'capture-request.txt': REQUEST, 'capture-status.txt': b'0\n',
            'preclient-producer.txt': b'3\n', 'runner.log': RUNNER + b'private-runner\n',
            'serial.log': SERIAL + b'private-serial\n',
        }
        self.calls = collections.Counter()
        self.mutate = None
        self.bad_range = False

    def open(self, request, timeout):
        name = request.full_url.removeprefix(c.BASE_URL + '/')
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


class Collection(unittest.TestCase):
    def setUp(self):
        self.assertEqual(c.digest(READER.read_bytes()), c.READER_SHA)
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.out = Path(tmp.name).resolve() / 'private'
        self.endpoint = FakeEndpoint()
        opener = patch.object(c.urllib.request, 'build_opener', return_value=self.endpoint)
        opener.start()
        self.addCleanup(opener.stop)

    def test_collection_exact_allowlist_and_no_overwrite(self):
        receipt = c.collect(READER, self.out)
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
            c.collect(READER, self.out)

    def test_static_change_rejected(self):
        for name in self.endpoint.files.keys() - c.LOGS.keys():
            with self.subTest(name=name):
                self.endpoint.calls.clear()
                self.endpoint.mutate = name
                out = self.out.with_name(name)
                with self.assertRaisesRegex(Exception, 'changed|differs|invalid'):
                    c.collect(READER, out)
                self.assertTrue((out / 'requests.json').is_file())
                self.assertFalse((out / 'capture-evidence.tgz').exists())
                self.assertFalse((out / 'receipt.json').exists())

    def test_identity_mismatch(self):
        self.endpoint.files['runner-start.stat'] = b'24731 (test) R ' + b'0 ' * 18 + b'16894480 1\n'
        with self.assertRaisesRegex(Exception, 'stat PID/starttime differs'):
            c.collect(READER, self.out)
        self.assertNotIn(('frame.ppm', 'GET'), self.endpoint.calls)

    def test_reject_bad_http_range(self):
        self.endpoint.bad_range = True
        with self.assertRaisesRegex(Exception, 'static length changed'):
            c.collect(READER, self.out)
        self.assertFalse((self.out / 'capture-evidence.tgz').exists())

    def test_logs_with_truncated_prefix_rejected(self):
        for name in c.LOGS:
            with self.subTest(name=name), patch.dict(c.LOGS, {name: 100}):
                out = self.out.with_name(name)
                with self.assertRaisesRegex(ValueError, 'whole log prefix exceeds bound'):
                    c.collect(READER, out)
                self.assertFalse((out / 'receipt.json').exists())
                self.assertFalse((out / 'capture-evidence.tgz').exists())

    def test_failed_validation_retains_raw_private_evidence(self):
        self.endpoint.files['serial.log'] = b'echo G02_XORG_CLIENT_DISPATCHED\n'
        with self.assertRaisesRegex(ValueError, 'P1GPU'):
            c.collect(READER, self.out)
        self.assertEqual((self.out / 'serial.log').read_bytes(), self.endpoint.files['serial.log'])
        self.assertTrue((self.out / 'requests.json').is_file())
        self.assertFalse((self.out / 'receipt.json').exists())
        self.assertFalse((self.out / 'capture-evidence.tgz').exists())

    def test_reader_seal_before_io(self):
        bad_reader = self.out.with_name('invalid.py')
        bad_reader.write_bytes(b'raise AssertionError()')
        with self.assertRaisesRegex(ValueError, 'reader seal'):
            c.collect(bad_reader, self.out)
        self.assertFalse(self.endpoint.calls)


if __name__ == '__main__':
    unittest.main()
