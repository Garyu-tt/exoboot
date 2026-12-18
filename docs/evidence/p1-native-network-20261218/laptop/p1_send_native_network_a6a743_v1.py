#!/usr/bin/env python3
"""Prepare and queue a bounded, exact-byte transfer to the live P0 RAM host."""
import base64
import datetime
import gzip
import hashlib
import json
import os
from pathlib import Path
import sys

BASE = Path(__file__).resolve().parent
SESSION = BASE / 'serial-03-p1-a6a743'
OUT = BASE / 'p1-native-network-transfer-a6a743-v1'
EXPECTED = 'd1842184375c0e7212c15c4f143fc84269b20c1a8ee98e5dc5425ea71e0a6361'
TAG = 'a6a743-nwpa1'

def sha(b):
    return hashlib.sha256(b).hexdigest()

def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()

def fresh(path, data):
    with path.open('xb') as f:
        f.write(data)

def publish(path, data):
    if path.exists() or path.with_suffix('.sent.json').exists():
        raise RuntimeError('Refusing to overwrite queued command: ' + str(path))
    tmp = path.with_suffix('.pending')
    fresh(tmp, data)
    os.rename(tmp, path)

def ensure_idle():
    state = json.loads((SESSION/'status.json').read_text())
    assert state['phase'] == 'connected' and state['port'] == 'COM3'
    age=(datetime.datetime.now(datetime.timezone.utc)-datetime.datetime.fromisoformat(state['updated_utc'])).total_seconds()
    assert 0 <= age < 15, 'Stale capture status'
    for path in (SESSION/'commands').glob('*.txt'):
        r = json.loads(path.with_suffix('.sent.json').read_text())
        assert r['outcome'] == 'sent-once'

mode = sys.argv[1]
if mode == 'all':
    import subprocess, time
    for phase in ['prepare', 'header']:
        subprocess.run([sys.executable, __file__, phase], check=True)
    start=time.monotonic()
    while time.monotonic()-start < 12:
        h=json.loads((OUT/'header-queue.json').read_text())
        lines=(SESSION/'received.bin').read_bytes()[h['rx_offset']:].replace(b'\r\n',b'\n').split(b'\n')
        if ('__P0_REF_READY_'+TAG+'__').encode() in lines:
            subprocess.run([sys.executable, __file__, 'data'], check=True)
            raise SystemExit(0)
        time.sleep(.1)
    raise SystemExit('Ready not observed within 12s; no data queued, inspect before any retry')
if mode == 'prepare':
    OUT.mkdir(exist_ok=False)
    binary = (BASE/'p1-native-network-tools-a6a743-v3/native-network-tools.tar.gz').read_bytes()
    assert len(binary) == 6689267 and sha(binary) == EXPECTED
    compressed = gzip.compress(binary, compresslevel=9, mtime=0)
    encoded = base64.b64encode(compressed)
    chunks = [encoded[i:i+8188] + b'\n' for i in range(0, len(encoded), 8188)]
    wire = b''.join(chunks)
    fresh(OUT/'wire.b64', wire)
    command = (
        "if [ ! -e /run/p0/xfer-" + TAG + " ]; then ( "
        "if mkdir /run/p0/xfer-" + TAG + " && "
        "p0_saved_tty=$(/p0/busybox stty -g) && /p0/busybox stty raw -echo; then "
        "trap '/p0/busybox stty \"$p0_saved_tty\"' EXIT; "
        "trap 'exit 129' HUP; trap 'exit 130' INT; trap 'exit 143' TERM; "
        "printf '\\n__P0_REF_READY_%s__\\n' '" + TAG + "'; "
        "/p0/busybox timeout -s TERM -k 2 120 /p0/busybox head -c " + str(len(wire)) +
        " >/run/p0/xfer-" + TAG + "/wire.b64 2>/run/p0/xfer-" + TAG + "/receiver.log; "
        "p0_transfer_rc=$?; /p0/busybox stty \"$p0_saved_tty\"; "
        "printf '\\n__P0_REF_DONE_%s__ raw=%s\\n' '" + TAG + "' \"$p0_transfer_rc\"; "
        "/p0/busybox wc -c /run/p0/xfer-" + TAG + "/wire.b64; "
        "/p0/busybox sha256sum /run/p0/xfer-" + TAG + "/wire.b64; "
        "else printf 'RECEIVER_SETUP_FAILED\\n'; fi ); "
        "else printf 'REFUSED_EXISTING_TRANSFER\\n'; fi\n"
    ).encode('ascii')
    assert len(command) <= 1000, 'Host interactive line must fit the observed editor limit'
    fresh(OUT/'header.txt', command)
    manifest = {'utc': now(), 'binary_sha256': EXPECTED, 'binary_bytes': len(binary),
                'gzip_sha256': sha(compressed), 'gzip_bytes': len(compressed),
                'wire_sha256': sha(wire), 'wire_bytes': len(wire), 'chunks': len(chunks),
                'header_sha256': sha(command), 'receiver_timeout_seconds': 120,
                'payload_kind': 'unchanged signed Ubuntu ARM64 native network tools, private loader gate passed', 'physical_execution': False, 'tag': TAG}
    fresh(OUT/'manifest.json', (json.dumps(manifest, indent=2)+'\n').encode())
    print(json.dumps(manifest))
elif mode == 'header':
    ensure_idle()
    snapshot = (SESSION/'received.bin').read_bytes()
    record = {'utc': now(), 'rx_offset': len(snapshot), 'rx_prefix_sha256': sha(snapshot)}
    fresh(OUT/'header-queue.json', (json.dumps(record, indent=2)+'\n').encode())
    publish(SESSION/'commands'/'6500-native-network-receiver-v1.txt', (OUT/'header.txt').read_bytes())
    print(json.dumps(record))
elif mode == 'data':
    ensure_idle()
    header = json.loads((OUT/'header-queue.json').read_text())
    started = datetime.datetime.fromisoformat(header['utc'])
    elapsed = (datetime.datetime.now(datetime.timezone.utc)-started).total_seconds()
    assert elapsed < 60, 'Too late to queue payload within receiver timeout'
    tail = (SESSION/'received.bin').read_bytes()[header['rx_offset']:]
    lines = tail.replace(b'\r\n', b'\n').split(b'\n')
    assert ('__P0_REF_READY_'+TAG+'__').encode() in lines, 'Exact ready marker absent'
    assert not any(x.startswith(('__P0_REF_DONE_'+TAG+'__').encode()) for x in lines)
    wire = (OUT/'wire.b64').read_bytes()
    manifest = json.loads((OUT/'manifest.json').read_text())
    assert sha(wire) == manifest['wire_sha256']
    chunks = wire.splitlines(keepends=True)
    assert len(chunks) == manifest['chunks'] and all(len(x) <= 8189 and x.endswith(b'\n') for x in chunks)
    record = {'utc': now(), 'receiver_age_seconds': elapsed, 'files': []}
    fresh(OUT/'data-intent.json', (json.dumps(record, indent=2)+'\n').encode())
    for i, chunk in enumerate(chunks):
        name = f'{6501+i:04d}-native-network-data-v1.txt'
        publish(SESSION/'commands'/name, chunk)
        record['files'].append(name)
    record['completed_utc'] = now()
    fresh(OUT/'data-queued.json', (json.dumps(record, indent=2)+'\n').encode())
    print(json.dumps({'files':len(chunks), 'wire_bytes':len(wire), 'queued_utc':record['completed_utc']}))
else:
    raise SystemExit('prepare | header | data')
