#!/usr/bin/env python3
"""Check an offline G12 prefix without disclosing guest log contents or sending input."""
from pathlib import Path
import argparse
import hashlib
import json
import re

from datetime import datetime
import g12_binding as binding

STAGES = ('prompt', 'started', 'readiness', 'manifests')
LIMITS = {'serial.log': 1 << 20, 'runner.log': 16 << 20, 'memory-samples.tsv': 128 << 10}
TERMINAL = ('raw-status', 'end.utc', 'completion.json')
BASE = 'http://172.31.0.2:26420'
ARGV = 'e934119d1462ff0e4f7a541caae6317910136855302267ab070fb413770d3264'
G11_CLOSED = '2026-12-21T12:39:14Z'
STALE = tuple(n.encode('ascii') for n in binding.STALE_NONCES)
OLD_ID = '77e69f78eeb0d2d8925d00d31593060875023df886292b45ae195134566e0b7b'
OLD_IDS = {OLD_ID, '5fc35e27029efc62a6eefac88af73a7e8bc4e1910e9b6b817bbe2b2133df531f', '8fd34c4f5784142503e7e8e7729d0c69f1457d9d97c2c4542137bf67e8d5c350', 'b30389c6d00ea00b057dbc7ff28c1e38945be3bfcafb567c74f8ca54eafdb016', 'aae4da91376dadf4fc5fffb6687b8cbbb32d16a53c0186a61cf3a00eed31a71d', 'b74afc5449ee0cf552bdb9e7f08544275883d7daf1a144507b00ceffa53405e3',
            'd8ab548d613464146fa1343f28ecc2206ec6a5c67ea3b744853202652561be09'}
N = 'fefe3f0326dd25d039414c1ab922d3ee'
PROMPT = b'skrillex-stock-gpu# '
FLAGS = 'bound=1 card=1 advertised-virgl=1 render-node=1'
DRIVER = f'P1GPU-OBSERVED:{N} {FLAGS}'
PROFILE = [
    'graphics-boot-budget retired-limit=12000000000 call-limit=1650000 requested=12000000000 max-calls=1650000',
    'native-kernel-zstd library=1.5.7 bzimage-bytes=15128968 bzimage-sha256=fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be',
    'hosted-layout=installed1280 installer-capable=0 ram-mib=1280 mapped=1342177280 '
    'e820-ram=1341784064 kernel=15128968 initrd=9015808 initrd-at=4fb66000',
    'virtio-blk mode=ro bytes=3221225472 virtio_mmio.device=512@0xf0000000:5',
    'virtio-blk backend=zstd compressed-bytes=682305938 overlay-file-bytes=0 overlay-cap=0 metadata-workspace-bytes=2653264 original-sha256=32cf6249beec88a14072c836c8da97bfd145e6f7ecbd71a21310e3988010b202',
    'native-presenter view=hoag-virtual-v1 virtual=1280x720 flip_y=1 filter=linear-full-nearest-crop',
    'native-presenter open native=720x1280 guest=1280x720 rotation=0 vendor=NVIDIA Corporation renderer=NVIDIA Tegra X1 (rev B) (nvgpu)/integrated cpu_upload=0 readback=0',
    'native-presenter capture=configured trigger=SIGUSR2 pid={pid} rgba_bytes=3686400 physical_panel_observed=false performance_measurement=false',
    'gpu-virgl api=gl egl-device=0 software-test=0 software-renderer=0 borrowed-display=1 connected-scanouts=1 capsets=2 virtio_mmio.device=512@0xf0003000:9',
]


def check(value, why):
    if not value:
        raise ValueError(why)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def read(path, limit):
    check(not path.is_symlink() and path.is_file() and path.stat().st_size <= limit, 'bad input file')
    with path.open('rb') as f:
        data = f.read(limit + 1)
    check(0 < len(data) <= limit, 'invalid size')
    return data


def first_prompt(data):
    check(data.count(PROMPT) == 1, 'not first prompt')
    check(data.endswith((b'\n'+PROMPT, b'\n'+PROMPT+b'\x1b[6n')), 'partial prompt or input already sent')
    check(not re.search(rb'(?:G0[23456789]|G10|G11|G12)_|/run/(?:g0[3456789]|g10|g11|g12)/', data), 'unexpected command')
    rows = data.decode('ascii', 'replace').splitlines()
    markers = [l for l in rows if l.startswith('P1GPU-')]
    expected = ['P1GPU-BEGIN:'+N]
    for stage in ['release','uname','module-hashes','dma-buf-insmod','gpu-insmod']:
        expected += [f'P1GPU-PROBE:{N} stage={stage} {phase}' for phase in ['begin','exit=0']]
    devices = [l for l in markers if l.startswith('P1GPU-DEVICE:')]
    check(len(devices)==1 and re.fullmatch('P1GPU-DEVICE:'+N+
          r' path=/sys/devices/virtio-mmio-cmdline/virtio-mmio\.1/virtio1 driver=(?:\.\./)+bus/virtio/drivers/virtio_gpu features=1[01]+', devices[0]),
          'unexpected driver path or features')
    expected += [devices[0], DRIVER]
    expected += ['P1GPU-SYSFS:/sys/class/drm/'+p for p in
                 ('card0-Virtual-1/device/uevent','card0/device/uevent','card0-Virtual-1/status','card0-Virtual-1/modes')]
    expected += ['P1GPU-DMESG-BEGIN:'+N, 'P1GPU-DMESG-END:'+N, 'P1GPU-DRIVER-PASS:'+N,
                 'P1GPU-SCOPE:driver-load-only guest-rendering-and-presentation-unqualified',
                 'P1GPU-END:'+N]
    check(markers == expected, 'driver sequence')
    status = rows.index('P1GPU-SYSFS:/sys/class/drm/card0-Virtual-1/status')
    modes = rows.index('P1GPU-SYSFS:/sys/class/drm/card0-Virtual-1/modes')
    check(rows[status+1:modes]==['connected'] and rows[modes+1]=='1280x720','connector')
    # BusyBox ls can wrap a device name in ANSI colour sequences.
    listing = [re.sub(r'\x1b\[[0-9;]*m', '', t) for t in rows[rows.index(DRIVER)+1:status]]
    check(sum(bool(re.search(r'(?:^|\s)renderD128$', t)) for t in listing) == 1, 'render node')
    check(rows[-2]==expected[-1], 'trailing text')
    return {'driver_pass': True, 'card': 'card0', 'node': 'renderD128',
            'first_mode': '1280x720', 'advertised_virgl': True, 'first_prompt': True}


def progress(data, pid):
    lines = data.decode('ascii', 'replace').split('\n')
    rows = lines[:-1]
    prefixes = ('graphics-boot-budget ', 'native-kernel-zstd library=', 'profile=', 'hosted-layout=',
                'virtio-blk mode=', 'virtio-blk backend=', 'native-presenter view', 'native-presenter open ',
                'native-presenter capture=configured ', 'gpu-virgl api=')
    check([x for x in rows if x.startswith(prefixes)] == [x.format(pid=pid) for x in PROFILE],
          'G12 profile')
    check(rows.index(PROFILE[5])+1 == rows.index(PROFILE[6]), 'virtual view order')
    last = (0, 0, 0)
    count = 0
    for line in lines:
        check(not line.startswith(('stop=', 'guest-code-fingerprint ', 'fault-', 'native-presenter close',
                                   'native-presenter error', 'native-presenter capture=failed')), 'terminal prefix')
    check(b'runtime-stats final=1' not in data, 'terminal accounting')
    for line in rows:
        if not line.startswith('runtime-stats '):
            continue
        words = line.split()[1:]
        values = dict(x.split('=', 1) for x in words)
        counters = ('retired', 'calls', 'elapsed-ns')
        check(len(words) == len(values) and values.get('mode') == 'native' and
              all(values.get(k) == '0' for k in ('final', 'accounting-fault', 'counter-overflow')) and
              values.get('clock-valid') == '1' and values.get('results') == values.get('calls'),
              'runtime accounting')
        check(all(re.fullmatch(r'[0-9]+', values.get(k, '')) for k in counters), 'invalid counters')
        curr = tuple(int(values[k]) for k in counters)
        check(all(a > b for a, b in zip(curr, last)) and curr[0] <= 12000000000
              and curr[1] <= 1650000, 'progress order')
        last = curr
        count += 1
    check(count > 0, 'no complete stats')
    return dict(samples_checked=count, retired=last[0], calls=last[1], elapsed_ns=last[2])


def stamp(text):
    check(type(text) is str and re.fullmatch(
          r'[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}(?:\.[0-9]{6})?(?:Z|\+00:00)',
          text), 'UTC format')
    return datetime.fromisoformat(text.replace('Z', '+00:00'))


def pairs(items):
    result = dict(items)
    check(len(items) == len(result), 'duplicate metadata key')
    return result


def seal(value):
    return type(value) is str and re.fullmatch('[0-9a-f]{64}', value) and len(set(value)) > 1


def owner(config):
    keys = ('schema', 'supervisor_pid', 'observer_identity_sha256', 'binding')
    return digest(json.dumps({k: config[k] for k in keys}, sort_keys=True).encode())


def configuration(path):
    cfg = json.loads(read(path, 16384), object_pairs_hook=pairs)
    check(set(cfg) == {'schema', 'binding', 'supervisor_pid', 'observer_identity_sha256', 'anchors'}
          and cfg['schema'] == 'p1-g12-offline-proof-v1', 'configuration')
    from verify_physical_g12 import checked_plan
    p = checked_plan(cfg['binding'])
    check(p['argv_nul_sha256'] == ARGV and p['http_port'] == 26420 and
          stamp(p['start_utc']) > stamp(G11_CLOSED), 'wrong plan or stale start')
    pid = cfg['supervisor_pid']
    check(type(pid) is int and 1 < pid < 4194304 and pid not in (p['runner_pid'], p['server_pid'])
          and pid not in binding.STALE_PIDS and p['runner_pid'] not in binding.STALE_PIDS, 'supervisor or runner')
    check(seal(cfg['observer_identity_sha256']) and cfg['observer_identity_sha256'] not in OLD_IDS,
          'observer identity')
    check(type(cfg['anchors']) is dict and set(cfg['anchors']) == set(STAGES), 'anchor fields')
    for stage, a in cfg['anchors'].items():
        if a is None:
            continue
        check(set(a) == {'stage', 'owner_sha256', 'snapshot_sha256', 'snapshot'}
              and re.fullmatch(r'proof-[0-9]{8}T[0-9]{6}\.[0-9]{6}Z', a['snapshot'])
              and a['stage'] == stage and a['owner_sha256'] == owner(cfg)
              and seal(a['snapshot_sha256']), 'invalid anchor')
    return cfg


def endpoints(root, cfg):
    p = cfg['binding']
    start = None
    for suffix in ('.before', '.after'):
        for name, key in [('host-boot-id', 'host_boot_id'), ('runner-pid', 'runner_pid'),
                          ('start.utc', 'start_utc')]:
            check(read(root/(name+suffix), 128) == (str(p[key])+'\n').encode(), 'endpoint identity')
        raw = read(root/('runner-start.stat'+suffix), 2048)
        head, sep, tail = raw.rpartition(b') ')
        f = tail.split()
        check(sep and head.startswith(str(p['runner_pid']).encode()+b' (') and len(f) >= 20
              and f[1] == str(cfg['supervisor_pid']).encode()
              and f[19] == str(p['runner_starttime']).encode(), 'runner identity')
        check(start is None or raw == start, 'runner stat changed')
        start = raw


def load(root, cfg):
    check(root.is_dir() and not root.is_symlink(), 'snapshot source')
    raw = read(root/'snapshot.json', 65536)
    info = json.loads(raw, object_pairs_hook=pairs)
    p = cfg['binding']
    identity = {k: p[k] for k in binding.IDENTITY}
    check(info['identity'] == identity and all(type(info['identity'][k]) is type(v)
          for k, v in identity.items()) and info['identity_sha256'] == cfg['observer_identity_sha256']
          and info['base_url'] == BASE, 'wrong run')
    begin, finish = stamp(info['observed_utc']), stamp(info['finished_utc'])
    check(stamp(p['start_utc']) <= begin <= finish
          and root.name == begin.strftime('proof-%Y%m%dT%H%M%S.%fZ'), 'snapshot timing')
    check(all(info[k] is False for k in ('snapshot_atomic', 'physical_frame_claimed',
          'process_liveness_claimed', 'terminal_checkpoint')) and info['expected_boot_header'] is True,
          'invalid scope or profile')
    terminal = info['terminal_records']
    check(terminal == dict(raw_status=None, end_utc=None, both_observed=False)
          and terminal['both_observed'] is False
          and not any((root/name).exists() or (root/name).is_symlink() for name in TERMINAL),
          'terminal checkpoint')
    endpoints(root, cfg)
    check(set(info['files']) == set(LIMITS), 'unexpected files')
    logs = {}
    for name, bound in LIMITS.items():
        data = read(root/name, bound)
        rec = info['files'][name]
        check(rec == dict(size=len(data), sha256=digest(data)) and type(rec['size']) is int,
              'changed snapshot bytes')
        logs[name] = data
    serial = logs['serial.log']
    check(b'Linux version 6.8.0-151-generic ' in serial, 'guest release')
    check(not any(tag in serial for tag in STALE) and
          not re.search(rb'(G0[3456789]|G10|G11)_|/run/(g0[3456789]|g10|g11)/|(?:G0[23456789]|G10|G11|G12)_[A-Z0-9_]*REFUSED', serial),
          'previous series or refusal')
    report = dict(observed_utc=info['observed_utc'], snapshot_sha256=digest(raw),
                  binding_sha256=binding.binding_sha(p), snapshot_atomic=False,
                  hosted_layout='installed1280', installer_capable=False, ram_mib=1280,
                  live_owner_checked=False, guest_3d_confirmed=False, frame_claimed=False,
                  serial=info['files']['serial.log'], runner=info['files']['runner.log'],
                  runtime=progress(logs['runner.log'], p['runner_pid']))
    return logs, report, begin, finish


def snapshot(path, config, stage=None):
    """Check all earlier independent observations, including the three append-only prefixes."""
    cfg = configuration(config)
    logs, report, begin, _ = load(path, cfg)
    sizes, last, counts = {}, stamp(cfg['binding']['start_utc']), {}
    for key in STAGES:
        a = cfg['anchors'][key]
        if key == stage:
            anchor = dict(stage=stage, snapshot=path.name, owner_sha256=owner(cfg),
                          snapshot_sha256=report['snapshot_sha256'])
            check(a is None or a == anchor, 'changed checkpoint')
            report['anchor'] = anchor
            break
        if stage is None:
            break
        if a is None:
            check(key not in ('prompt', 'readiness'), 'missing required anchor')
            continue
        previous, earlier, start, end = load(path.parent/a['snapshot'], cfg)
        check(earlier['snapshot_sha256'] == a['snapshot_sha256'] and last <= start <= end <= begin,
              'changed or out-of-order anchor')
        for name, data in previous.items():
            check(len(data) >= counts.get(name, 0) and logs[name].startswith(data), 'prefix mismatch')
            counts[name] = len(data)
        sizes[key], last = counts['serial.log'], end
    report['earlier_checkpoints'] = list(sizes)
    return report, logs['serial.log'], sizes


def verify(path, config, prompt=False):
    report, serial, _ = snapshot(path, config, 'prompt' if prompt else None)
    if prompt:
        report['driver'] = first_prompt(serial)
    return report


def cli(description, callback, *option, **kwargs):
    parser = argparse.ArgumentParser(description=description)
    parser.add_argument('--config', required=True, type=Path)
    parser.add_argument('snapshot', type=Path)
    parser.add_argument(*option, **kwargs)
    args = vars(parser.parse_args())
    path, config = args.pop('snapshot'), args.pop('config')
    try:
        result = callback(path, config, *args.values())
    except (OSError, ValueError, TypeError, IndexError, KeyError, OverflowError, RecursionError):
        print(json.dumps({'verified': False}))
        return 2
    print(json.dumps({'verified': True, **result}, indent=2))
    return 0


if __name__ == '__main__':
    raise SystemExit(cli(__doc__, verify, '--first-prompt', action='store_true'))
