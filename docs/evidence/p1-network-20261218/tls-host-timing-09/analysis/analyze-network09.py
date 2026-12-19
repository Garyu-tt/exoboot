#!/usr/bin/env python3
"""Recompute native TCP timing and observed guest progress from immutable logs."""
import argparse
import base64
import bisect
from datetime import datetime, timezone
from decimal import Decimal
import hashlib
import json
from pathlib import Path
import re


def micros(value):
    return int(Decimal(value) * 1000000)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('run', type=Path)
    parser.add_argument('--output', type=Path)
    args = parser.parse_args()
    run = args.run
    result = json.loads((run / 'result.json').read_text())
    assert result['source_commit'] == 'f622be1e1c89537b8a08f1fcc94c8267614a3a28'
    assert result['guest_probe_failed_stop'] and result['exit_code'] == -15
    for name, item in result['artifacts'].items():
        data = (run / name).read_bytes()
        assert len(data) == item['bytes'] and hashlib.sha256(data).hexdigest() == item['sha256'], name
    data = (run / 'native-network.strace').read_bytes()
    row = re.compile(r'^(\d+)\s+(\d+\.\d+)\s+(\w+)\((.*)\)\s+=\s+(-?\d+)(.*?)\s+<(\d+\.\d+)>$')
    active, connections, unparsed = {}, [], []
    for line_number, line in enumerate(data.decode().splitlines(), 1):
        match = row.match(line)
        if not match:
            if any(x in line for x in ('connect(', 'sendto(', 'recvfrom(', 'poll(', 'ppoll(')):
                unparsed.append({'line': line_number, 'text': line,
                    'active_tls_connections': [connection['index'] for connection in active.values()]})
            continue
        pid, timestamp, call, fields, returned, suffix, duration = match.groups()
        pid, ts, returned = int(pid), micros(timestamp), int(returned)
        fd_match = re.match(r'(\d+),?', fields)
        fd = int(fd_match.group(1)) if fd_match else None
        if call == 'connect' and 'sin_port=htons(443)' in fields:
            assert fd is not None and (pid, fd) not in active
            target = re.search(r'sin_addr=inet_addr\("(.*?)"\)', fields).group(1)
            target = re.sub(r'\\x([0-9a-fA-F]{2})', lambda x: chr(int(x.group(1), 16)), target)
            connection = {'index': len(connections) + 1, 'pid': pid, 'fd': fd,
                'peer': target + ':443', 'connect_us': ts, 'events': [], '_polls': []}
            connections.append(connection)
            active[pid, fd] = connection
        if call in ('poll', 'ppoll'):
            for (owner, descriptor), connection in active.items():
                if owner == pid and re.search(r'\bfd=' + str(descriptor) + r'[,}]', fields):
                    connection['_polls'].append({'time_us': ts, 'line': line_number,
                                                'duration_us': micros(duration), 'returned': returned})
                    if returned > 0 and ('revents=' in suffix):
                        connection['events'].append({'time_us': ts, 'line': line_number,
                            'call': call, 'returned': returned, 'raw': line})
            continue
        connection = active.get((pid, fd))
        if connection is None:
            continue
        event = {'time_us': ts, 'line': line_number, 'call': call,
                 'returned': returned, 'duration_us': micros(duration), 'raw': line}
        if call in ('sendto', 'sendmsg', 'sendmmsg'):
            assert call == 'sendto', 'A new send form needs explicit parsing'
            payload = re.match(r'\d+, "((?:\\.|[^"\\])*)"(?:\.\.\.)?, (\d+),', fields)
            assert payload, line
            requested = int(payload.group(2))
            event['requested_bytes'] = requested
            prefix = bytes(int(x, 16) for x in re.findall(r'\\x([0-9a-fA-F]{2})', payload.group(1)))
            event['captured_prefix_hex'] = prefix.hex()
            if requested and 'first_payload_attempt_us' not in connection:
                connection['first_payload_attempt_us'] = ts
                connection['first_payload_prefix_hex'] = prefix[:11].hex()
                connection['first_payload_clienthello_prefix'] = len(prefix) >= 6 and prefix[0] == 22 and prefix[1] == 3 and prefix[5] == 1
            if returned > 0:
                connection.setdefault('first_positive_send_us', ts)
            if 'EPIPE' in suffix:
                connection.setdefault('first_epipe_us', ts)
        if call in ('recvfrom', 'recvmsg', 'recvmmsg'):
            if returned == 0:
                connection.setdefault('first_receive_eof_us', ts)
            if returned > 0:
                connection.setdefault('first_positive_receive_us', ts)
        if call in ('connect', 'sendto', 'sendmsg', 'sendmmsg', 'recvfrom', 'recvmsg', 'recvmmsg', 'getsockopt', 'shutdown', 'close'):
            connection['events'].append(event)
        if call == 'close':
            connection['close_us'] = ts
            del active[pid, fd]

    assert len(connections) == 2 and not active
    assert not [item for item in unparsed if item['active_tls_connections']], unparsed[:10]
    records = [json.loads(line) for line in (run / 'output-observation.jsonl').read_text().splitlines()]
    assert records[-1]['kind'] == 'observer_end' and records[-1]['result_present']
    streams, intervals = {}, {}
    for name in ('serial.log', 'runner.log'):
        assembled = bytearray()
        intervals[name] = []
        for record in records:
            if record.get('file') != name:
                continue
            chunk = base64.b64decode(record['base64'], validate=True)
            assert record['offset'] == len(assembled) and record['bytes'] == len(chunk)
            assert hashlib.sha256(chunk).hexdigest() == record['sha256']
            assembled.extend(chunk)
            intervals[name].append((len(assembled), record))
        streams[name] = bytes(assembled)
        assert streams[name] == (run / name).read_bytes(), name

    def visibility(name, end):
        rows = intervals[name]
        return rows[bisect.bisect_left([row[0] for row in rows], end)][1]

    progress = []
    for match in re.finditer(rb'progress retired=(\d+) calls=(\d+) rip=([0-9a-f]+)', streams['runner.log']):
        visible = visibility('runner.log', match.end())
        progress.append({'retired': int(match.group(1)), 'calls': int(match.group(2)),
            'rip': '0x' + match.group(3).decode(), 'visibility_us': visible['wall_ns'] // 1000,
            'visibility_kind': visible['kind'], 'offset': match.start()})
    markers = []
    for match in re.finditer(rb'random: crng init done|TLS: unspecified error|P1NET-FAIL:[^\r\n]+|P1:ALPINE network-exit=1', streams['serial.log']):
        visible = visibility('serial.log', match.end())
        markers.append({'text': match.group().decode(), 'offset': match.start(),
            'visible_by_us': visible['wall_ns'] // 1000, 'visibility_kind': visible['kind']})

    for connection in connections:
        start = connection['connect_us']
        eof = connection['first_receive_eof_us']
        first = connection['first_payload_attempt_us']
        assert eof < first and connection['first_payload_clienthello_prefix']
        connection['peer_eof_before_first_payload_attempt'] = True
        connection['connect_to_eof_us'] = eof - start
        connection['connect_to_first_payload_attempt_us'] = first - start
        connection['eof_to_first_payload_attempt_us'] = first - eof
        connection['no_positive_receive_observed'] = 'first_positive_receive_us' not in connection
        connection['connect_utc'] = datetime.fromtimestamp(start / 1000000, timezone.utc).isoformat()
        polls = [p for p in connection.pop('_polls') if start <= p['time_us'] <= eof]
        assert len(polls) > 1
        gaps = [(b['time_us'] - a['time_us'], a, b) for a, b in zip(polls, polls[1:])]
        gap, before, after = max(gaps, key=lambda x: x[0])
        connection['polls_before_eof'] = {'count': len(polls), 'max_consecutive_entry_gap_us': gap,
            'max_gap_from_line': before['line'], 'max_gap_to_line': after['line'],
            'max_poll_call_duration_us': max(p['duration_us'] for p in polls)}
        connection['observed_progress_until_first_payload'] = [x for x in progress
            if x['visibility_kind'] == 'observed_append' and start <= x['visibility_us'] <= first]
        connection['observed_progress_count'] = len(connection['observed_progress_until_first_payload'])
        connection['kernel_range_sample_count'] = sum(int(x['rip'], 16) >= 0xffff800000000000
            for x in connection['observed_progress_until_first_payload'])
        for event in connection['events']:
            event['since_connect_us'] = event['time_us'] - start

    offsets = [r['wall_ns'] - r['monotonic_ns'] for r in records]
    report = {'schema': 'p1-native-tls-timing-v1', 'source_commit': result['source_commit'],
        'source_tree': result['source_tree'], 'binary_sha256': result['binary_sha256'],
        'run_elapsed_seconds': result['elapsed_seconds'], 'raw_exit_code': result['exit_code'],
        'guest_probe_failed_at_prompt': True, 'physical_execution': False,
        'trace_sha256': hashlib.sha256(data).hexdigest(), 'trace_bytes': len(data),
        'trace_clock': 'strace -ttt absolute epoch wall timestamps; -T syscall durations',
        'observer_sha256': hashlib.sha256((run / 'output-observation.jsonl').read_bytes()).hexdigest(),
        'observer_reconstructs_serial_and_runner_exactly': True,
        'observer_wall_minus_monotonic_range_ns': max(offsets) - min(offsets),
        'observer_limit': 'Observed file visibility at100ms polling, not exact guest instruction timestamps. Historical prefix timestamps are upper bounds only.',
        'connections': connections, 'serial_markers': markers,
        'progress': progress, 'unparsed_relevant_syscalls': unparsed,
        'interpretation': 'For both connections, receive EOF precedes the first observed positive-length send attempt containing a ClientHello prefix. Native polling remains frequent. A remote idle deadline is consistent with this order, not independently established server policy.',
        'limits': ['No TLS server certificate or response bytes were received on these connections.',
                   'The tracer can add overhead; the earlier untraced run also failed, but the timing difference is not a controlled performance benchmark.',
                   'RNG initialization alone is not proven to remove the delay: the second connect follows visibility of crng initialization yet first payload remains later than receive EOF.',
                   'Guest ASLR maps/instruction bytes were not captured by this run. Any later DSO attribution is explicitly an inference.',
                   'No guest binaries, TLS verification, clock settings, network payloads or runtime sources were changed.']}
    text = json.dumps(report, indent=2) + '\n'
    if args.output:
        with args.output.open('x') as stream:
            stream.write(text)
    print(text, end='')


if __name__ == '__main__':
    main()
