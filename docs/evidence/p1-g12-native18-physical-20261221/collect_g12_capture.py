#!/usr/bin/env python3
"""Read-only G12 collector. Keep the output directory private. Only the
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

import g12_binding as binding

READER_SHA = '3b650637d067dd8368decd64138cc674b8adfdf6eff653cb0a4d0cca5424d6b6'
NONCE = binding.NONCE
HEADER = b'P6\n720 1280\n255\n'
PIXELS = 720 * 1280 * 3
G01_SHA = '7677f26fb783deb4dac9247f684a0b6612751255e5d941892d826f23dcbe7a80'
U32 = (1 << 32) - 1
FIXTURE = 'fefe3f0326dd25d039414c1ab922d3ee'
GUEST_ROOT = '/run/p1-g02-original-xorg-01'
X11 = GUEST_ROOT + '/root/run/g02-x11-01'
HELP_STDERR = '0efe03b4ce1d1a9c30cee92d07b8c86426b88d3fcb52abeb7ad75423f8a8997b'
DEVICE_ROWS = (
    'gpu=/sys/devices/virtio-mmio-cmdline/virtio-mmio.1/virtio1',
    'block=/sys/devices/virtio-mmio-cmdline/virtio-mmio.0/virtio0',
    'block_dev=253:0', 'ro=1', 'sectors=6291456', 'card=/dev/dri/card0',
)
ELF_ROWS = (
    'file=/usr/lib/xorg/Xorg bytes=2535552 sha256=f90b527b655f1cd38311e42360e3131d6b034ddac14129427063a9f1c1c6a705',
    'file=/usr/lib/xorg/modules/drivers/modesetting_drv.so bytes=123752 sha256=134469c79c4db6fac706906878f9ee6da3404cf3d4e3fc68bf9d25cb0a7ebde7',
    'file=/usr/lib/xorg/modules/libglamoregl.so bytes=221600 sha256=404127fbf1c686b60f8218177b873fba8d110b284c7d84fd8fed5e4a1e276f39',
    'tool=/usr/bin/xmessage executable=yes bytes=23744 sha256=ca83b8076654a9022a76a598bdbb23d30f6a02963b62cddf051aefe5d4a11bc4',
    'tool=/usr/bin/xdpyinfo executable=yes bytes=39992 sha256=0d6934a0a06afe4dce863fc5f5990c4455ba8cfcb7f84359ce1c34777884a3b1',
    'tool=/usr/bin/xauth executable=yes bytes=56280 sha256=ffcb5f569bf9fce94cbf37f5d61790d463508c6122511a5f4c6e280d3633086e',
)
SEAL_ROWS = ['/p1/diag-g02/readiness.sh: OK', '/p1/diag-g02/xorg.sh: OK',
             '/p1/diag-g02/marker.sh: OK', '/run/g12/readiness.sh: OK',
             '/run/g12/xorg.sh: OK', '/p1/diag-g02/marker.sh: OK']
DISK = ('virtio-blk backend=zstd compressed-bytes=682305938 overlay-file-bytes=0 '
        'overlay-cap=0 metadata-workspace-bytes=2653264 '
        'original-sha256=32cf6249beec88a14072c836c8da97bfd145e6f7ecbd71a21310e3988010b202')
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



# Adapt the sealed parser to the virtual view and first-resource timing. Keep the boot, run
# or collection identity. Import only the pinned pure functions, leaving all
# guest, identity, network and publication logic in this module.
def _frame_checks():
    from g12_templates import pure_helpers
    names = ('validate_frame', 'validate_presenter', 'CONFIG', 'IMPORT', 'FRAME', 'OPEN', 'KINDS')
    constants = dict(HEADER=HEADER, PIXELS=PIXELS, U32=U32, require=require, pairs=pairs,
                     uint=uint, lines=lines, re=re, json=json)
    return pure_helpers('collect_g04_capture.py', names, constants)


validate_frame, validate_presenter, CONFIG, IMPORT, FRAME, OPEN, KINDS = _frame_checks()


VIEW = 'native-presenter view=hoag-virtual-v1 virtual=1280x720 flip_y=1 filter=linear-full-nearest-crop'


def decimal(s):
    """Same canonical uint64 rule as the pinned closure parser."""
    require(re.fullmatch('0|[1-9][0-9]{0,19}', s) and uint(int(s)), 'noncanonical counter')
    return int(s)


class Presenter:
    def __init__(self):
        self.images = set()
        self.frame = self.producer = self.consumer = self.imports = self.readbacks = 0
        self.count = dict(resource=0, cursor=0, clear=0)
        self.causes = dict.fromkeys(KINDS, 0)
        self.requested = self.complete = self.code = self.failure = self.pending = None
        self.failed_read = False

    def event(self, row):
        if self.failed_read:
            require(row.startswith('native-presenter frame='), 'missing failed-readback swap')
        if self.pending is not None:
            require(row.startswith(('native-presenter capture=complete ', 'native-presenter capture=failed ')),
                  'readback without publication result')
        if row.startswith('native-presenter import '):
            m = IMPORT.fullmatch(row)
            require(m, 'import')
            rid, tex, w, h, fmt, flags = map(decimal, m.groups())
            require(all(0 < n < 1<<32 for n in (rid,tex,fmt)) and flags in (0,1)
                  and 0 < w <= 16384 and 0 < h <= 16384, 'texture bounds')
            self.images.add(rid)
            self.imports += 1
        elif row.startswith('native-presenter frame='):
            m = FRAME.fullmatch(row)
            require(m, 'frame')
            n,p,c,rid,cursor,rb = map(decimal, m.groups()[:6])
            kind,cause = m.group(7,8)
            require(n == self.frame+1 and self.producer < p <= c and c >= self.consumer and
                  (not rid or rid in self.images) and (not cursor or cursor in self.images)
                  and KINDS[cause] == kind and
                  (kind != 'resource' or rid) and (kind != 'clear' or not rid), 'frame order or import')
            self.count[kind] += 1
            self.causes[cause] += 1
            require(tuple(map(decimal, m.group(9,10,11))) == tuple(self.count.values()),
                  'presentation counters')
            armed = self.requested is not None and not self.failure and self.complete is None
            require(rb == int(armed and kind == 'resource'), 'capture state')
            if self.failed_read:
                require(kind == 'resource' and not rb, 'incorrect failed-readback swap')
                self.failed_read = False
            if rb:
                self.readbacks += 1
                self.pending = (n,rid,p,c)
            if cause == 'reset':
                self.images.clear()
            self.frame, self.producer, self.consumer = n,p,c
        elif row == f'native-presenter capture=requested after_frame={self.frame}':
            require(self.requested is None and not self.failure, 'duplicate capture')
            self.requested = self.frame
        elif row.startswith('native-presenter capture=complete '):
            require(self.pending is not None and row == (
                  'native-presenter capture=complete frame={} resource={} producer={} consumer={} '
                  'files=frame.ppm,frame.json physical_panel_observed=false performance_measurement=false'
                  ).format(*self.pending), 'unmatched capture completion')
            self.complete, self.pending = self.pending, None
        else:
            match = re.fullmatch(r'native-presenter capture=failed stage=(\w+) code=([1-9][0-9]*)', row)
            require(match and not self.failure and self.complete is None, 'unexpected presenter event')
            self.failure, self.code = match[1], decimal(match[2])
            require((self.failure == 'closed_without_resource' and self.code == 125 and not self.pending)
                  or (self.failure == 'request_clock' and self.requested is None)
                  or (self.failure == 'readback_gl' and self.requested is not None and not self.pending)
                  or (self.failure in ('clock','metadata_size','write','close','publish') and self.pending),
                  'capture failure sequence')
            self.failed_read = self.failure == 'readback_gl'
            self.pending = None

    def close(self, row):
        require(not self.failed_read and (self.complete is not None or self.failure), 'capture unresolved')
        # A signal is consumed at the start of present(). A successful close
        # must then include at least that swap, even for the final reset.
        require(self.requested is None or self.frame > self.requested, 'request without swap')
        if self.complete is not None:
            outcome = 'completion_logged'
        elif self.failure == 'closed_without_resource':
            outcome = 'no_request_logged' if self.requested is None else 'request_without_resource'
        elif self.failure in ('request_clock','readback_gl'):
            outcome = self.failure + '_failed'
        else:
            outcome = 'publication_failed'
        require(row == (f'native-presenter close frames={self.frame} success=1 '
                      'resource_frames={} cursor_frames={} clear_frames={}').format(*self.count.values()),
              'presenter close')
        return dict(swaps=self.frame, resource_frames=self.count['resource'], cursor_frames=self.count['cursor'],
                    clear_frames=self.count['clear'], causes=self.causes, readbacks=self.readbacks,
                    imports=self.imports, capture_requested_after_frame=self.requested,
                    capture_request_logged=self.requested is not None,
                    capture_completion_logged=self.complete is not None, capture_failure_stage=self.failure,
                    capture_failure_code=self.code, capture_producer=self.complete[2] if self.complete else None,
                    capture_frame=self.complete[0] if self.complete else None,
                    capture_resource_id=self.complete[1] if self.complete else None,
                    capture_consumer=self.complete[3] if self.complete else None,
                    capture_outcome=outcome, capture_artifacts_verified=False)


def observation(raw, pid, baseline=None):
    """Replay either an unarmed prefix or a prefix through first-resource completion."""
    require(raw.endswith(b'\n') and b'\r' not in raw, 'select a complete runner prefix')
    rows = lines(raw)
    config = CONFIG.format(pid=pid)
    state = Presenter()
    live = closed = False
    last = 0
    accepted_count = captured_count = None
    for i, row in enumerate(rows):
        if state.pending is not None:
            require(row.startswith('native-presenter capture=complete '), 'unpublished readback')
        if not row.startswith('native-presenter'):
            continue
        require(not closed, 'presenter activity after close')
        if row == VIEW:
            require(not live and rows[i:i+2] == [VIEW, OPEN], 'virtual view')
        elif row == OPEN:
            require(not live and i and rows[i-1] == VIEW, 'open order')
        elif row == config:
            require(not live and OPEN in rows[:i], 'capture configuration')
            live = True
        else:
            require(live, 'presenter before configuration')
            if row.startswith('native-presenter close '):
                require(state.complete is not None, 'closed without capture')
                state.close(row)
                closed = True
                continue
            if row.startswith('native-presenter capture=requested '):
                require(baseline is not None and state.producer == baseline and state.frame > 0,
                        'premature request or changed baseline')
                require(i+1 < len(rows) and rows[i+1].startswith('native-presenter frame='),
                        'missing accepting swap')
                accepted_count = state.count['resource']
            resources = state.count['resource']
            state.event(row)
            require(not state.failure, 'failed capture')
            if state.count['resource'] != resources:
                last = state.producer
                if state.pending is not None:
                    captured_count = state.count['resource']
    require(live and state.producer and rows.count(VIEW) == rows.count(OPEN) == 1, 'presenter prefix')
    note = dict(frame=state.frame, producer=state.producer, last_resource_producer=last,
                resource_frames=state.count['resource'])
    if baseline is not None:
        require(state.complete and state.readbacks == 1 and accepted_count is not None and
                captured_count == accepted_count + 1 and state.complete[2] > baseline,
                'no first-resource completion')
        frame, rid, producer, consumer = state.complete
        note.update(capture_frame=frame, capture_resource_id=rid, capture_resource_frame=captured_count,
                    capture_producer=producer, capture_consumer=consumer,
                    requested_after_frame=state.requested)
    return note


def match_observation(note, frame):
    for key in ('frame', 'producer', 'consumer', 'resource_id', 'resource_frame', 'requested_after_frame'):
        expected = note[key if key == 'requested_after_frame' else 'capture_' + key]
        require(uint(expected) and uint(frame[key]) and expected == frame[key],
                'frame differs from observed readback')


def verified_help(serial):
    """Recompute both file hashes from the actual fresh guest help stream."""
    stream = serial.replace(b'\r\n', b'\n')
    for name, length, seal in [('stdout', 0, digest(b'')), ('stderr', 6666, HELP_STDERR)]:
        begin = (f'G02_XORG_HELP_STREAM stream={name} bytes={length}\n'
                 f'{seal}  {GUEST_ROOT}/Xorg-help.{name}\n').encode()
        end = f'\nG02_XORG_HELP_STREAM_END stream={name}\n'.encode()
        require(stream.count(begin) == stream.count(end) == 1, 'Xorg help framing')
        body, marker, stream = stream.split(begin)[1].partition(end)
        require(marker and len(body) == length and digest(body) == seal, 'Xorg help readback')
    require(stream.startswith(b'G02_XORG_HELP_STATUS status=0 timeout_guest_seconds=60\n'),
            'help return')
    return {'stdout_bytes': 0, 'stderr_bytes': 6666, 'stderr_sha256': HELP_STDERR}


def guest_evidence(serial):
    """Fresh G12 only. No path for a previous refusal or recovery snapshot."""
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
    device = [unique(row.partition('=')[0]+'=', row) for row in DEVICE_ROWS]
    elf = [unique(row.partition(' ')[0]+' ', row) for row in ELF_ROWS]
    streams = [i for i, line in enumerate(rows) if line.startswith('G02_XORG_HELP_STREAM')]
    require([rows[i] for i in streams] == [
        'G02_XORG_HELP_STREAM stream=stdout bytes=0',
        'G02_XORG_HELP_STREAM_END stream=stdout',
        'G02_XORG_HELP_STREAM stream=stderr bytes=6666',
        'G02_XORG_HELP_STREAM_END stream=stderr'], 'help stream order')
    help_status = unique('G02_XORG_HELP_STATUS',
                         'G02_XORG_HELP_STATUS status=0 timeout_guest_seconds=60')
    ready = unique('G02_GUEST_READINESS_COMPLETE', f'G02_GUEST_READINESS_COMPLETE nonce={NONCE} '
                   f'records={GUEST_ROOT} server_started=false frame_claimed=false '
                   'original_root_writable=false')
    start = unique('G02_XORG_START_DISPATCHED', f'G02_XORG_START_DISPATCHED nonce={NONCE} '
                   f'records={X11} ready=false frame_claimed=false')
    display = unique('G02_STATUS_READY', f'G02_STATUS_READY nonce={NONCE}')
    client = unique('G02_XORG_CLIENT_DISPATCHED')
    require(not any(re.match(r'(?:G0[23456789]|G10|G11|G12)_[A-Z0-9_]*REFUSED', row) or
                    row.startswith(('G03_', 'G04_', 'G05_', 'G06_', 'G07_', 'G08_', 'G09_', 'G10_', 'G11_', '/run/g11/', '/run/g10/', '/run/g09/', '/run/g08/', '/run/g07/',
                                    '/run/g03/', '/run/g04/', '/run/g05/', '/run/g06/')) or
                    any(n in row for n in binding.STALE_NONCES) for row in rows), 'guest refusal or stale recovery')
    sealed = unique('G12_XORG_', 'G12_XORG_SEALED')
    order = [observed, passed, end, begin, *device, *elf, *streams, help_status,
             ready, sealed, start, display, client]
    # The guest checks both manifests once on start and once on clients.
    # Only complete records from sha256sum count, never an echoed command.
    def seals(rows):
        return [r for r in rows if r.startswith(('/p1/diag-g02/', '/run/g12/'))]
    require(seals(rows) == SEAL_ROWS*2 and seals(rows[sealed+1:start]) == SEAL_ROWS,
            'guest manifest checks')
    require(order == sorted(order), 'guest record order')
    require(not any(row.startswith(('G02_XORG_EXIT', 'G02_XMESSAGE_EXIT'))
                    for row in rows[:client]), 'premature guest exit')
    # The echoed status command contains fragments of the marker. Only accept
    # a real, complete status block. Earlier not-ready polls are permitted.
    indices = [i for i, row in enumerate(rows) if row.startswith('G02_STATUS_')]
    require(len(indices) >= 3 and start < indices[0] and indices[-1] < client, 'Xorg status order')
    pending = ['G02_STATUS_BEGIN', 'G02_STATUS_END']
    final = ['G02_STATUS_BEGIN', f'G02_STATUS_READY nonce={NONCE}', 'G02_STATUS_END']
    require([rows[i] for i in indices] == pending*((len(indices)-3)//2) + final,
            'incomplete, duplicate or stale status')
    require(seals(rows[indices[-1]+1:client]) == SEAL_ROWS, 'client manifest before status end')
    match = re.fullmatch(
        rf'G02_XORG_CLIENT_DISPATCHED nonce={NONCE} display=:(0|[1-9][0-9]{{0,4}}) '
        rf'vt=([1-9][0-9]?) authenticated_xdpyinfo=0 records={X11}/clients-01 frame_claimed=false',
        rows[client])
    require(match and int(match[1]) <= 65535 and 2 <= int(match[2]) <= 63,
            'actual authenticated client dispatch')
    return {'display': int(match[1]), 'vt': int(match[2]), 'xdpyinfo_status': 0,
            'xorg_help_status': 0, 'xmessage_supervisor_dispatched': True,
            'xmessage_execution_verified': False,
            'help_readback': verified_help(serial),
            'guest_manifest_checks': 2, 'markers': [rows[i] for i in order]}


def validate_g12(meta_raw, ppm, runner, serial, request, status, baseline_raw, pins):
    pins = binding.checked(pins)
    require(re.fullmatch(rb'[1-9][0-9]{0,9}\n', baseline_raw), 'preclient baseline')
    baseline = int(baseline_raw)
    require(request == binding.intent(pins), 'capture intent identity and binding')
    require(status == b'0\n', 'signal status')
    rows = lines(runner)
    require(rows.count(CONFIG.format(pid=pins['runner_pid'])) == 1,
            'capture configured for G12')
    require(not any(r.startswith('profile=') for r in rows), 'foreign memory layout')
    for value in ('hosted-layout=installed1280 installer-capable=0 ram-mib=1280 mapped=1342177280 e820-ram=1341784064 kernel=15128968 initrd=9015808 initrd-at=4fb66000',
                  'virtio-blk mode=ro bytes=3221225472 virtio_mmio.device=512@0xf0000000:5',
                  DISK):
        prefix = value.partition('=')[0]+'='
        require([r for r in rows if r.startswith(prefix)] == [value],
                'G12 boot profile and original read-only disk')
    guest = guest_evidence(serial)
    presenter = {}
    m = validate_frame(meta_raw, ppm, runner, baseline, evidence=presenter)
    note = observation(runner, pins['runner_pid'], baseline)
    match_observation(note, m)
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


def check_publication(raw, files):
    """Compare the five independent digest records from the successful export."""
    root = binding.SAMPLE.rsplit('/', 1)[0]+'/live-http-01/'
    expected = [digest(files[name])+'  '+root+name for name in STATIC_CAPTURE]
    require(lines(raw) == expected + ['G12_EXPORT_LINKED_5'] and raw.endswith(b'\n'),
            'publication digest mismatch')


def collect(reader_path, output, pins, publication=None):
    pins = binding.checked(pins)
    require(reader_path.is_file() and not reader_path.is_symlink() and
            reader_path.stat().st_size <= 65536, 'bounded reader')
    raw = reader_path.read_bytes()
    require(digest(raw) == READER_SHA, 'reader seal')
    mod = types.ModuleType('g12_capture_reader')
    mod.__file__ = str(reader_path)
    exec(compile(raw, str(reader_path), 'exec'), mod.__dict__)
    mod.BASE_URL = 'http://172.31.0.2:'+str(pins['http_port'])
    mod.IDENTITY = {k: pins[k] for k in binding.IDENTITY}
    mod.OBSERVATION_SECONDS = 60.0
    out = output.absolute()
    require(out == out.resolve(), 'canonical output')
    old_mask = os.umask(0o077)
    try:
        out.mkdir(mode=0o700, exist_ok=False)
        return collect_once(mod, out, pins, publication)
    finally:
        os.umask(old_mask)


def collect_once(mod, out, pins, publication):
    r = mod.Reader(out, urllib.request.build_opener(urllib.request.ProxyHandler({}), mod.NoRedirect()))
    data = {}
    try:
        before = mod.identity(r, 'before')
        for name, limit in STATIC_CAPTURE.items():
            data[name], _ = r.fetch(name, limit, name)
        for name, limit in LOGS.items():
            data[name], rec = r.fetch(name, limit, name, kind='head')
            require(rec['head_length'] <= limit, 'whole log prefix exceeds bound')
        # Native18 publishes the JSON last. Require byte stability of both
        # files and the one-shot intent, without assuming an atomic snapshot.
        for name, limit in STATIC_CAPTURE.items():
            second, _ = r.fetch(name, limit, name + '.after')
            require(second == data[name], 'capture artifact changed ' + name)
        require(mod.identity(r, 'after') == before, 'stored identity changed')
        result = validate_g12(data['frame.json'], data['frame.ppm'], data['runner.log'],
                              data['serial.log'], data['capture-request.txt'],
                              data['capture-status.txt'], data['preclient-producer.txt'], pins)
        if publication is not None:
            check_publication(publication, data)
    finally:
        mod.save(out/'requests.json', mod.encoded(r.requests))

    # Do not enumerate the output directory. In particular, never attach
    # raw serial, runner, /proc, HTTP headers, Xauthority or unrelated files.
    export = {name: data[name] for name in STATIC_CAPTURE}
    receipt = {'schema': 'g12-capture-collection-v1', 'identity': mod.IDENTITY,
               'binding': pins, 'binding_sha256': binding.binding_sha(pins),
               'sample': binding.SAMPLE, 'runtime': binding.RUNTIME,
               'publication_hashes_checked': publication is not None,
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
    parser.add_argument('--pins', type=Path, required=True)
    parser.add_argument('--publication', type=Path, help='Five digest lines plus G12_EXPORT_LINKED_5')
    args = parser.parse_args()
    published = None
    if args.publication is not None:
        require(args.publication.is_file() and not args.publication.is_symlink() and
                args.publication.stat().st_size <= 4096, 'bounded publication')
        published = args.publication.read_bytes()
    print(json.dumps(collect(args.reader, args.output, binding.load(args.pins), published), indent=2))


if __name__ == '__main__':
    main()
