#!/usr/bin/env python3
"""Read-only G06 collector. Keep the output directory private. Only the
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

import g06_binding as binding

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
             '/p1/diag-g02/marker.sh: OK', '/run/g06/readiness.sh: OK',
             '/run/g06/xorg.sh: OK', '/p1/diag-g02/marker.sh: OK']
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



# The earlier frame schema and presenter transition checks have no boot, run
# or collection identity. Import only the pinned pure functions, leaving all
# guest, identity, network and publication logic in this module.
def _frame_checks():
    from g06_templates import pure_helpers
    names = ('validate_frame', 'validate_presenter', 'CONFIG', 'IMPORT', 'FRAME', 'OPEN', 'KINDS')
    constants = dict(HEADER=HEADER, PIXELS=PIXELS, U32=U32, require=require, pairs=pairs,
                     uint=uint, lines=lines, re=re, json=json)
    return pure_helpers('collect_g04_capture.py', names, constants)[:3]


validate_frame, validate_presenter, CONFIG = _frame_checks()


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
    """Fresh G06 only. No path for a previous refusal or recovery snapshot."""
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
    require(not any(re.match(r'G0[23456]_[A-Z0-9_]*REFUSED', row) or
                    row.startswith(('G03_', 'G04_', 'G05_', '/run/g03/', '/run/g04/', '/run/g05/')) or
                    binding.PREVIOUS_NONCE in row or '01a2919ac856721f83df2f18f8c90e9c' in row for row in rows), 'guest refusal or stale recovery')
    sealed = unique('G06_XORG_', 'G06_XORG_SEALED')
    order = [observed, passed, end, begin, *device, *elf, *streams, help_status,
             ready, sealed, start, display, client]
    # The guest checks both manifests once on start and once on clients.
    # Only complete records from sha256sum count, never an echoed command.
    def seals(rows):
        return [r for r in rows if r.startswith(('/p1/diag-g02/', '/run/g06/'))]
    require(seals(rows) == SEAL_ROWS*2 and seals(rows[sealed+1:start]) == SEAL_ROWS and
            seals(rows[display+1:client]) == SEAL_ROWS, 'guest manifest checks')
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
            'help_readback': verified_help(serial),
            'guest_manifest_checks': 2, 'markers': [rows[i] for i in order]}


def validate_g06(meta_raw, ppm, runner, serial, request, status, baseline_raw, pins):
    pins = binding.checked(pins)
    require(re.fullmatch(rb'[1-9][0-9]{0,9}\n', baseline_raw), 'preclient baseline')
    baseline = int(baseline_raw)
    require(request == binding.intent(pins), 'capture intent identity and binding')
    require(status == b'0\n', 'signal status')
    rows = lines(runner)
    require(rows.count(CONFIG.format(pid=pins['runner_pid'])) == 1,
            'capture configured for G06')
    require(not any(r.startswith('profile=') for r in rows), 'foreign memory layout')
    for value in ('hosted-layout=installed1280 installer-capable=0 ram-mib=1280 mapped=1342177280 e820-ram=1341784064 kernel=15128968 initrd=9015808 initrd-at=4fb66000',
                  'virtio-blk mode=ro bytes=3221225472 virtio_mmio.device=512@0xf0000000:5',
                  DISK):
        prefix = value.partition('=')[0]+'='
        require([r for r in rows if r.startswith(prefix)] == [value],
                'G06 boot profile and original read-only disk')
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


def check_publication(raw, files):
    """Compare the five independent digest records from the successful export."""
    root = binding.SAMPLE.rsplit('/', 1)[0]+'/live-http-01/'
    expected = [digest(files[name])+'  '+root+name for name in STATIC_CAPTURE]
    require(lines(raw) == expected + ['G06_EXPORT_LINKED_5'] and raw.endswith(b'\n'),
            'publication digest mismatch')


def collect(reader_path, output, pins, publication=None):
    pins = binding.checked(pins)
    require(reader_path.is_file() and not reader_path.is_symlink() and
            reader_path.stat().st_size <= 65536, 'bounded reader')
    raw = reader_path.read_bytes()
    require(digest(raw) == READER_SHA, 'reader seal')
    mod = types.ModuleType('g06_capture_reader')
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
        # Native14 publishes the JSON last. Require byte stability of both
        # files and the one-shot intent, without assuming an atomic snapshot.
        for name, limit in STATIC_CAPTURE.items():
            second, _ = r.fetch(name, limit, name + '.after')
            require(second == data[name], 'capture artifact changed ' + name)
        require(mod.identity(r, 'after') == before, 'stored identity changed')
        result = validate_g06(data['frame.json'], data['frame.ppm'], data['runner.log'],
                              data['serial.log'], data['capture-request.txt'],
                              data['capture-status.txt'], data['preclient-producer.txt'], pins)
        if publication is not None:
            check_publication(publication, data)
    finally:
        mod.save(out/'requests.json', mod.encoded(r.requests))

    # Do not enumerate the output directory. In particular, never attach
    # raw serial, runner, /proc, HTTP headers, Xauthority or unrelated files.
    export = {name: data[name] for name in STATIC_CAPTURE}
    receipt = {'schema': 'g06-capture-collection-v1', 'identity': mod.IDENTITY,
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
    parser.add_argument('--publication', type=Path, help='Five digest lines plus G06_EXPORT_LINKED_5')
    args = parser.parse_args()
    published = None
    if args.publication is not None:
        require(args.publication.is_file() and not args.publication.is_symlink() and
                args.publication.stat().st_size <= 4096, 'bounded publication')
        published = args.publication.read_bytes()
    print(json.dumps(collect(args.reader, args.output, binding.load(args.pins), published), indent=2))


if __name__ == '__main__':
    main()
