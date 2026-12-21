#!/usr/bin/env python3
"""Read-only G03 collector. Keep the output directory private. Only the
allowlisted archive is for review. No guest input, process signals or retries.
"""
import argparse
import hashlib
import io
import json
import os
from pathlib import Path
import re
import tarfile
import types
import urllib.request

READER_SHA = '3b650637d067dd8368decd64138cc674b8adfdf6eff653cb0a4d0cca5424d6b6'
IDENTITY = {'runner_pid': 24731, 'runner_starttime': 16894479,
            'start_utc': '2026-12-19T21:35:29Z',
            'host_boot_id': '6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6'}
BASE_URL = 'http://172.31.0.2:26403'
NONCE = '07bb8ffa632a4356a37262f90aea9920'
HEADER = b'P6\n720 1280\n255\n'
PIXELS = 720 * 1280 * 3
G01_SHA = '7677f26fb783deb4dac9247f684a0b6612751255e5d941892d826f23dcbe7a80'
U32 = (1 << 32) - 1
FIXTURE = 'fefe3f0326dd25d039414c1ab922d3ee'
GUEST_ROOT = '/run/p1-g02-original-xorg-01'
X11 = GUEST_ROOT + '/root/run/g02-x11-01'
# Exact serial bytes through the idle prompt following the card probe.
# This includes the original refusal and the verified transport/child links.
CARD_PREFIX_BYTES = 56635
CARD_PREFIX_SHA = 'ced4f255c8dc236b23747d1fdb0d04cdd209c6717e89ac4df286bab87b6d1f48'
HELP_PREFIX_BYTES = 68635
HELP_PREFIX_SHA = 'ede0b9ccb46b941585cd6d4b7d82380965371c11143c127c1aa97bcea138e2f8'
HELP_STDERR = '0efe03b4ce1d1a9c30cee92d07b8c86426b88d3fcb52abeb7ad75423f8a8997b'
CARD_REFUSAL = 'G02_GUEST_READINESS_REFUSED reason=card_device records=' + GUEST_ROOT
CARD_SEQUENCE = ('G03_CARD_BEGIN', 'G03_CARD_END', 'G03_CARD_RESUME', 'G03_CARD_RC=0',
                 'G03_XORG_PREPARED', 'G03_XORG_SEALED')
STATIC_CAPTURE = {
    'frame.json': 4096,
    'frame.ppm': len(HEADER) + PIXELS,
    'capture-request.txt': 1024,
    'capture-status.txt': 32,
    'preclient-producer.txt': 32,
}
LOGS = {'runner.log': 16 * 1024 * 1024, 'serial.log': 1024 * 1024}


def digest(raw):
    return hashlib.sha256(raw).hexdigest()


def require(ok, message):
    if not ok:
        raise ValueError(message)


def pairs(items):
    result = {}
    for key, value in items:
        require(key not in result, 'duplicate metadata key')
        result[key] = value
    return result


def uint(value, maximum=(1 << 64) - 1):
    return type(value) is int and 0 <= value <= maximum


def lines(raw):
    return [x.rstrip(b'\r').decode('utf-8', 'backslashreplace')
            for x in raw.split(b'\n')[:-1]]


def validate_frame(meta_raw, ppm, runner, baseline, *, evidence=None):
    m = json.loads(meta_raw.decode('ascii'), object_pairs_hook=pairs)
    require(type(m) is dict, 'metadata object')
    expected = {'schema': 'p1-composed-resource-capture-v1', 'kind': 'resource',
                'native_width': 720, 'native_height': 1280, 'rotation': 90,
                'pixel_bytes': PIXELS, 'format': 'P6 RGB8 top-left',
                'capture_source': 'composed-back-buffer', 'capture_uploaded_pixels': False,
                'physical_panel_observed': False, 'performance_measurement': False,
                'presentation_confirmed': True}
    for key, value in expected.items():
        require(type(m.get(key)) is type(value) and m[key] == value, 'metadata ' + key)
    require(m.get('cause') in ('scanout', 'flush'), 'resource cause')
    ids = ('resource_id', 'texture_id', 'cursor_resource_id')
    counters = ('frame', 'resource_frame', 'producer', 'consumer', 'requested_after_frame')
    timestamps = ('request_seen_monotonic', 'confirmed_monotonic')
    require(set(m) == set(expected).union(ids, counters, timestamps, ('crop', 'cause')),
            'unexpected metadata fields')
    for key in ids:
        require(uint(m.get(key), U32), 'identifier ' + key)
    for key in counters:
        require(uint(m.get(key)), 'counter ' + key)
    require(m['resource_id'] > 0 and m['texture_id'] > 0 and
            m['frame'] > m['requested_after_frame'] and
            0 < m['resource_frame'] <= m['frame'] and
            m['producer'] > baseline and m['consumer'] >= m['producer'], 'frame ordering')
    require(type(m.get('crop')) is list and len(m['crop']) == 4 and
            all(uint(v, U32) for v in m['crop']) and
            m['crop'][2] > 0 and m['crop'][3] > 0, 'crop')
    times = []
    for key in timestamps:
        t = m.get(key)
        require(type(t) is list and len(t) == 2 and uint(t[0], (1 << 63) - 1) and
                uint(t[1], 999999999), 'timestamp ' + key)
        times.append(tuple(t))
    require(times[1] >= times[0], 'timestamp order')
    require(len(ppm) == len(HEADER) + PIXELS and ppm.startswith(HEADER), 'PPM geometry/length')
    require(ppm[len(HEADER):] != ppm[-3:] * (PIXELS // 3), 'uniform image')
    proof = validate_presenter(lines(runner), m, baseline)
    if evidence is not None:
        evidence.update(proof)
    return m


IMPORT = re.compile(
    r'native-presenter import resource=(\d+) texture=(\d+) size=(\d+)x(\d+) '
    r'format=(\d+) flags=(\d+)', re.ASCII)
FRAME = re.compile(
    r'native-presenter frame=(\d+) producer=(\d+) consumer=(\d+) resource=(\d+) '
    r'cursor=(\d+) readback=([01]) kind=(resource|cursor|clear) '
    r'cause=(scanout|flush|cursor|reset|disable) resource_frames=(\d+) '
    r'cursor_frames=(\d+) clear_frames=(\d+)', re.ASCII)
CONFIG = ('native-presenter capture=configured trigger=SIGUSR2 pid={pid} '
          'rgba_bytes=3686400 physical_panel_observed=false performance_measurement=false')
OPEN = ('native-presenter open native=720x1280 guest=1280x720 rotation=90 '
        'vendor=NVIDIA Corporation renderer=NVIDIA Tegra X1 (rev B) (nvgpu)/integrated '
        'cpu_upload=0 readback=0')
KINDS = {'scanout': 'resource', 'flush': 'resource', 'cursor': 'cursor',
         'reset': 'clear', 'disable': 'clear'}


def validate_presenter(rows, m, baseline):
    """Replay logged counter transitions, including clears and cursor-only swaps."""
    requested = 'native-presenter capture=requested after_frame=' + str(m['requested_after_frame'])
    completed = ('native-presenter capture=complete frame={frame} resource={resource_id} '
                 'producer={producer} consumer={consumer} files=frame.ppm,frame.json '
                 'physical_panel_observed=false performance_measurement=false').format(**m)
    captures = [row for row in rows if row.startswith('native-presenter capture=')]
    require(len(captures) == 3 and captures[0].startswith('native-presenter capture=configured ')
            and captures[1:] == [requested, completed], 'capture log markers')
    require([row for row in rows if row.startswith('native-presenter open ')] == [OPEN],
            'presenter geometry/backend')
    require(rows.index(OPEN) < rows.index(captures[0]) < rows.index(requested),
            'capture configuration order')

    frame = producer = consumer = 0
    counts = dict(resource=0, cursor=0, clear=0)
    images = {}
    armed = captured = complete = False
    proof = {'open': OPEN, 'configured': captures[0], 'requested': requested,
             'complete': completed}
    for row in rows:
        if row == requested:
            require(frame == m['requested_after_frame'], 'request frame mismatch')
            require((baseline == 0 or 'baseline' in proof) and 'pre_request_resource' in proof,
                    'no post-baseline resource before request')
            armed = True
        elif row == completed:
            require(captured, 'missing capture before completion')
            complete = True
        elif row.startswith('native-presenter import '):
            match = IMPORT.fullmatch(row)
            require(match, 'import record')
            rid, tex, width, height, fmt, flags = map(int, match.groups())
            require(0 < rid <= U32 and 0 < tex <= U32 and 0 < width <= 16384
                    and 0 < height <= 16384 and 0 < fmt <= U32 and flags <= U32,
                    'import range')
            images[rid] = (tex, width, height, row)
        elif row.startswith('native-presenter frame='):
            require(not captured or complete, 'frame before capture publication')
            match = FRAME.fullmatch(row)
            require(match, 'presenter frame record')
            n, p, c, rid, cursor, readback = map(int, match.groups()[:6])
            kind, cause = match.group(7, 8)
            require(n == frame + 1 and uint(c) and producer < p <= c and consumer <= c and
                    rid <= U32 and cursor <= U32, 'frame/producer/consumer sequence')
            frame, producer, consumer = n, p, c
            require(KINDS[cause] == kind, 'presenter cause')
            counts[kind] += 1
            require(tuple(map(int, match.group(9, 10, 11))) == tuple(counts.values()),
                    'presenter class counters')
            if kind == 'resource':
                require(rid in images, 'resource without import')
            if cause == 'reset':
                images.clear()
            if producer == baseline:
                proof['baseline'] = row
            if not armed and producer > baseline and kind == 'resource':
                proof['pre_request_resource'] = row
            # Native11 captures only the first scanout/flush after the request.
            take = armed and not captured and kind == 'resource'
            require(readback == int(take), 'unexpected readback')
            if take:
                require((n, p, c, rid, cursor, cause, counts[kind]) ==
                        tuple(m[k] for k in ('frame', 'producer', 'consumer', 'resource_id',
                                             'cursor_resource_id', 'cause', 'resource_frame')),
                        'frame/log mismatch')
                tex, width, height, proof['import'] = images[rid]
                x, y, w, h = m['crop']
                require(tex == m['texture_id'] and x + w <= width and y + h <= height,
                        'texture or crop differs from import')
                proof['capture'] = row
                captured = True
        elif not complete and row.startswith(('native-presenter error ', 'native-presenter close ',
                                              'stop=', 'fault-', 'guest-code-fingerprint ')):
            raise ValueError('failure before capture completion')
    require(complete, 'incomplete presenter sequence')
    return proof


def verified_help(serial):
    """Reproduce the guest file hash from the serial bytes through 0025."""
    data = serial[:HELP_PREFIX_BYTES]
    require(len(data) == HELP_PREFIX_BYTES and digest(data) == HELP_PREFIX_SHA,
            'physical Xorg help prefix')
    stream = data.replace(b'\r\n', b'\n')
    for name, length, seal in [('stdout', 0, digest(b'')), ('stderr', 6666, HELP_STDERR)]:
        begin = (f'G02_XORG_HELP_STREAM stream={name} bytes={length}\n'
                 f'{seal}  {GUEST_ROOT}/Xorg-help.{name}\n').encode()
        end = f'\nG02_XORG_HELP_STREAM_END stream={name}\n'.encode()
        require(stream.count(begin) == stream.count(end) == 1, 'Xorg help framing')
        body, marker, stream = stream.split(begin)[1].partition(end)
        require(marker and len(body) == length and digest(body) == seal, 'Xorg help readback')
    require(stream.startswith(b'G02_XORG_HELP_STATUS status=0 timeout_guest_seconds=60\n')
            and stream.endswith(b'G03_CARD_RC=0\nskrillex-stock-gpu# \x1b[6n'), 'help return')
    return {'prefix_bytes': len(data), 'prefix_sha256': digest(data),
            'stdout_bytes': 0, 'stderr_bytes': 6666, 'stderr_sha256': HELP_STDERR}


def guest_evidence(serial):
    """Validate a clean run or the single pinned G03 card_device continuation."""
    rows = lines(serial)

    def unique(prefix, expected=None):
        hits = [i for i, row in enumerate(rows) if row.startswith(prefix)]
        require(len(hits) == 1, 'missing or repeated ' + prefix)
        if expected is not None:
            require(rows[hits[0]] == expected, 'invalid ' + prefix)
        return hits[0]

    observed = unique('P1GPU-OBSERVED:', f'P1GPU-OBSERVED:{FIXTURE} bound=1 card=1 '
                      'advertised-virgl=1 render-node=1')
    passed = unique('P1GPU-DRIVER-PASS:', 'P1GPU-DRIVER-PASS:' + FIXTURE)
    end = unique('P1GPU-END:', 'P1GPU-END:' + FIXTURE)
    begin = unique('G02_GUEST_READINESS_BEGIN', f'G02_GUEST_READINESS_BEGIN nonce={NONCE} '
                   f'records={GUEST_ROOT}')
    require(any(row.startswith('skrillex-stock-gpu# ') for row in rows[end+1:begin]),
            'guest shell prompt')
    xorg = unique('file=/usr/lib/xorg/Xorg ', 'file=/usr/lib/xorg/Xorg bytes=2535552 '
                  'sha256=f90b527b655f1cd38311e42360e3131d6b034ddac14129427063a9f1c1c6a705')
    help_status = unique('G02_XORG_HELP_STATUS',
                         'G02_XORG_HELP_STATUS status=0 timeout_guest_seconds=60')
    ready = unique('G02_GUEST_READINESS_COMPLETE', f'G02_GUEST_READINESS_COMPLETE nonce={NONCE} '
                   f'records={GUEST_ROOT} server_started=false frame_claimed=false '
                   'original_root_writable=false')
    start = unique('G02_XORG_START_DISPATCHED', f'G02_XORG_START_DISPATCHED nonce={NONCE} '
                   f'records={X11} ready=false frame_claimed=false')
    display = unique('G02_STATUS_READY', f'G02_STATUS_READY nonce={NONCE}')
    client = unique('G02_XORG_CLIENT_DISPATCHED')
    refused = [i for i, row in enumerate(rows) if re.match(r'G0[23]_[A-Z0-9_]*REFUSED', row)]
    card = [i for i, row in enumerate(rows) if row.startswith(('G03_CARD_', 'G03_XORG_'))]
    recovery = None
    order = [observed, passed, end, begin]
    if refused or card:
        # A partial recovery must never fall back to the clean path. Check
        # bytes before normalizing terminal CRs. Never export the raw probe.
        require(len(serial) >= CARD_PREFIX_BYTES and
                digest(serial[:CARD_PREFIX_BYTES]) == CARD_PREFIX_SHA, 'card probe prefix')
        require(len(refused) == 1 and rows[refused[0]] == CARD_REFUSAL,
                'unexpected guest refusal')
        require(tuple(rows[i] for i in card) == CARD_SEQUENCE, 'card recovery markers')
        probe_begin, probe_end, resumed, rc, prepared, sealed = card
        card_path = GUEST_ROOT + '/resume-01/card.sh:'
        seal = unique(card_path, card_path + ' OK')
        order += [refused[0], probe_begin, probe_end, seal, resumed, xorg, help_status, ready,
                  rc, prepared, sealed]
        recovery = {'reason': 'card_device', 'prefix_bytes': CARD_PREFIX_BYTES,
                    'prefix_sha256': CARD_PREFIX_SHA}
    else:
        order += [xorg, help_status, ready]
    order += [start, display, client]
    require(order == sorted(order), 'guest record order')
    require(not any(row.startswith(('G02_XORG_EXIT', 'G02_XMESSAGE_EXIT'))
                    for row in rows[:client]), 'premature guest exit')
    # The echoed status command contains fragments of the marker. Only accept
    # a real, complete status block. Earlier not-ready polls are permitted.
    status = [row for row in rows if row.startswith('G02_STATUS_')]
    require(status and status[-3:] == ['G02_STATUS_BEGIN', f'G02_STATUS_READY nonce={NONCE}',
                                       'G02_STATUS_END'], 'Xorg status block')
    require(status == [row for row in rows[start+1:client] if row.startswith('G02_STATUS_')],
            'Xorg status order')
    while status:
        require(status.pop() == 'G02_STATUS_END', 'unpaired status end')
        if status and status[-1] == f'G02_STATUS_READY nonce={NONCE}':
            status.pop()
        require(status and status.pop() == 'G02_STATUS_BEGIN', 'unpaired status begin')
    match = re.fullmatch(
        rf'G02_XORG_CLIENT_DISPATCHED nonce={NONCE} display=:(0|[1-9][0-9]{{0,4}}) '
        rf'vt=([1-9][0-9]?) authenticated_xdpyinfo=0 records={X11}/clients-01 frame_claimed=false',
        rows[client])
    require(match and int(match[1]) <= 65535 and 2 <= int(match[2]) <= 63,
            'actual authenticated client dispatch')
    return {'display': int(match[1]), 'vt': int(match[2]), 'xdpyinfo_status': 0,
            'xorg_help_status': 0, 'xmessage_supervisor_dispatched': True,
            'xmessage_execution_verified': False,
            'recovery': recovery, 'markers': [rows[i] for i in order]}


def validate_g03(meta_raw, ppm, runner, serial, request, status, baseline_raw):
    require(re.fullmatch(rb'[1-9][0-9]{0,9}\n', baseline_raw), 'preclient baseline')
    baseline = int(baseline_raw)
    require(request == (f'nonce={NONCE}\npid={IDENTITY["runner_pid"]}\n'
                        f'starttime={IDENTITY["runner_starttime"]}\nsignal=SIGUSR2\n').encode(),
            'capture intent identity')
    require(status == b'0\n', 'signal status')
    rows = lines(runner)
    require(rows.count(CONFIG.format(pid=IDENTITY['runner_pid'])) == 1,
            'capture configured for G03')
    require(rows.count('profile=16 ram-mib=1536 kernel=15128968 initrd=9015808') == 1 and
            rows.count('virtio-blk mode=ro bytes=3221225472 virtio_mmio.device=512@0xf0000000:5') == 1,
            'G03 boot profile and original read-only disk')
    guest = guest_evidence(serial)
    presenter = {}
    m = validate_frame(meta_raw, ppm, runner, baseline, evidence=presenter)
    ppm_sha = digest(ppm)
    require(ppm_sha != G01_SHA, 'reused G01 frame')
    return {'frame': m, 'preclient_producer': baseline, 'guest_markers_verified': True,
            'guest': guest, 'presenter': presenter, 'ppm_sha256': ppm_sha,
            'visual_content_reviewed': False,
            'physical_panel_observed': False, 'guest_3d_acceleration_verified': False,
            'preclient_timing_independently_verified': False,
            'pixel_digest_supplied_by_presenter': False}


def manifest(data):
    return {name: {'bytes': len(raw), 'sha256': digest(raw)} for name, raw in sorted(data.items())}


def evidence_archive(files):
    """Add validated in-memory bytes only. Raw logs and HTTP headers stay local."""
    buf = io.BytesIO()
    with tarfile.open(fileobj=buf, mode='w:gz', format=tarfile.USTAR_FORMAT) as archive:
        for name, raw in sorted(files.items()):
            member = tarfile.TarInfo(name)
            member.size = len(raw)
            member.mode = 0o600
            archive.addfile(member, io.BytesIO(raw))
    return buf.getvalue()


def collect(reader_path, output):
    require(reader_path.is_file() and not reader_path.is_symlink() and
            reader_path.stat().st_size <= 65536, 'bounded reader')
    raw = reader_path.read_bytes()
    require(digest(raw) == READER_SHA, 'reader seal')
    mod = types.ModuleType('g03_capture_reader')
    mod.__file__ = str(reader_path)
    exec(compile(raw, str(reader_path), 'exec'), mod.__dict__)
    mod.BASE_URL, mod.IDENTITY, mod.OBSERVATION_SECONDS = BASE_URL, IDENTITY, 60.0
    out = output.absolute()
    require(out == out.resolve(), 'canonical output')
    old_mask = os.umask(0o077)
    try:
        out.mkdir(mode=0o700, exist_ok=False)
        return collect_once(mod, out)
    finally:
        os.umask(old_mask)


def collect_once(mod, out):
    r = mod.Reader(out, urllib.request.build_opener(urllib.request.ProxyHandler({}), mod.NoRedirect()))
    data = {}
    try:
        before = mod.identity(r, 'before')
        for name, limit in STATIC_CAPTURE.items():
            data[name], _ = r.fetch(name, limit, name)
        for name, limit in LOGS.items():
            data[name], rec = r.fetch(name, limit, name, kind='head')
            require(rec['head_length'] <= limit, 'whole log prefix exceeds bound')
        # Native11 publishes the JSON last. Require byte stability of both
        # files and the one-shot intent, without assuming an atomic snapshot.
        for name, limit in STATIC_CAPTURE.items():
            second, _ = r.fetch(name, limit, name + '.after')
            require(second == data[name], 'capture artifact changed ' + name)
        require(mod.identity(r, 'after') == before, 'stored identity changed')
        result = validate_g03(data['frame.json'], data['frame.ppm'], data['runner.log'],
                              data['serial.log'], data['capture-request.txt'],
                              data['capture-status.txt'], data['preclient-producer.txt'])
        if result['guest']['recovery']:
            result['guest']['help_readback'] = verified_help(data['serial.log'])
    finally:
        mod.save(out/'requests.json', mod.encoded(r.requests))

    # Do not enumerate the output directory. In particular, never attach
    # raw serial, runner, /proc, HTTP headers, Xauthority or unrelated files.
    export = {name: data[name] for name in STATIC_CAPTURE}
    receipt = {'schema': 'g03-capture-collection-v1', 'identity': IDENTITY,
               'validation': result, 'snapshot_atomic': False, 'live_owner_checked_here': False,
               'reader_sha256': READER_SHA, 'static_capture_reread_equal': True,
               'stored_identity_reread_equal': True, 'files': manifest(export),
               'private_source_hashes': manifest({**before, **{n: data[n] for n in LOGS}})}
    export['receipt.json'] = mod.encoded(receipt)
    archive = evidence_archive(export)
    mod.save(out/'capture-evidence.tgz', archive)
    mod.save(out/'receipt.json', export['receipt.json'])
    mod.save(out/'archive.sha256', (digest(archive) + '  capture-evidence.tgz\n').encode())
    return receipt


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--reader', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    print(json.dumps(collect(args.reader, args.output), indent=2))


if __name__ == '__main__':
    main()
