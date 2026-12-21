#!/usr/bin/env python3
"""Offline S36 EGL prefix and interval. No guest commands or physical claims."""
import argparse
import hashlib
from pathlib import Path
import re
import stat
import sys
import types

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
WIDE = ROOT / 'p1-stock-plasma-wide-20261221'
PROBE_SHA = '59f1e2fd75ea6a0a62e4dfc80d6d34acab09d3412bfb693fb5012b793ab4d5eb'
PROBE_BYTES = 12304
PROBE = '/run/guest_probe_egl.py'
ENV = (b'1000\nLC_ALL\nPATH\nSYSTEMD_COLORS\nHOME\nXDG_RUNTIME_DIR=/run/user/1000\n'
       b'DBUS_SESSION_BUS_ADDRESS\nXDG_SESSION_TYPE=wayland\nWAYLAND_DISPLAY=wayland-0\n')


def need(ok):
    if not ok:
        raise ValueError('inconsistent S36 Wayland data')


def module(path, pin):
    info = path.lstat()
    need(stat.S_ISREG(info.st_mode) and info.st_size < 65536)
    raw = path.read_bytes()
    need(hashlib.sha256(raw).hexdigest() == pin)
    result = types.ModuleType(path.stem)
    result.__file__ = str(path)
    exec(compile(raw, str(path), 'exec'), result.__dict__)
    return result


wide = module(WIDE/'check_wide_interval.py',
              '80644631236f69a3b2e17d450e86288783b9477fc3916a9352697f3eeaa77669')
builder = module(HERE/'build_egl.py',
                 'd6ba65d628402c50fe6f3538af9289e54d1202a4265906a4dd47ea08848214a3')
cross = wide.shared(ROOT)
p, _ = cross.sources(ROOT)
stock, session = p.sources(ROOT)


def integrity(proof, guest):
    p.keys(proof, 'path bytes sha256 status guest_boot_id monotonic_ns')
    code = builder.build()
    need(len(code) == PROBE_BYTES and p.digest(code) == PROBE_SHA)
    need(proof['path'] == PROBE and p.number(proof['bytes']) == PROBE_BYTES)
    need(proof['sha256'] == PROBE_SHA and proof['guest_boot_id'] == guest)
    need(type(proof['status']) is int and proof['status'] == 0)
    return p.number(proof['monotonic_ns'])


def pair(serial, receipt, ready):
    nonce = receipt['nonce'].encode('ascii')
    need(re.fullmatch(rb'[0-9a-f]{32}', nonce))
    staging = p.FORMAT.sub(b'', serial[receipt['serial_prefix_bytes_before_input']:ready])
    need(not p.FRESH.search(staging) and not re.search(rb'login:|Password:|p1@', staging))
    need(nonce not in serial[:ready])
    wire = serial[ready:].replace(b'\r\n', b'\n')
    need(wire.startswith(b'\nP1-PLASMA-BEGIN:'+nonce+b'\n'))
    need(wire.endswith(b'P1-PLASMA-END:'+nonce+b'\n'))
    tags = session.CORE + ['EGLENV', 'EGLINFO', 'RECHECK']
    rows, parts = session.interval(serial, receipt)
    need(len(tags) == 17 and wire.count(nonce) == 19)
    need(rows == [('BEGIN', '')] + [(t, '0') for t in tags] + [('END', '')])
    data = dict(zip(tags, parts))
    need(data['EGLENV'] == ENV)
    for k in ('MANAGER', 'SHELLENV', 'KWINENV'):
        need(not any(x.split(b'=')[0] == b'WAYLAND_SOCKET' for x in data[k].splitlines()))
    egl = data['EGLINFO']
    need(0 < len(egl) <= 65536 and egl.endswith(b'\n'))
    result = session.evidence(serial, receipt)
    need(result['wayland_client_checked'] and result['client_profiles'])
    need(set(result['statuses']) == set(tags) and not any(result['statuses'].values()))
    # Reject extra, malformed or unsupported renderer lines ignored by the v1 extractor.
    lines = egl.splitlines()
    need([line for line in lines if re.search(rb'\bplatform\b', line, re.I)]
         == [b'Wayland platform:'])
    offset = lines.index(b'Wayland platform:')
    indices = [i for i, line in enumerate(lines) if re.search(rb'\brenderer\b', line, re.I)]
    need(len(indices) == len(result['client_profiles']) and all(i > offset for i in indices))
    return result, p.digest(egl)


def prefix(folder, link_sha256, receipt_sha256, binary_sha256):
    wide.candidate(ROOT, binary_sha256, 0)
    need(stat.S_ISDIR(folder.lstat().st_mode))
    link = p.parse(p.read(folder/'link.json', 16384, link_sha256))
    p.keys(link, 'schema clock receipt_sha256 stock_sha256 session_sha256 first_input_ns '
                 'boot prompt ready reply integrity probe_exit_ns probe_status')
    need(link['schema'] == 's36-prefix-egl-v2' and link['clock'] == 'CLOCK_MONOTONIC')
    need(link['receipt_sha256'] == receipt_sha256)
    receipt = p.parse(p.read(folder/'receipt.json', 8192, receipt_sha256))
    p.keys(receipt, 'schema host_boot_id host_pid host_start_ticks guest_boot_id start_monotonic_ns '
                    'end_monotonic_ns serial_sha256 serial_prefix_bytes_before_input '
                    'serial_prefix_sha256_before_input nonce')
    need(receipt['schema'] == 'p1-plasma-probe-v1')
    host, guest = receipt['host_boot_id'], receipt['guest_boot_id']
    for boot_id in (host, guest):
        need(re.fullmatch(p.UUID, boot_id) and int(boot_id.replace('-', ''), 16))
    need(host != guest)
    serial = p.read(folder/'serial.log', 16 << 20, receipt['serial_sha256'])
    events = [p.checkpoint(link[tag], serial) for tag in ('boot', 'prompt', 'ready', 'reply')]
    owner = events[0][0]
    need(all(row[0] == owner for row in events))
    for k in ('host_pid', 'host_start_ticks'):
        p.number(receipt[k])
    need(2 <= owner['host_pid'] < 4194304)
    need(all(owner[k] == receipt[k] for k in ('host_boot_id', 'host_pid', 'host_start_ticks')))
    need(owner['argv_nul_sha256'] == wide.S36 and owner['binary_sha256'] == binary_sha256)
    wide.w._parser(ROOT).arguments(p.read(folder/'argv.nul', 1046, wide.S36))
    boot, prompt, ready, reply = [row[2] for row in events]
    need(boot <= prompt <= ready < reply == len(serial))
    need(prompt == p.number(receipt['serial_prefix_bytes_before_input']))
    need(link['prompt']['prefix_sha256'] == receipt['serial_prefix_sha256_before_input'])
    t0, t1, t2, t3 = [row[1] for row in events]
    start, end = [p.number(receipt[k+'_monotonic_ns']) for k in ('start', 'end')]
    need(t0 < t1 < p.number(link['first_input_ns']) < integrity(link['integrity'], guest)
         < t2 < start < t3 < p.number(link['probe_exit_ns']) < end)
    need(type(link['probe_status']) is int and link['probe_status'] == 0)
    kind = p.boot_check(stock, serial[:boot], serial[:prompt],
                        p.read(folder/'stock.json', 65536, link['stock_sha256']))
    result, digest = pair(serial, receipt, ready)
    need(p.read(folder/'session.json', 65536, link['session_sha256']) ==
         p.stdout(dict(receipt_sha256=receipt_sha256, **result)))
    return dict(schema='s36-prefix-egl-review-v2', compatible=True, prompt_type=kind,
                prefix_bytes=[boot, prompt, ready, reply], duration_ns=end-start,
                link_sha256=link_sha256, receipt_sha256=receipt_sha256,
                probe_digest_record_matches=True, kwin_renderer=result['kwin_renderer'],
                client_profiles=result['client_profiles'], eglinfo_sha256=digest,
                both_report_virgl=result['both_report_virgl'], source_authenticated=False,
                execution_verified_here=False, client_socket_peer_verified=False,
                **session.LIMITS)


def interval(folder, link_sha256, receipt_sha256, binary_sha256, interval_sha256):
    result = prefix(folder, link_sha256, receipt_sha256, binary_sha256)
    stats = wide.w.archive(folder, interval_sha256, binary_sha256, receipt_sha256, evidence=ROOT)
    need(stats['schema'] == wide.w.SCHEMA and stats['argv_nul_sha256'] == wide.S36
         and stats['backing_version'] == 0 and stats['output'] == wide.w.SELECTOR
         and stats['recorded_stock_input_seals_match'] and stats['same_reported_owner'])
    need(result['receipt_sha256'] == stats['plasma_receipt_sha256'] == receipt_sha256)
    reports = {}
    for name, value in [('prefix-egl', result), ('submits', stats)]:
        raw = p.stdout(value)
        seal = p.digest(raw)
        need(p.read(folder/(name+'.json'), 65536, seal) == raw)
        reports[name.replace('-', '_')+'_sha256'] = seal
    meta = p.parse(p.read(folder/'interval.json', 16384, interval_sha256))
    link = p.parse(p.read(folder/'link.json', 16384, link_sha256))
    receipt = p.parse(p.read(folder/'receipt.json', 8192, receipt_sha256))
    cross.same_owner(meta, link, receipt, binary_sha256)
    gpu = wide.w._parser(ROOT)
    argv = p.read(folder/'argv.nul', 1046, wide.S36)
    log = p.read(folder/'runner.log', gpu.MAX_BYTES, meta['right']['prefix_sha256'])
    groups, analysis = gpu.scan(log, meta['left']['prefix_bytes'], meta['identity']['host_pid'],
                                gpu.arguments(argv), meta['runtime_fixed_sha256'],
                                backing=False, backing_v2=False)
    inner = cross.pre_reply(gpu, log, groups, analysis, meta, link['boot']['monotonic_ns'],
                            receipt['start_monotonic_ns'], link['reply']['monotonic_ns'],
                            receipt['end_monotonic_ns'], stats)
    return dict(result, schema='s36-wide-y-egl-interval-review-v2', **reports,
                output=wide.w.SELECTOR, argv_nul_sha256=wide.S36, binary_sha256=binary_sha256,
                interval_sha256=interval_sha256, same_recorded_owner=True,
                guest_process_overlap_proved=False, panel_orientation_verified=False,
                reported_host_gl_renderer=stats['reported_host_gl_renderer'],
                device_submits_before_reply=inner, **gpu.NO_CLAIMS)


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('stage', choices=('prefix', 'interval'))
    parser.add_argument('folder', type=Path)
    for k in ('link', 'receipt', 'binary', 'interval'):
        parser.add_argument('--'+k+'-sha256', action='append', required=k != 'interval')
    values = vars(parser.parse_args())
    try:
        use_interval = values.pop('stage') == 'interval'
        folder = values.pop('folder')
        need((values['interval_sha256'] is not None) == use_interval)
        need(all(v is None or len(v) == 1 for v in values.values()))
        fn = interval if use_interval else prefix
        result = fn(folder, **{k: v[0] for k, v in values.items() if v is not None})
    except (OSError, ValueError, TypeError, KeyError, IndexError, AttributeError,
            OverflowError, RecursionError):
        print('Rejected inconsistent EGL evidence.', file=sys.stderr)
        return 2
    sys.stdout.buffer.write(p.stdout(result))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
