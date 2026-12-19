#!/usr/bin/env python3
"""One read-only S34 observation; importing this module performs no I/O."""
import argparse
import datetime as dt
import hashlib
import json
import os
from pathlib import Path
import re
import time
import urllib.error
import urllib.request
import uuid

BASE_URL = 'http://172.31.0.2:26380'
IDENTITY = {'runner_pid': 31202, 'runner_starttime': 8978916,
            'start_utc': '2026-12-18T23:36:13Z',
            'host_boot_id': '6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6'}
TAILS = (('runner.log', 24 * 1024, 'runner.tail.bin'),
         ('serial.log', 32 * 1024, 'serial.tail.bin'),
         ('memory-samples.tsv', 4 * 1024, 'memory.tail.bin'))
STATIC = (('runner-pid', 32), ('runner-start.stat', 4096),
          ('start.utc', 64), ('host-boot-id', 64))
HTTP_TIMEOUT = 5.0
OBSERVATION_SECONDS = 60.0


class Refused(Exception):
    pass


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, *args, **kwargs):
        return None


def save(path, data):
    """Exclusive local files; preserve failures rather than overwrite them."""
    with path.open('xb') as stream:
        stream.write(data)
        stream.flush()
        os.fsync(stream.fileno())


def encoded(value):
    return (json.dumps(value, indent=2, ensure_ascii=True) + '\n').encode()


def one_header(response, name, optional=False):
    values = response.headers.get_all(name, [])
    if optional and not values:
        return None
    if len(values) != 1:
        raise Refused('missing/duplicate ' + name)
    return values[0]


def decimal(value, name):
    if not re.fullmatch(r'[0-9]{1,19}', value):
        raise Refused('invalid decimal ' + name)
    result = int(value)
    if result > (1 << 63) - 1:
        raise Refused('oversized decimal ' + name)
    return result


class Reader:
    def __init__(self, out, opener):
        self.out, self.opener = out, opener
        self.requests = []
        self.deadline = time.monotonic() + OBSERVATION_SECONDS

    def request(self, name, method, byte_range=None):
        remaining = self.deadline - time.monotonic()
        if remaining <= 0:
            raise Refused('observation deadline')
        headers = {'Accept-Encoding': 'identity', 'Connection': 'close'}
        if byte_range is not None:
            headers['Range'] = 'bytes=%d-%d' % byte_range
        record = {'name': name, 'method': method, 'requested_range': byte_range,
                  'requested_utc': dt.datetime.now(dt.timezone.utc).isoformat(),
                  'timeout_seconds': min(HTTP_TIMEOUT, remaining)}
        self.requests.append(record)
        request = urllib.request.Request(BASE_URL + '/' + name,
                                         headers=headers, method=method)
        try:
            try:
                response = self.opener.open(request, timeout=record['timeout_seconds'])
            except urllib.error.HTTPError as error:
                response = error
            record.update(status=response.status, headers=list(response.headers.items()))
            return response, record
        except Exception as error:
            record['error'] = type(error).__name__ + ': ' + str(error)[:256]
            raise

    def fetch(self, name, limit, tag, *, kind='static', optional=False):
        response, head = self.request(name, 'HEAD')
        try:
            if optional and response.status == 404:
                head['optional_missing'] = True
                return None, {'missing': True}
            if response.status != 200:
                raise Refused('HEAD status for ' + name)
            length = decimal(one_header(response, 'Content-Length'), 'Content-Length')
            if kind == 'static' and (length == 0 or length > limit):
                raise Refused('static size for ' + name)
        finally:
            response.close()
        count = min(length, limit)
        start = length - count if kind == 'tail' else 0
        record = {'source': name, 'head_length': length, 'offset': start,
                  'requested_bytes': count, 'limit': limit, 'kind': kind,
                  'snapshot_atomic': False}
        data = bytearray()
        response = None
        get = None
        try:
            if count:
                response, get = self.request(name, 'GET', (start, start + count - 1))
                if response.status != 206:
                    raise Refused('GET must return 206 for ' + name)
                if one_header(response, 'Content-Encoding', True) not in (None, 'identity'):
                    raise Refused('encoded range for ' + name)
                if response.headers.get_all('Transfer-Encoding', []):
                    raise Refused('transfer encoding for ' + name)
                if decimal(one_header(response, 'Content-Length'), 'Content-Length') != count:
                    raise Refused('range Content-Length mismatch for ' + name)
                value = one_header(response, 'Content-Range')
                match = re.fullmatch(r'bytes ([0-9]+)-([0-9]+)/([0-9]+)', value)
                if not match:
                    raise Refused('malformed Content-Range for ' + name)
                lo, hi, total = (decimal(x, 'Content-Range') for x in match.groups())
                if (lo, hi) != (start, start + count - 1) or total < length:
                    raise Refused('wrong/shrunk Content-Range for ' + name)
                if kind == 'static' and total != length:
                    raise Refused('static length changed for ' + name)
                record['content_range'] = value
                while len(data) < count:
                    if time.monotonic() >= self.deadline:
                        raise Refused('observation deadline during body')
                    block = response.read1(min(4096, count - len(data)))
                    if not block:
                        raise Refused('short body for ' + name)
                    if len(block) > count - len(data):
                        raise Refused('reader exceeded bounded request')
                    data.extend(block)
            record['complete'] = True
            return bytes(data), record
        finally:
            if response is not None:
                response.close()
            raw = bytes(data)
            save(self.out / tag, raw)
            record.update(file=tag, bytes=len(raw), sha256=hashlib.sha256(raw).hexdigest())
            if get is not None:
                get['body'] = record
            else:
                head['body'] = record


def token(raw):
    value = raw.decode('ascii')
    if value.endswith('\n'):
        value = value[:-1]
    if not value or '\n' in value or '\r' in value or value.strip() != value:
        raise Refused('invalid static token')
    return value


def identity(reader, suffix):
    values = {name: reader.fetch(name, limit, name + '.' + suffix)[0]
              for name, limit in STATIC}
    if token(values['runner-pid']) != str(IDENTITY['runner_pid']):
        raise Refused('runner PID differs')
    stat = values['runner-start.stat'].decode('ascii').rstrip('\n')
    # comm may contain spaces and closing parentheses. Fields after its final
    # ') ' start at field3; starttime is field22, index19 in this suffix.
    prefix, separator, rest = stat.rpartition(') ')
    fields = rest.split()
    if (not separator or not prefix.startswith(str(IDENTITY['runner_pid']) + ' (')
            or len(fields) < 20 or fields[19] != str(IDENTITY['runner_starttime'])):
        raise Refused('runner stat PID/starttime differs')
    if token(values['start.utc']) != IDENTITY['start_utc']:
        raise Refused('start UTC differs')
    if token(values['host-boot-id']) != IDENTITY['host_boot_id']:
        raise Refused('host boot ID differs')
    return values


def complete_lines(raw, offset):
    # Only LF completes a captured record. Serial output can contain CRCRLF;
    # splitlines() would detach its text at the first CR and discard it below.
    lines = raw.split(b'\n')[:-1]  # discard the trailing incomplete fragment
    if offset and lines:
        lines = lines[1:]  # conservatively discard a possible leading fragment
    return [line.decode('utf-8', errors='backslashreplace').rstrip('\r')
            for line in lines]


def clipped(line, limit=768):
    if len(json.dumps(line, ensure_ascii=True)) <= limit:
        return line
    lo, hi = 0, len(line)
    suffix = ' [stdout truncated; raw chunk retained]'
    while lo < hi:
        mid = (lo + hi + 1) // 2
        if len(json.dumps(line[:mid] + suffix, ensure_ascii=True)) <= limit:
            lo = mid
        else:
            hi = mid - 1
    return line[:lo] + suffix


def observe(output_root, *, initial_head=False, opener=None):
    output_root = Path(output_root)
    if output_root.is_symlink():
        raise Refused('output root is a symlink')
    output_root.mkdir(mode=0o700, parents=True, exist_ok=True)
    now = dt.datetime.now(dt.timezone.utc)
    out = output_root / (now.strftime('%Y%m%dT%H%M%S.%fZ') + '-' + uuid.uuid4().hex[:8])
    out.mkdir(mode=0o700, exist_ok=False)
    reader = Reader(out, opener or urllib.request.build_opener(
        urllib.request.ProxyHandler({}), NoRedirect()))
    result = {'observed_utc': now.isoformat(), 'observation_dir': str(out),
              'validated': False, 'snapshot_atomic': False, 'expected_identity': IDENTITY}
    try:
        if initial_head:
            # Only an explicit first invocation requests a head. Preserve this
            # exclusive intent even if it fails; never silently fetch it again.
            save(output_root / 'initial-head-request.json', encoded(
                {'identity': IDENTITY, 'observation_dir': str(out)}))
        before = identity(reader, 'before')
        texts = {}
        for name, limit, tag in TAILS:
            raw, record = reader.fetch(name, limit, tag, kind='tail')
            texts[name] = complete_lines(raw, record['offset'])
        if initial_head:
            raw, _ = reader.fetch('runner.log', 16 * 1024, 'runner.head.bin', kind='head')
            lines = complete_lines(raw, 0)
            selected = [line for line in lines if line.startswith(
                ('native-presenter open ', 'native-presenter capture='))]
            selected += [line for line in lines if line.startswith(
                ('profile=', 'extended-boot-budget ', 'host-measurement-only ',
                 'clock-host-monotonic ', 'config ', 'runtime-config '))]
            result['initial_config'] = [clipped(line, 384) for line in selected[:6]]
        raw_status, _ = reader.fetch('raw-status', 32, 'raw-status', optional=True)
        end, _ = reader.fetch('end.utc', 64, 'end.utc', optional=True)
        status = decimal(token(raw_status), 'raw-status') if raw_status is not None else None
        if status is not None and status > 255:
            raise Refused('raw-status outside shell exit range')
        end_utc = token(end) if end is not None else None
        if end_utc is not None:
            if not re.fullmatch(r'\d{4}-\d\d-\d\dT\d\d:\d\d:\d\dZ', end_utc):
                raise Refused('invalid end UTC')
            if dt.datetime.fromisoformat(end_utc.replace('Z', '+00:00')) < dt.datetime.fromisoformat(
                    IDENTITY['start_utc'].replace('Z', '+00:00')):
                raise Refused('end precedes start')
        if identity(reader, 'after') != before:
            raise Refused('static identity bytes changed during observation')
        runner = texts['runner.log']
        def last(prefix, limit):
            rows = [line for line in runner if line.startswith(prefix)]
            return clipped(rows[-1], limit) if rows else None
        result.update(validated=True,
            last_progress=last('progress ', 1024),
            runtime_stats=last('runtime-stats ', 2048),
            terminal_fault_lines=[clipped(x, 512) for x in runner if x.startswith(
                ('stop=', 'fault-', 'guest-code-fingerprint '))][-10:],
            serial_tail=[clipped(x, 256) for x in texts['serial.log'][-10:]],
            memory_tail=[clipped(x, 256) for x in texts['memory-samples.tsv'][-2:]],
            terminal_records={'raw_status': status, 'end_utc': end_utc,
                              'both_observed': status is not None and end_utc is not None},
            complete_lines_only=True)
    except Exception as error:
        result['error'] = clipped(type(error).__name__ + ': ' + str(error), 512)
    metadata = {'schema': 's34-bounded-http-observation-v1', 'base_url': BASE_URL,
                'requests': reader.requests, 'result': result,
                'process_liveness_claimed': False, 'physical_frame_claimed': False}
    save(out / 'observation.json', encoded(metadata))
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output-root', type=Path, required=True)
    parser.add_argument('--initial-head', action='store_true',
                        help='once only per output root: additionally preserve first16KiB of runner.log')
    args = parser.parse_args()
    try:
        result = observe(args.output_root, initial_head=args.initial_head)
    except Exception as error:
        result = {'validated': False, 'error': clipped(type(error).__name__ + ': ' + str(error), 512)}
    print(json.dumps(result, separators=(',', ':'), ensure_ascii=True))
    return 0 if result['validated'] else 2


if __name__ == '__main__':
    raise SystemExit(main())
