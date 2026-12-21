#!/usr/bin/env python3
"""Offline protocol controls: in-memory transport only, no sockets or HTTP."""
import importlib.util
import io
import json
import hashlib
from email.message import Message
from pathlib import Path
import re
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'tools/p1/observe_s34_http.py'
spec = importlib.util.spec_from_file_location('observer', SOURCE)
observer = importlib.util.module_from_spec(spec)
spec.loader.exec_module(observer)


def stat(state='R', start=8978916):
    return ('31202 (name with ) spaces) ' + ' '.join(
        [state] + ['0'] * 18 + [str(start)] + ['0'] * 5) + '\n').encode()


def inputs():
    return {
        'runner-pid': b'31202\n', 'runner-start.stat': stat(),
        'start.utc': b'2026-12-18T23:36:13Z\n',
        'host-boot-id': (observer.IDENTITY['host_boot_id'] + '\n').encode(),
        'runner.log': (
            b'profile=16 ram-mib=1536\n'
            b'native-presenter capture=configured trigger=SIGUSR2 pid=31202\n'
            b'native-presenter open vendor=NVIDIA renderer=Tegra X1 revB nvgpu\n'
            + b'old progress not current\n' * 1800
            + b'progress retired=123 calls=5\nruntime-stats final=0 mode=native elapsed-ns=7\n'
            + b'stop=page-fault rip=1\nfault-cpu pf-no-progress=0\n'),
        'serial.log': b'old serial line\n' * 3000 + b''.join(
            ('serial %02d\n' % x).encode() for x in range(20)),
        'memory-samples.tsv': b'old memory\n' * 600 + b'last memory 1\nlast memory 2\n',
    }


class Response:
    def __init__(self, status, headers, body=b''):
        self.status, self.headers, self.body = status, Message(), io.BytesIO(body)
        self.reads = self.closed = 0
        self.fail_after = None
        self.received = 0
        for key, value in headers:
            self.headers[key] = str(value)

    def read1(self, count):
        self.reads += 1
        if self.fail_after is not None and self.received >= self.fail_after:
            raise TimeoutError('in-memory simulated read timeout')
        result = self.body.read(min(count, 512))
        self.received += len(result)
        return result

    def close(self):
        self.closed += 1


class Transport:
    def __init__(self, files=None, change=None):
        self.files = inputs() if files is None else files
        self.change, self.calls, self.responses = change, [], []

    def open(self, request, timeout):
        assert 0 < timeout <= 5
        assert request.full_url.startswith(observer.BASE_URL + '/')
        assert request.get_method() in ('HEAD', 'GET')
        assert request.get_header('Accept-encoding') == 'identity'
        name, method = request.full_url.rsplit('/', 1)[-1], request.get_method()
        call = (name, method, request.get_header('Range'))
        self.calls.append(call)
        if name not in self.files:
            response = Response(404, [('Content-Length', '0')])
        else:
            data = self.files[name]
            if method == 'HEAD':
                response = Response(200, [('Content-Length', len(data))])
            else:
                match = re.fullmatch(r'bytes=(\d+)-(\d+)', call[2])
                assert match, 'no suffix ranges allowed'
                start, end = map(int, match.groups())
                body = data[start:end + 1]
                response = Response(206, [
                    ('Content-Length', len(body)),
                    ('Content-Range', 'bytes %d-%d/%d' % (start, end, len(data)))], body)
        if self.change:
            self.change(call, response, self)
        self.responses.append(response)
        return response


def replace_header(response, name, value):
    del response.headers[name]
    response.headers[name] = str(value)


class Checks(unittest.TestCase):
    def run_observation(self, transport=None, initial=False, root=None):
        if root is None:
            temporary = tempfile.TemporaryDirectory()
            self.addCleanup(temporary.cleanup)
            root = Path(temporary.name) / 'observations'
        transport = transport or Transport()
        result = observer.observe(root, initial_head=initial, opener=transport)
        directory = Path(result['observation_dir'])
        metadata = json.loads((directory / 'observation.json').read_bytes())
        self.assertEqual(metadata['result'], result)
        for request in metadata['requests']:
            if 'body' in request:
                body = request['body']
                raw = (directory / body['file']).read_bytes()
                self.assertEqual(len(raw), body['bytes'])
                self.assertEqual(hashlib.sha256(raw).hexdigest(), body['sha256'])
                self.assertLessEqual(len(raw), body['limit'])
        self.assertTrue(all(x.closed for x in transport.responses))
        return result, directory, metadata, transport

    def test_positive_exact_ranges_chunks_and_summary(self):
        result, path, metadata, transport = self.run_observation(initial=True)
        self.assertTrue(result['validated'])
        self.assertEqual(result['last_progress'], 'progress retired=123 calls=5')
        self.assertEqual(result['runtime_stats'], 'runtime-stats final=0 mode=native elapsed-ns=7')
        self.assertEqual(result['serial_tail'], ['serial %02d' % x for x in range(10, 20)])
        self.assertEqual(result['memory_tail'], ['last memory 1', 'last memory 2'])
        self.assertEqual(result['terminal_fault_lines'],
                         ['stop=page-fault rip=1', 'fault-cpu pf-no-progress=0'])
        for name, count, tag in observer.TAILS:
            self.assertEqual((path / tag).read_bytes(), transport.files[name][-count:])
        self.assertEqual((path / 'runner.head.bin').read_bytes(), transport.files['runner.log'][:16384])
        self.assertTrue(any('NVIDIA' in x for x in result['initial_config']))
        self.assertTrue(any('pid=31202' in x for x in result['initial_config']))
        self.assertFalse(result['terminal_records']['both_observed'])
        self.assertFalse(metadata['process_liveness_claimed'])

    def test_later_observation_skips_head_and_preserves_first(self):
        first, path, _, _ = self.run_observation(initial=True)
        before = {p.name: p.read_bytes() for p in path.iterdir()}
        result, later, _, transport = self.run_observation(root=path.parent)
        self.assertTrue(result['validated'])
        self.assertNotEqual(later, path)
        self.assertNotIn('initial_config', result)
        self.assertFalse((later / 'runner.head.bin').exists())
        self.assertEqual(sum(n == 'runner.log' and m == 'GET' for n, m, _ in transport.calls), 1)
        self.assertEqual(before, {p.name: p.read_bytes() for p in path.iterdir()})

    def test_repeated_explicit_head_refuses_before_transport(self):
        _, path, _, _ = self.run_observation(initial=True)
        result, _, _, transport = self.run_observation(initial=True, root=path.parent)
        self.assertFalse(result['validated'])
        self.assertEqual(transport.calls, [])

    def test_ignored_range_200_is_not_read(self):
        def change(call, response, unused):
            if call[:2] == ('runner.log', 'GET'):
                response.status = 200
        result, path, _, transport = self.run_observation(Transport(change=change))
        self.assertFalse(result['validated'])
        self.assertIn('206', result['error'])
        self.assertEqual(transport.responses[-1].reads, 0)
        self.assertEqual((path / 'runner.tail.bin').read_bytes(), b'')

    def test_wrong_range_offsets_total_and_malformed_refused(self):
        for value in ('bytes 0-10/999999', 'bytes 1-2/1', 'bytes */999999', 'bytes 0-1/*'):
            with self.subTest(value=value):
                def change(call, response, unused):
                    if call[:2] == ('runner.log', 'GET'):
                        replace_header(response, 'Content-Range', value)
                result, _, _, _ = self.run_observation(Transport(change=change))
                self.assertFalse(result['validated'])

    def test_append_growth_between_head_and_get_is_allowed(self):
        def change(call, response, transport):
            if call[:2] == ('runner.log', 'GET'):
                value = response.headers['Content-Range'].split('/')[0]
                replace_header(response, 'Content-Range', value + '/' + str(len(transport.files['runner.log']) + 25))
        result, _, _, _ = self.run_observation(Transport(change=change))
        self.assertTrue(result['validated'])

    def test_shrink_after_head_refused(self):
        def change(call, response, transport):
            if call[:2] == ('runner.log', 'GET'):
                value = response.headers['Content-Range'].split('/')[0]
                replace_header(response, 'Content-Range', value + '/' + str(len(transport.files['runner.log']) - 1))
        result, _, _, _ = self.run_observation(Transport(change=change))
        self.assertFalse(result['validated'])

    def test_invalid_headers_refused_before_read(self):
        mutations = [('Content-Length', '1'), ('Content-Length', 'NaN'),
                     ('Content-Encoding', 'gzip'), ('Transfer-Encoding', 'chunked')]
        for name, value in mutations:
            with self.subTest(name=name, value=value):
                def change(call, response, unused):
                    if call[:2] == ('runner.log', 'GET'):
                        replace_header(response, name, value)
                result, _, _, transport = self.run_observation(Transport(change=change))
                self.assertFalse(result['validated'])
                self.assertEqual(transport.responses[-1].reads, 0)

    def test_duplicate_and_missing_headers_refused(self):
        for field, duplicate in [('Content-Length', True), ('Content-Length', False),
                                 ('Content-Range', True), ('Content-Range', False)]:
            with self.subTest(field=field, duplicate=duplicate):
                def change(call, response, unused):
                    if call[:2] == ('runner.log', 'GET'):
                        if duplicate:
                            response.headers[field] = response.headers[field]
                        else:
                            del response.headers[field]
                result, _, _, _ = self.run_observation(Transport(change=change))
                self.assertFalse(result['validated'])

    def test_short_body_preserves_received_bytes_and_error(self):
        def change(call, response, unused):
            if call[:2] == ('runner.log', 'GET'):
                response.body = io.BytesIO(b'exact partial bytes')
        result, path, _, _ = self.run_observation(Transport(change=change))
        self.assertFalse(result['validated'])
        self.assertEqual((path / 'runner.tail.bin').read_bytes(), b'exact partial bytes')

    def test_timeout_preserves_prefix_and_metadata(self):
        def change(call, response, unused):
            if call[:2] == ('runner.log', 'GET'):
                response.fail_after = 512
        result, path, metadata, _ = self.run_observation(Transport(change=change))
        self.assertFalse(result['validated'])
        self.assertIn('TimeoutError', result['error'])
        self.assertEqual(len((path / 'runner.tail.bin').read_bytes()), 512)
        self.assertNotIn('complete', metadata['requests'][-1]['body'])

    def test_static_identity_mismatch_stops_before_logs(self):
        for name, data in [('runner-pid', b'31203\n'), ('runner-start.stat', stat(start=8978917)),
                           ('start.utc', b'2026-12-18T23:36:14Z\n'), ('host-boot-id', b'other\n')]:
            with self.subTest(name=name):
                files = inputs()
                files[name] = data
                result, _, _, transport = self.run_observation(Transport(files))
                self.assertFalse(result['validated'])
                self.assertFalse(any(n == 'runner.log' for n, _, _ in transport.calls))

    def test_static_identity_same_pins_but_changed_bytes_refused(self):
        def change(call, response, transport):
            if call[:2] == ('runner-start.stat', 'GET') and sum(
                    c[:2] == call[:2] for c in transport.calls) == 2:
                response.body = io.BytesIO(stat(state='S'))
        result, _, _, _ = self.run_observation(Transport(change=change))
        self.assertFalse(result['validated'])
        self.assertIn('bytes changed', result['error'])

    def test_static_oversize_and_zero_refused(self):
        for value in ('4097', '0'):
            with self.subTest(value=value):
                def change(call, response, unused):
                    if call[:2] == ('runner-start.stat', 'HEAD'):
                        replace_header(response, 'Content-Length', value)
                result, _, _, _ = self.run_observation(Transport(change=change))
                self.assertFalse(result['validated'])

    def test_empty_logs_preserved_without_range_request(self):
        files = inputs()
        for name, _, _ in observer.TAILS:
            files[name] = b''
        result, path, _, transport = self.run_observation(Transport(files))
        self.assertTrue(result['validated'])
        self.assertIsNone(result['last_progress'])
        self.assertEqual(result['serial_tail'], [])
        self.assertFalse(any(n == 'runner.log' and m == 'GET' for n, m, _ in transport.calls))
        self.assertEqual((path / 'runner.tail.bin').read_bytes(), b'')

    def test_terminal_records_complete_and_in_transition(self):
        files = inputs()
        files['raw-status'] = b'3\n'
        result, _, _, _ = self.run_observation(Transport(files))
        self.assertEqual(result['terminal_records'], {'raw_status': 3, 'end_utc': None, 'both_observed': False})
        files['end.utc'] = b'2026-12-19T00:01:00Z\n'
        result, _, _, _ = self.run_observation(Transport(files))
        self.assertTrue(result['terminal_records']['both_observed'])

    def test_invalid_terminal_records_rejected(self):
        for name, value in [('raw-status', b'256\n'), ('raw-status', b'3\n4\n'),
                            ('end.utc', b'2026-12-18T23:36:12Z\n'), ('end.utc', b'garbage\n')]:
            with self.subTest(name=name, value=value):
                files = inputs()
                files[name] = value
                result, _, _, _ = self.run_observation(Transport(files))
                self.assertFalse(result['validated'])

    def test_optional_http_errors_other_than_404_are_rejected(self):
        def change(call, response, unused):
            if call[:2] == ('raw-status', 'HEAD'):
                response.status = 500
        result, _, _, _ = self.run_observation(Transport(change=change))
        self.assertFalse(result['validated'])

    def test_redirects_are_not_followed(self):
        self.assertIsNone(observer.NoRedirect().redirect_request(None, None, 302, '', {}, 'http://elsewhere/'))
        def change(call, response, unused):
            if call[:2] == ('runner-pid', 'HEAD'):
                response.status = 302
                response.headers['Location'] = 'http://elsewhere/'
        result, _, _, transport = self.run_observation(Transport(change=change))
        self.assertFalse(result['validated'])
        self.assertEqual(len(transport.calls), 1)

    def test_partial_lines_excluded_and_stdout_bounded(self):
        self.assertEqual(observer.complete_lines(b'broken prefix\nfull\npartial', 1), ['full'])
        files = inputs()
        large = '\u2603' * 3000
        files['runner.log'] = ('progress ' + large + '\nruntime-stats ' + large + '\n' +
                               ''.join('fault-cpu ' + large + '\n' for _ in range(10))).encode()
        files['serial.log'] = (large + '\n').encode() * 10
        result, _, _, _ = self.run_observation(Transport(files))
        self.assertTrue(result['validated'])
        self.assertLessEqual(len(result['serial_tail']), 10)
        self.assertLess(len(json.dumps(result, ensure_ascii=True)), 16384)

    def test_lf_delimiters_preserve_carriage_returns_until_complete(self):
        for raw, offset, expected in [
            (b'first\nsecond\n', 0, ['first', 'second']),
            (b'first\r\nsecond\r\n', 0, ['first', 'second']),
            (b'first\r\r\nsecond\r\r\n', 0, ['first', 'second']),
            (b'first\r\r\npartial\r\r', 0, ['first']),
            (b'fragment\r\r\nfull\r\r\npartial', 1, ['full']),
            (b'complete\nfull\n', 1, ['full']),
            (b'partial\r\r', 0, []),
            (b'', 0, []),
            (b'\n\r\r\n', 0, ['', '']),
            (b'bad\xff\r\r\n', 0, ['bad\\xff']),
        ]:
            with self.subTest(raw=raw, offset=offset):
                self.assertEqual(observer.complete_lines(raw, offset), expected)

    def test_observed_udevd_crcrlf_is_present_in_summary_and_raw(self):
        # The literal bytes were captured in S34 obs57 and persisted through
        # obs63. This is an in-memory replay, not another physical observation.
        message = b'Starting systemd-udevd version 255.4-1ubuntu8.19'
        raw = b'Loading, please wait...\n' + message + b'\r\r\n'
        files = inputs()
        files['serial.log'] = raw
        result, path, _, _ = self.run_observation(Transport(files))
        self.assertTrue(result['validated'])
        self.assertEqual(result['serial_tail'],
                         ['Loading, please wait...', message.decode()])
        self.assertEqual((path / 'serial.tail.bin').read_bytes(), raw)


if __name__ == '__main__':
    suite = unittest.defaultTestLoader.loadTestsFromTestCase(Checks)
    result = unittest.TextTestRunner(verbosity=2).run(suite)
    if result.wasSuccessful():
        print('S34 HTTP observer offline: %d protocol/identity/preservation controls PASS; no network calls' % result.testsRun)
    raise SystemExit(0 if result.wasSuccessful() else 1)
