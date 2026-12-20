#!/usr/bin/env python3
"""Read archived Linux Direct16 statistics. No acquisition or live operations."""
import argparse
from datetime import datetime
import hashlib
import io
import json
from pathlib import Path
import re
import sys
import uuid

U64 = (1 << 64) - 1
SLICE = 8192
MAX_BYTES = 64 << 20
LEGACY = {
    '998ab0ae0b6114ffab5d679d74b130df420ebb5697c20d87a19a94f915198ab5',  # Native11
    '25eb13ebdb1fb9d1b8c5edf0354fa2d91f90280a6c13e079b2e5b877ec9e8353',  # Native12
}
FIXED = ('lookups hit_prefix hit_full misses miss_empty miss_pc miss_span miss_budget '
         'miss_system miss_bytes prefix_skip_key prefix_skip_tail prefix_probes prefix_matches '
         'prefix_short prefix_changed full_fetches full_fetch_short fetch_ad_commits fetch_ad_retries '
         'lift_attempts lift_failures emit_attempts emit_success emit_failures emitter_calls '
         'overflow_retries overflow_executions').split()
RUNTIME = ('final mode elapsed-ns clock-valid retired calls rip results native-blocks cache-hits '
           'counter-overflow status accounting-fault').split()
PROGRESS = 'retired calls rip'.split()
KEYS = 'version final retired calls'.split()
GPU = 'completed nonempty payload-bytes resets'.split()
GAUGES = 'shadow-bytes sg-bytes total-bytes'.split()
PEAKS = ('peak-shadow-bytes peak-sg-bytes peak-total-bytes peak-requested-bytes '
         'max-control-bytes max-attach-bytes max-shadow-request max-sg-request').split()
REASONS = ('invalid command-limit request-oom entry-limit resource-limit total-limit '
           'sg-oom shadow-oom backend finish quarantine').split()
REJECTS = ['reject-' + k for k in REASONS]
BACKING_TOTALS = PEAKS + ['attempts', 'completed', 'resets'] + REJECTS
BACKING = KEYS + GAUGES + BACKING_TOTALS + ['last-rejection', 'quarantined', 'backend-error', 'overflow']
SG_LIMIT = 33554432
BACKING_V2 = BACKING[:-4] + ['reject-sg-limit', 'sg-limit-bytes'] + BACKING[-4:]
RENDERER = 'NVIDIA Tegra X1 (rev B) (nvgpu)/integrated'
OPEN = ('native-presenter open native=720x1280 guest=1280x720 rotation=90 '
        'vendor=NVIDIA Corporation renderer=' + RENDERER + ' cpu_upload=0 readback=0')
CAPTURE = ('native-presenter capture=configured trigger=SIGUSR2 pid={} rgba_bytes=3686400 '
           'physical_panel_observed=false performance_measurement=false')
ATTACH = ('gpu-virgl api=gl egl-device=0 software-test=0 software-renderer=0 borrowed-display=1 '
          'connected-scanouts=1 capsets=2 virtio_mmio.device=512@0xf0003000:9')
GPU_ID = [('borrowed_egl_version', '1.5'),
          ('borrowed_egl_device_extensions', 'EGL_NV_device_cuda EGL_EXT_device_drm'),
          ('egl_vendor', 'NVIDIA'), ('egl_display_extensions', None),
          ('gl_vendor', 'NVIDIA Corporation'), ('gl_renderer', RENDERER),
          ('gl_version', '4.6.0 NVIDIA 32.3.1'), ('glsl_version', '4.60 NVIDIA')]
CONTEXT = re.compile(r'\{"host_gpu":"context_create","major":[1-4],"minor":[0-6],'
                     r'"shared":(?:true|false),"compat":(?:true|false),"success":true,"egl_error":12288\}')
# Only these auxiliary records may occur after startup. They imply no frame qualification.
AUX = re.compile(
    r'native syncs=[1-9][0-9]{0,19} last_size=[1-9][0-9]{0,8}|'
    r'native-presenter import resource=\d+ texture=\d+ size=\d+x\d+ format=\d+ flags=\d+|'
    r'native-presenter frame=\d+ producer=\d+ consumer=\d+ resource=\d+ cursor=\d+ readback=[01] '
    r'(?:kind=resource cause=(?:scanout|flush)|kind=cursor cause=cursor|kind=clear cause=(?:reset|disable)) '
    r'resource_frames=\d+ cursor_frames=\d+ clear_frames=\d+|'
    r'native-presenter capture=requested after_frame=\d+|'
    r'native-presenter capture=complete frame=\d+ resource=\d+ producer=\d+ consumer=\d+ '
    r'files=frame\.ppm,frame\.json physical_panel_observed=false performance_measurement=false')
NO_CLAIMS = dict(physical_source_authenticated=False, live_process_observed_by_checker=False,
                 application_attributed=False, draw_proved=False, visible_frame_proved=False,
                 hardware_execution_proved=False, guest_session_verified=False)


class SgLimitRefused(ValueError):
    """A checked v2 history contains a quota refusal, even if a later request succeeded."""


def need(ok, reason):
    if not ok:
        raise ValueError(reason)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def pin(s):
    need(type(s) is str and re.fullmatch('[a-f0-9]{64}', s) and
         len(set(s)) > 1 and s != sha(b''), 'invalid SHA-256')


def integer(n, low=1, high=U64):
    need(type(n) is int and low <= n <= high, 'integer or range')


def decimal(s):
    need(re.fullmatch('0|[1-9][0-9]{0,19}', s) and int(s) <= U64, 'noncanonical counter')
    return int(s)


def keys(d, fields):
    need(type(d) is dict and set(d) == set(fields.split()), 'record fields')


def unique(pairs):
    d = dict(pairs)
    need(len(d) == len(pairs), 'duplicate JSON key')
    return d


def parse(data):
    return json.loads(data.decode('ascii'), object_pairs_hook=unique)


def read(path, size, digest):
    pin(digest)
    need(not path.is_symlink() and path.is_file() and 0 < path.stat().st_size <= size, 'archive file')
    with path.open('rb') as f:
        data = f.read(size + 1)
    need(0 < len(data) <= size and sha(data) == digest, 'file digest')
    return data


def identity(i, binary):
    keys(i, 'host_boot_id guest_boot_id host_pid host_start_ticks start_utc binary_sha256 '
            'argv_nul_sha256 runner_dev runner_ino')
    for k in ('host_pid', 'host_start_ticks', 'runner_dev', 'runner_ino'):
        integer(i[k], 2 if k == 'host_pid' else 1, 4194303 if k == 'host_pid' else U64)
    for k in ('host_boot_id', 'guest_boot_id'):
        need(type(i[k]) is str and str(uuid.UUID(i[k])) == i[k] and uuid.UUID(i[k]).int, 'boot UUID')
    need(i['host_boot_id'] != i['guest_boot_id'], 'guest/host UUID collision')
    t = i['start_utc']
    need(type(t) is str and datetime.strptime(t, '%Y-%m-%dT%H:%M:%SZ').strftime(
        '%Y-%m-%dT%H:%M:%SZ') == t, 'UTC')
    pin(binary)
    pin(i['argv_nul_sha256'])
    need(i['binary_sha256'] == binary and binary not in LEGACY and
         binary != i['argv_nul_sha256'], 'unreviewed or uninstrumented binary')


def live(boundary, expected, binary):
    keys(boundary, 'before after prefix_bytes prefix_sha256')
    for k in ('before', 'after'):
        e = boundary[k]
        keys(e, 'identity state proc_state raw_status end_utc monotonic_ns runner_bytes')
        identity(e['identity'], binary)
        need(e['identity'] == expected, 'owner or log changed')
        need(e['state'] == 'LIVE' and e['proc_state'] in ('R', 'S') and
             e['raw_status'] is None and e['end_utc'] is None, 'non-LIVE boundary')
        integer(e['monotonic_ns'])
        integer(e['runner_bytes'], 1, MAX_BYTES)
    integer(boundary['prefix_bytes'], 1, MAX_BYTES)
    need(boundary['before']['runner_bytes'] <= boundary['prefix_bytes'] <=
         boundary['after']['runner_bytes'], 'stale or cropped prefix')
    pin(boundary['prefix_sha256'])
    need(boundary['before']['monotonic_ns'] < boundary['after']['monotonic_ns'], 'observation order')


def arguments(data):
    need(data.endswith(b'\0') and all(b and re.fullmatch(rb'[ -~]+', b)
         for b in data[:-1].split(b'\0')), 'argv encoding')
    a = data[:-1].decode('ascii').split('\0')
    need(len(a) > 10 and a[0].endswith('/ld-linux-aarch64.so.1') and
         a[1:3] == ['--inhibit-cache', '--library-path'] and a[4].endswith('/linux_direct16') and
         a[7] == '1536' and a[9] == 'native', 'launcher profile')
    budget = decimal(a[8])
    options = dict()
    inputs = []
    args = iter(a[10:])
    for word in args:
        if word == '--input-evdev':
            device = next(args, '')
            need(re.fullmatch(r'/dev/input/event(?:0|[1-9][0-9]{0,2})', device)
                 and len(inputs) < 2 and device not in inputs, 'input device argument')
            inputs.append(device)
            continue
        name, sep, value = word.partition('=')
        need(name not in options and name.startswith('--') and bool(sep) == bool(value), 'argv option')
        options[name] = value
    expected = dict.fromkeys(('--graphics-boot-budget --profile16 --rtc-host --native-kernel-zstd '
                              '--rng-seed-host --runtime-stats').split(), '')
    expected.update({'--gpu-virgl': 'gl', '--gpu-output': '720x1280:90'})
    optional = set(('--progress --max-calls --serial-stdin --code-fingerprint --cmdline --disk-zstd '
                    '--disk-cow --disk-cow-limit-mib --net-user').split())
    need(expected.items() <= options.items() and not set(options) - expected.keys() - optional,
         'GPU or statistics options')
    step = decimal(options.get('--progress', ''))
    calls = decimal(options.get('--max-calls', ''))
    need(options.get('--disk-zstd', '').startswith('/') and
         all(not options.get(k) for k in ('--serial-stdin', '--code-fingerprint', '--net-user')) and
         ('--disk-cow' in options) == ('--disk-cow-limit-mib' in options), 'disk or switch')
    if '--disk-cow' in options:
        need(options['--disk-cow'].startswith('/') and decimal(options['--disk-cow-limit-mib']), 'overlay')
    need(SLICE <= step < budget <= 12000000000 and 0 < calls <= 1650000, 'progress bounds')
    return step, budget, calls, '--disk-cow' in options, '--net-user' in options, inputs


def fields(row, tag, names):
    words = row.split(' ')
    need(len(words) == 1 + len(names) and words[0] == tag, 'missing or nonadjacent ' + tag)
    result = {}
    for name, token in zip(names, words[1:]):
        key, sep, value = token.partition('=')
        need(sep and key == name, 'missing, reordered or duplicate ' + tag + ' field')
        if name == 'rip':
            need(re.fullmatch('[0-9a-f]{16}', value), 'RIP')
            result[key] = value
        elif name == 'mode':
            need(value == 'native', 'mode')
            result[key] = value
        elif tag == 'gpu-backing-stats' and name == 'last-rejection':
            need(value == 'none' or value in REASONS or (names == BACKING_V2 and value == 'sg-limit'),
                 'backing rejection code')
            result[key] = value
        else:
            result[key] = decimal(value)
    return result


def delta(row, old, names):
    d = {k: row[k] - old.get(k, 0) for k in names}
    need(min(d.values()) >= 0, 'counter rollback')
    return d


def fixed(v):
    need(v['lookups'] == v['hit_prefix'] + v['hit_full'] + v['misses'] and
         v['misses'] == sum(v[k] for k in FIXED[4:10]) and
         v['prefix_probes'] == v['prefix_matches'] + v['prefix_short'] + v['prefix_changed'] and
         v['emit_attempts'] == v['emit_success'] + v['emit_failures'] and
         v['emitter_calls'] == v['emit_attempts'] + v['overflow_retries'], 'fixed-cache partition')
    for a, b in [('overflow_executions', 'overflow_retries'), ('lift_failures', 'lift_attempts'),
                 ('full_fetch_short', 'full_fetches'), ('fetch_ad_retries', 'fetch_ad_commits')]:
        need(v[a] <= v[b], 'fixed-cache bound')


def submits(d):
    n, size = d['nonempty'], d['payload-bytes']
    need(n <= d['completed'] and 4*n <= size <= ((1 << 20) - 32)*n and size % 4 == 0,
         'impossible submission delta')


def backing_row(line, old, sample, previous, *, v2=False):
    """The fifth record describes allocations and ATTACH_BACKING, independently of SUBMIT_3D."""
    b = fields(line, 'gpu-backing-stats', BACKING_V2 if v2 else BACKING)
    need(b['version'] == (2 if v2 else 1) and
         all(b[k] == sample[k] for k in ('final', 'retired', 'calls', 'resets')),
         'backing identity or reset count')
    need(not any(b[k] for k in ('overflow', 'quarantined', 'backend-error', 'reject-backend',
                                 'reject-finish', 'reject-quarantine')), 'backing overflow or backend failure')
    extra = ['reject-sg-limit'] if v2 else []
    d = delta(b, old, BACKING_TOTALS + extra)
    rejected = sum(d[k] for k in REJECTS + extra)
    need(d['attempts'] == d['completed'] + rejected, 'backing partition')
    last = b['last-rejection']
    if rejected:
        need(d.get('reject-' + last, 0) > 0, 'last backing rejection did not occur')
    else:
        need(last == old.get('last-rejection', 'none'), 'backing rejection history changed')
    # AArch64: a BackingEntry occupies 16 bytes. One pending SG array can
    # belong to a resource slot with no current allocation. Peaks may differ
    # in time and a failed allocator request only raises the requested peak.
    shadow, sg, total = (b[k] for k in GAUGES)
    ps, pg, pt, pr, control, declared, ms, mg = (b[k] for k in PEAKS)
    n = min(b['attempts'], 1024)
    need(total == shadow + sg and bool(sg) == bool(shadow) and sg // 16 <= shadow and
         sg % 16 == pg % 16 == mg % 16 == 0, 'backing gauges')
    need(shadow <= ps <= min(n * ms, 256 << 20) and sg <= pg <= n * mg and
         max(total, ps + 16 if ps else 0, pg) <= pt <= ps + pg and max(pt, mg, ms + 16 if ms else 0) <= pr <=
         min(pt + max(ms, mg), (256 << 20) + n * mg), 'backing peaks')
    need(ms <= min(declared, 64 << 20) and mg <= 16384 * 16 and (not mg or control >= 32 + mg)
         and (not ms or pg >= 16) and (not b['completed'] or ps > 0), 'backing allocation bounds')
    # The control maximum includes rejected input. The declaration may
    # exceed either quota, even without any shadow allocation attempt.
    count = min(16384, max(0, control - 32) // 16)
    if v2:
        need(b['sg-limit-bytes'] == SG_LIMIT and pg <= SG_LIMIT and pr <= (256 << 20) + SG_LIMIT,
             'SG quota or peak')
        # A refused array was never requested from the allocator. Its size
        # is bounded by the control input, not by max-sg-request.
        if d['reject-sg-limit']:
            live_bound = min(pg, 16 * ps, old.get('sg-bytes', 0) + d['completed'] * mg)
            need(live_bound + count * 16 > SG_LIMIT, 'impossible SG quota refusal')
            early = ('reject-sg-limit', 'reject-command-limit', 'reject-request-oom', 'reject-entry-limit')
            if d['attempts'] == sum(d[k] for k in early):
                need(not any(d[k] for k in PEAKS if k not in ('max-control-bytes', 'max-attach-bytes')),
                     'allocation peak on SG refusal')
    need(declared <= count * 0xffffffff and (not declared or b['attempts']) and
         (not b['attempts'] or control >= 24) and (not control or 24 <= control <= 256 * 0xffffffff)
         and (not b['reject-command-limit'] or control > 1 << 20)
         and (not b['reject-entry-limit'] or control >= 32)
         and (not b['reject-resource-limit'] or (pg and declared > 64 << 20))
         and (not b['reject-total-limit'] or (pg and ps + min(declared, 64 << 20) > 256 << 20)),
         'backing control or quota')
    need((not b['reject-sg-oom'] or mg) and (not b['reject-shadow-oom'] or ms)
         and (not d['max-sg-request'] or mg <= pg or d['reject-sg-oom'])
         and (not d['max-shadow-request'] or ms <= ps or d['reject-shadow-oom'])
         and (not d['peak-requested-bytes'] or pr == pt or d['reject-sg-oom'] or d['reject-shadow-oom']),
         'allocation failure evidence')
    if not d['attempts']:
        need(not any(d[k] for k in PEAKS if k != 'max-control-bytes'), 'peak without attachment attempt')
    if not d['completed']:
        need((shadow == old.get('shadow-bytes', 0) and sg == old.get('sg-bytes', 0)) or
             (shadow < old.get('shadow-bytes', 0) and sg < old.get('sg-bytes', 0)),
             'live allocation without completion')
    # Only successful attachments survive in a healthy device. After reset
    # anything still live must have been attached since the previous sample.
    for k, limit in [('shadow-bytes', ms), ('sg-bytes', mg)]:
        carry = 0 if d['resets'] else old.get(k, 0)
        need(b[k] <= carry + d['completed'] * limit, 'retained backing bound')
    change = delta(sample, previous, GPU)
    # A successful SUBMIT_3D requires an earlier 96-byte CTX_CREATE.
    need((not sample['completed'] or control >= 96) and
         change['payload-bytes'] <= change['nonempty'] * (control - 32), 'submit exceeds control maximum')
    return b


def group(rows, old, config):
    p = fields(rows[0], 'progress', PROGRESS)
    r = fields(rows[1], 'runtime-stats', RUNTIME)
    f = fields(rows[2], 'fixed-cache-stats', KEYS + FIXED + ['overflow'])
    g = fields(rows[3], 'gpu-submit-stats', KEYS + GPU + ['overflow'])
    need(p.items() <= r.items() and all(r[k] == f[k] == g[k] for k in KEYS[1:]), 'sample join')
    need(f['version'] == 2 and g['version'] == 1 and r['clock-valid'] == 1 and
         r['final'] == r['counter-overflow'] == f['overflow'] == g['overflow'] ==
         r['accounting-fault'] == 0 and r['results'] == r['calls'] and r['status'] in (6, 12),
         'non-LIVE, clock, accounting, status or version')
    step, budget, limit = config
    v = {**r, **{k: f[k] for k in FIXED}, **{k: g[k] for k in GPU}}
    d = delta(v, old, ['elapsed-ns', 'retired', 'calls', 'native-blocks', 'cache-hits'] + FIXED + GPU)
    need(step <= d['retired'] < step + SLICE and d['retired'] <= SLICE*d['calls'] and
         d['elapsed-ns'] and r['retired'] < budget and r['calls'] < limit, 'gap, clock or budget')
    fixed(d)
    submits(d)
    return v


def backend(lines, pid):
    """Validate the presenter and the distinct borrowed-EGL renderer records."""
    pos = 0

    def take():
        nonlocal pos
        need(pos < len(lines), 'GPU startup incomplete')
        pos += 1
        return lines[pos-1]

    need(take() == OPEN, 'presenter geometry or backend')
    if pos < len(lines) and lines[pos].startswith('native-presenter capture='):
        need(take() == CAPTURE.format(pid), 'capture PID')
    for name, value in GPU_ID:
        line = take()
        if value is None:
            need(re.fullmatch(r'\{"host_gpu":"egl_display_extensions","value":"[A-Za-z0-9_ ]+"\}', line)
                 and 'EGL_MESA_device_software' not in line, 'EGL extensions')
        else:
            need(line == '{"host_gpu":"' + name + '","value":"' + value + '"}', 'host GPU identity')
    start = pos
    while pos < len(lines) and CONTEXT.fullmatch(lines[pos]):
        pos += 1
    need(pos > start and take() == ATTACH and pos == len(lines), 'context or VirGL attach')


def input_records(lines, paths):
    """Validate metadata for the optional console controls without returning any identifiers."""
    need(len(lines) == len(paths) * 2, 'input record count')
    for i, path in enumerate(paths):
        data = parse(lines[i*2].encode('ascii'))
        keys(data, 'event index path_hex name_hex serial_hex bustype vendor product version properties events abs')
        integer(data['index'], 0, 1)
        need(data['event'] == 'input_native_capabilities' and data['index'] == i
             and data['path_hex'] == path.encode('ascii').hex(), 'input metadata identity')
        for field in ('bustype', 'vendor', 'product', 'version'):
            integer(data[field], 0, 65535)
        need(type(data['events']) is dict and type(data['abs']) is list, 'input capabilities')
        for field in data['events']:
            integer(decimal(field), 0, 31)
        for value in (data['name_hex'], data['serial_hex'], data['properties'], *data['events'].values()):
            need(type(value) is str and re.fullmatch(r'(?:[0-9a-f]{2}){0,128}', value), 'input encoding')
        previous = -1
        for axis in data['abs']:
            keys(axis, 'code min max fuzz flat resolution')
            integer(axis['code'], previous + 1, 63)
            previous = axis['code']
            for value in axis.values():
                integer(value, -(1 << 31), (1 << 31) - 1)
        need(lines[i*2+1] == f'input-evdev index={i} device-id=18 mmio=f000{4+i}000 irq={10+i}',
             'input MMIO metadata')


def startup(lines, pid, config):
    _, budget, calls, writable, network, inputs = config
    need(lines and lines[0] == ('graphics-boot-budget retired-limit=12000000000 call-limit=1650000 '
         f'requested={budget} max-calls={calls}'), 'graphics budget')
    head = [
        r'native-kernel-zstd library=[0-9.]+ bzimage-bytes=\d+ bzimage-sha256=[a-f0-9]{64}',
        r'native-kernel-zstd payload-offset=\d+ payload-bytes=\d+ payload-sha256=[a-f0-9]{64} frame-bytes=\d+ trailer-bytes=\d+',
        r'native-kernel-zstd elf-bytes=\d+ elf-sha256=[a-f0-9]{64} fixed-base=[a-f0-9]{16} entry=[a-f0-9]{16} loads=4',
        r'profile=16 ram-mib=1536 kernel=\d+ initrd=\d+',
        *(rf'native-kernel-zstd load={i} file-offset=\d+ physical=[a-f0-9]{{16}} file-bytes=\d+ memory-bytes=\d+ flags=\d+'
          for i in range(4)),
        r'rtc-host utc=\d{4}-\d\d-\d\dT\d\d:\d\d:\d\dZ unix=\d+',
        'virtio-blk mode=' + ('rw' if writable else 'ro') + r' bytes=\d+ virtio_mmio\.device=512@0xf0000000:5',
        r'virtio-blk backend=zstd compressed-bytes=\d+ overlay-file-bytes=\d+ overlay-cap=\d+ '
        r'metadata-workspace-bytes=\d+ original-sha256=[0-9a-f]{64}',
    ]
    if network:
        head.append(r'net-user libslirp=[0-9.]+ mac=02:53:4b:52:00:02 subnet=10\.0\.2\.0/24 dhcp=10\.0\.2\.15 '
                    r'dns=10\.0\.2\.3 virtio_mmio\.device=512@0xf0002000:7')
    need(len(lines) > len(head) + 1 and all(re.fullmatch(pat, lines[i])
         for i, pat in enumerate(head, 1)), 'unsupported boot profile')
    split = len(lines) - 2*len(inputs)
    backend(lines[1 + len(head):split], pid)
    input_records(lines[split:], inputs)


def scan(log, left, pid, config, unchanged, *, backing=False, backing_v2=False):
    """Parse from byte zero through the last observed LIVE prefix, retaining no free-form text."""
    stream = io.BytesIO(log)
    runtime_fixed = hashlib.sha256()
    opening = []
    groups = []
    first = None
    initialized = False
    last_sync = 0
    reset_seen = False
    old = {}
    old_backing = {}

    def record():
        b = stream.readline(16385)
        need(len(b) <= 16384 and re.fullmatch(rb'[ -~]+\n', b), 'incomplete or non-ASCII line')
        return b[:-1].decode('ascii')

    while stream.tell() < len(log):
        row = record()
        if not initialized:
            if row == ('rng-seed-host setup-type=9 bytes=32 source=getrandom '
                       'guest-consumption=unverified sensitive-diagnostics=omitted'):
                startup(opening, pid, config)
                initialized = True
            else:
                need(len(opening) < 64, 'startup sequence')
                opening.append(row)
        elif row.startswith('progress '):
            pair_start = stream.tell()
            r, f = record(), record()
            runtime_fixed.update(log[pair_start:stream.tell()])
            v = group((row, r, f, record()), old, config[:3])
            if backing or backing_v2:
                old_backing = backing_row(record(), old_backing, v, old, v2=backing_v2)
            if first is not None:
                need(v['resets'] == old['resets'], 'GPU reset inside interval')
            if reset_seen:
                need(v['resets'] > old.get('resets', 0), 'unaccounted presenter reset')
                reset_seen = False
            groups.append({k: v[k] for k in ['retired', 'calls', 'elapsed-ns'] + GPU})
            old = v
        elif AUX.fullmatch(row) or CONTEXT.fullmatch(row):
            if 'cause=reset ' in row:
                need(first is None, 'presenter reset inside interval')
                reset_seen = True
            if row.startswith('native syncs='):
                n = decimal(row.split()[1][6:])
                need(n > last_sync, 'native sync rollback')
                last_sync = n
        else:
            raise ValueError('unknown, terminal, orphaned or failed record')
        if stream.tell() == left:
            need(groups and not reset_seen, 'no complete left boundary')
            need(all(old[k] > 0 for k in ('hit_prefix', 'emit_success', 'native-blocks', 'cache-hits')),
                 'native and fixed-cache activity absent')
            first = len(groups) - 1
    need(initialized and first is not None and len(groups) > first + 1, 'missing ordered LIVE pair')
    need(runtime_fixed.hexdigest() == unchanged, 'runtime/fixed bytes differ')
    if backing_v2 and old_backing['reject-sg-limit']:
        raise SgLimitRefused('SG quota refusal recorded')
    return groups, first


def result(groups, a, b):
    d = delta(groups[b], groups[a], GPU)
    submits(d)
    need(d['nonempty'] and d['resets'] == 0, 'no positive reset-free nonempty delta')
    return dict(first=groups[a], last=groups[b], delta=d, progress_intervals=b-a)


def offsets(groups, a, meta):
    # The first new record may be in flight when the first prefix is sampled.
    # The following serialized callback must have started after that prefix.
    lo = 0
    if len(groups) > a + 2:
        lo = max(lo, meta['left']['before']['monotonic_ns'] - groups[a+2]['elapsed-ns'])
    hi = min(meta[k]['after']['monotonic_ns'] - groups[j]['elapsed-ns']
             for k, j in [('left', a), ('right', -1)])
    need(lo <= hi, 'inconsistent clock offset')
    return lo, hi


def plasma(groups, a, meta, receipt, lo, hi):
    """Select a conservative inner pair only. Runner elapsed time has an unknown clock origin."""
    i = meta['identity']
    need(type(receipt) is dict and receipt.get('schema') == 'p1-plasma-probe-v1', 'plasma schema')
    for k in ('host_pid', 'host_start_ticks', 'host_boot_id', 'guest_boot_id'):
        need(type(receipt.get(k)) is type(i[k]) and receipt[k] == i[k], 'plasma identity')
    for k in ('serial_sha256', 'serial_prefix_sha256_before_input'):
        pin(receipt.get(k))
    integer(receipt.get('serial_prefix_bytes_before_input'), 1, (16 << 20)-1)
    need(type(receipt.get('nonce')) is str and re.fullmatch('[a-f0-9]{32}', receipt['nonce']),
         'plasma nonce')
    start, end = receipt.get('start_monotonic_ns'), receipt.get('end_monotonic_ns')
    integer(start)
    integer(end)
    need(start < end and len(groups) > a + 2, 'insufficient temporal samples')
    inside = [j for j in range(a, len(groups)) if start < lo + groups[j]['elapsed-ns']
              and hi + groups[j]['elapsed-ns'] < end]
    need(len(inside) >= 2, 'no bounded inner pair')
    return result(groups, inside[0], inside[-1])


def inspect(meta, binary, argv, log, receipt=None, *, backing=False, backing_v2=False):
    need(type(backing) is type(backing_v2) is bool and not (backing and backing_v2), 'backing mode')
    keys(meta, 'schema identity left right runtime_fixed_sha256')
    need(meta['schema'] == 'p1-submit-interval-v1', 'interval schema')
    i = meta['identity']
    identity(i, binary)
    left, right = meta['left'], meta['right']
    live(left, i, binary)
    live(right, i, binary)
    need(left['after']['monotonic_ns'] < right['before']['monotonic_ns'], 'overlapping LIVE observations')
    need(left['after']['runner_bytes'] <= right['before']['runner_bytes'], 'runner log shrank')
    need(0 < left['prefix_bytes'] < right['prefix_bytes'] == len(log) <= MAX_BYTES and
         sha(log[:left['prefix_bytes']]) == left['prefix_sha256'] and
         sha(log) == right['prefix_sha256'], 'runner prefix mismatch')
    need(len(argv) <= 16384 and sha(argv) == i['argv_nul_sha256'], 'argument identity')
    pin(meta['runtime_fixed_sha256'])
    config = arguments(argv)
    groups, a = scan(log, left['prefix_bytes'], i['host_pid'], config, meta['runtime_fixed_sha256'],
                     backing=backing, backing_v2=backing_v2)
    lo, hi = offsets(groups, a, meta)
    out = dict(schema='p1-submit-analysis-v1', live_groups_checked=len(groups),
               scope='logged device-level completed SUBMIT_3D requests between runtime samples',
               same_reported_owner=True, reported_host_gl_renderer=RENDERER,
               reported_virgl_software_test=0, reported_virgl_software_renderer=0,
               runtime_fixed_sha256=meta['runtime_fixed_sha256'],
               pair=result(groups, a, len(groups)-1), **NO_CLAIMS)
    if receipt is not None:
        out['inside_receipt_time_bounds'] = plasma(groups, a, meta, receipt, lo, hi)
        out['runner_clock_origin_bounds_ns'] = [lo, hi]
    return out


def archive(folder, digest, binary, plasma_digest=None, *, backing=False, backing_v2=False):
    need(folder.is_dir() and not folder.is_symlink(), 'archive folder')
    m = parse(read(folder/'interval.json', 16384, digest))
    argv = read(folder/'argv.nul', 16384, m['identity']['argv_nul_sha256'])
    log = read(folder/'runner.log', MAX_BYTES, m['right']['prefix_sha256'])
    receipt = None
    if plasma_digest is not None:
        receipt = parse(read(folder/'receipt.json', 8192, plasma_digest))
        need(type(receipt) is dict, 'plasma receipt')
    report = inspect(m, binary, argv, log, receipt, backing=backing, backing_v2=backing_v2)
    return dict(report, interval_sha256=digest, binary_sha256=binary, plasma_receipt_sha256=plasma_digest)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('folder', type=Path)
    p.add_argument('--interval-sha256', required=True)
    p.add_argument('--binary-sha256', required=True)
    p.add_argument('--plasma-receipt-sha256')
    p.add_argument('--gpu-backing-v1', action='count', default=0,
                   help='require one GPU backing v1 row after every GPU submit v1 row')
    p.add_argument('--gpu-backing-v2', action='count', default=0,
                   help='require backing v2 with the 33554432-byte SG cap and no quota refusal')
    try:
        flags = ('--gpu-backing-v1', '--gpu-backing-v2')
        need(all(not s.startswith('--gpu') or s in flags for s in sys.argv[1:]), 'exact backing switch')
        a = p.parse_args()
        need(a.gpu_backing_v1 + a.gpu_backing_v2 == sum(s in flags for s in sys.argv[1:]) <= 1,
             'one exact backing switch')
        report = archive(a.folder, a.interval_sha256, a.binary_sha256, a.plasma_receipt_sha256,
                         backing=bool(a.gpu_backing_v1), backing_v2=bool(a.gpu_backing_v2))
    except SgLimitRefused:
        print('Rejected. SG quota refusal recorded. No physical admission.', file=sys.stderr)
        return 1
    except (OSError, ValueError, TypeError, KeyError, IndexError, RecursionError, OverflowError):
        print('Rejected. Evidence missing, inconsistent, incomplete or unsupported.', file=sys.stderr)
        return 1
    print(json.dumps(report, indent=2, sort_keys=True))
    return 0


if __name__ == '__main__':
    sys.exit(main())
