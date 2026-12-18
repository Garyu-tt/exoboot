#!/usr/bin/env python3
"""Read an immutable RAM-host archive through the existing console queue.

This program never opens the serial port. Every command has a fresh name and is
sent only once by the already running capture service. An incomplete attempt is
retained and must not be resumed under the same queue prefix/output directory.
"""
import argparse
import base64
import datetime
import hashlib
import json
import os
from pathlib import Path
import re
import time


def sha(data):
    return hashlib.sha256(data).hexdigest()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--session', type=Path, required=True)
    p.add_argument('--output', type=Path, required=True)
    p.add_argument('--remote', required=True)
    p.add_argument('--bytes', type=int, required=True)
    p.add_argument('--sha256', required=True)
    p.add_argument('--tag', required=True)
    p.add_argument('--queue-prefix', type=int, required=True)
    a = p.parse_args()
    assert re.fullmatch(r'/run/p0/[A-Za-z0-9_./-]+', a.remote)
    assert '..' not in a.remote.split('/')
    assert re.fullmatch(r'[0-9a-f]{64}', a.sha256)
    assert re.fullmatch(r'[A-Z0-9_]{5,40}', a.tag)
    assert 0 < a.bytes <= 16 * 1024 * 1024
    count = (a.bytes + 8191) // 8192
    assert 1000 <= a.queue_prefix and a.queue_prefix + count <= 10000
    a.output.mkdir(exist_ok=False)
    rx = a.session / 'received.bin'
    commands = a.session / 'commands'
    before = rx.read_bytes()
    record = {'schema': 'p1-existing-console-archive-export-v1',
              'remote': a.remote, 'expected_bytes': a.bytes,
              'expected_sha256': a.sha256, 'opened_serial_port': False,
              'rx_before_bytes': len(before), 'rx_before_sha256': sha(before),
              'started_utc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
              'result': 'RUNNING', 'parts': []}
    (a.output / 'intent.json').write_text(json.dumps(record, indent=2) + '\n')
    chunks = []
    try:
        for i in range(count):
            state = json.loads((a.session / 'status.json').read_text())
            age = (datetime.datetime.now(datetime.timezone.utc) -
                   datetime.datetime.fromisoformat(state['updated_utc'])).total_seconds()
            assert state['phase'] == 'connected' and state['port'] == 'COM3' and 0 <= age < 15
            pending = [x for x in commands.glob('*.txt') if not x.with_suffix('.sent.json').exists()]
            assert not pending, 'another console command is pending'
            start = ('__' + a.tag + '_PART_' + str(i) + '_BEGIN__').encode()
            end = ('__' + a.tag + '_PART_' + str(i) + '_END__').encode()
            cmd = ("printf '\\n" + start.decode() + "\\n'; /p0/busybox dd if=" +
                   a.remote + ' bs=8192 skip=' + str(i) +
                   " count=1 2>/dev/null | /p0/busybox base64; printf '\\n" +
                   end.decode() + "\\n'\n").encode('ascii')
            assert len(cmd) <= 800
            name_tag = a.tag.lower().replace('_', '-')
            target = commands / (f'{a.queue_prefix + i:04d}-p1-export-{name_tag}.txt')
            assert re.fullmatch(r'[0-9]{4}-[a-z0-9-]+\.txt', target.name)
            assert not target.exists() and not target.with_suffix('.sent.json').exists()
            offset = rx.stat().st_size
            with target.with_suffix('.pending').open('xb') as f:
                f.write(cmd)
            os.rename(target.with_suffix('.pending'), target)
            deadline = time.monotonic() + 30
            while True:
                tail = rx.read_bytes()[offset:]
                lines = tail.replace(b'\r', b'').split(b'\n')
                if end in lines:
                    break
                if time.monotonic() >= deadline:
                    raise TimeoutError('no completed response; do not resend this command')
                time.sleep(0.1)
            assert lines.count(start) == lines.count(end) == 1
            first, last = lines.index(start), lines.index(end)
            assert first < last
            encoded = b''.join(lines[first + 1:last])
            chunk = base64.b64decode(encoded, validate=True)
            expected = min(8192, a.bytes - i * 8192)
            assert len(chunk) == expected, 'wrong chunk size'
            sent = json.loads(target.with_suffix('.sent.json').read_text())
            assert sent['outcome'] == 'sent-once'
            (a.output / f'part-{i:04d}.bin').write_bytes(chunk)
            record['parts'].append({'part': i, 'queue_file': target.name,
                                    'rx_offset': offset, 'bytes': len(chunk),
                                    'sha256': sha(chunk), 'command_sha256': sha(cmd),
                                    'sent_receipt': sent})
            chunks.append(chunk)
        archive = b''.join(chunks)
        assert len(archive) == a.bytes and sha(archive) == a.sha256
        with (a.output / Path(a.remote).name).open('xb') as f:
            f.write(archive)
        record['result'] = 'EXACT_ARCHIVE_EXPORTED'
    except Exception as error:
        record['result'] = 'FAIL_RETAINED_NO_RETRY'
        record['error'] = repr(error)
        raise
    finally:
        after = rx.read_bytes()
        (a.output / 'export.serial').write_bytes(after[len(before):])
        record.update({'rx_after_bytes': len(after), 'rx_after_sha256': sha(after),
                       'finished_utc': datetime.datetime.now(datetime.timezone.utc).isoformat()})
        (a.output / 'result.json').write_text(json.dumps(record, indent=2) + '\n')
        print(json.dumps({k: v for k, v in record.items() if k != 'parts'}), flush=True)


if __name__ == '__main__':
    main()
