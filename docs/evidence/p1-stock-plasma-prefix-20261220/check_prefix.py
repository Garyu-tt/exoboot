#!/usr/bin/env python3
"""Reconcile local, closed S36 evidence. No guest, shell, transport or live I/O."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import stat
import sys
import types


ROOT = Path(__file__).resolve().parent.parent
STOCK = 'p1-stock-boot-observations-20261220'
SESSION = 'p1-plasma-session-20261220'
RENDERER = 'p1-g03-native11-physical-20261219'
PROBE_SHA = '5d90f431bdc6854774a2016e2b3755bd6369a08f858055e4ea4bc8e4aeb34c6c'
PROBE_BYTES = 10683
UUID = r'[0-9a-f]{8}-(?:[0-9a-f]{4}-){3}[0-9a-f]{12}'
ROOT_PROMPT = re.compile(rb'root@skrillex-ubuntu:(?:~|/root|/)# ')
AUTO_LOGIN = re.compile(rb'skrillex-ubuntu login: +root \(automatic login\) *')
FORMAT = re.compile(rb'\x1b\[(?:[0-9;]{0,20}m|\?2004[hl])')
FRESH = re.compile(rb'Linux version |Kernel command line: |Kernel panic - not syncing:|'
                   rb'P1-PLASMA-|P1GPU-BEGIN:|\(initramfs\)|skrillex-stock-gpu#')


def need(condition):
    if not condition:
        raise ValueError('incompatible record')


def digest(blob):
    return hashlib.sha256(blob).hexdigest()


def pin(s):
    need(re.fullmatch('[a-f0-9]{64}', s) and len(set(s)) > 1)


def number(n):
    need(type(n) is int and 0 < n < 1 << 64)
    return n


def keys(obj, names):
    need(type(obj) is dict and set(obj) == set(names.split()))


def parse(blob):
    def unique(items):
        need(len(dict(items)) == len(items))
        return dict(items)
    def invalid(_):
        raise ValueError('non-integral field')
    return json.loads(blob.decode('utf-8'), object_pairs_hook=unique, parse_constant=invalid,
                      parse_float=invalid)


def read(path, size, expected):
    pin(expected)
    info = path.lstat()
    need(stat.S_ISREG(info.st_mode) and 0 < info.st_size <= size)
    with path.open('rb') as f:
        blob = f.read(size+1)
    need(len(blob) == info.st_size and digest(blob) == expected)
    return blob


def module(path, seal):
    obj = types.ModuleType(path.stem)
    obj.__file__ = str(path)
    exec(compile(read(path, 65536, seal), str(path), 'exec'), obj.__dict__)
    return obj


def sources(evidence=ROOT):
    """Execute only the pinned public parsers. Never import or execute the guest probe."""
    need(len(read(evidence/SESSION/'guest_probe.py', PROBE_BYTES, PROBE_SHA)) == PROBE_BYTES)
    stock = module(evidence/STOCK/'check_stock_boot.py',
                   'cf1254906979a9848ed106d6d90b5efa09c14723a38b5990fa6f6f8a4fa08929')
    renderer = module(evidence/RENDERER/'renderer_report.py',
                      'e340efb238408e178f03be2d9f4f9e1e32a564d6da015061e4025b17855e36df')
    old, search = sys.modules.get('renderer_report'), sys.path[:]
    try:
        sys.modules['renderer_report'] = renderer
        session = module(evidence/SESSION/'check_session.py',
                         '1a64997a4f28f309cfaf0912fb90dc65bed4d39d93e169003f25e18ed7b4e602')
    finally:
        sys.path[:] = search
        if old is None:
            del sys.modules['renderer_report']
        else:
            sys.modules['renderer_report'] = old
    return stock, session


def stdout(obj):
    return (json.dumps(obj, indent=2, sort_keys=True)+'\n').encode()


def prompts(prefix):
    """The last prompt is normally an incomplete line. Never normalize the hashed bytes."""
    rows = FORMAT.sub(b'', prefix).split(b'\n')
    need(ROOT_PROMPT.fullmatch(rows[-1]))
    login = None
    for i, raw in enumerate(rows[:-1], 1):
        row = raw.removesuffix(b'\r').removesuffix(b'\r')
        if AUTO_LOGIN.fullmatch(row):
            need(login is None)
            login = i
        else:
            need(not re.search(rb'login:|Password:|(?:root|p1)@|(?:^|\s)[\w.-]+@[\w.-]+:', row))
    return login


def boot_check(stock, boot, prompt, report):
    at_login = prompts(prompt)
    for index, data in enumerate((boot, prompt)):
        obs = stock.scan(data, 'S36')
        comparison = obs['comparison']
        need(comparison['command_matches'] and comparison['registration_sequence_matches'])
        need(obs['ordered_core'] == list(stock.CORE) and not obs['deviations'])
        need(obs['stop_line'] is None or obs['stop_line'] == at_login)
        if index == 0:
            need(report == stdout(dict(schema=stock.SCHEMA, records=obs)))
    head = FORMAT.sub(b'', prompt)
    need(head.count(b'Linux version ') == head.count(b'Kernel command line: ') == 1)
    need(not re.search(rb'Kernel panic - not syncing:|P1-PLASMA-|P1GPU-BEGIN:|'
                       rb'\(initramfs\)|skrillex-stock-gpu#', head))
    return 'automatic_root_then_root_shell' if at_login else 'root_shell'


def checkpoint(record, serial):
    keys(record, 'identity state monotonic_ns prefix_bytes prefix_sha256')
    owner = record['identity']
    keys(owner, 'host_boot_id host_pid host_start_ticks serial_dev serial_ino argv_nul_sha256 binary_sha256')
    for key in ('host_pid', 'host_start_ticks', 'serial_dev', 'serial_ino'):
        number(owner[key])
    for key in ('argv_nul_sha256', 'binary_sha256'):
        pin(owner[key])
    need(record['state'] == 'LIVE')
    n = number(record['prefix_bytes'])
    need(n <= len(serial) and digest(serial[:n]) == record['prefix_sha256'])
    return owner, number(record['monotonic_ns']), n


def integrity(proof, guest_boot_id):
    """Offline interface to a separately retained measurement, never a guest file path."""
    keys(proof, 'path bytes sha256 status guest_boot_id monotonic_ns')
    need(proof['path'] == '/run/guest_probe.py' and number(proof['bytes']) == PROBE_BYTES)
    need(proof['sha256'] == PROBE_SHA and proof['guest_boot_id'] == guest_boot_id)
    need(type(proof['status']) is int and proof['status'] == 0)
    return number(proof['monotonic_ns'])


def verify(folder, link_sha256, receipt_sha256, evidence=ROOT):
    need(stat.S_ISDIR(folder.lstat().st_mode))
    stock, session = sources(evidence)
    link = parse(read(folder/'link.json', 16384, link_sha256))
    keys(link, 'schema clock receipt_sha256 stock_sha256 session_sha256 first_input_ns '
               'boot prompt ready reply integrity probe_exit_ns probe_status')
    need(link['schema'] == 's36-prefix-v1' and link['clock'] == 'CLOCK_MONOTONIC')
    need(link['receipt_sha256'] == receipt_sha256)
    receipt = parse(read(folder/'receipt.json', 8192, receipt_sha256))
    keys(receipt, 'schema host_boot_id host_pid host_start_ticks guest_boot_id start_monotonic_ns '
                  'end_monotonic_ns serial_sha256 serial_prefix_bytes_before_input '
                  'serial_prefix_sha256_before_input nonce')
    need(receipt['schema'] == 'p1-plasma-probe-v1')
    host, guest = receipt['host_boot_id'], receipt['guest_boot_id']
    for boot_id in (host, guest):
        need(re.fullmatch(UUID, boot_id) and int(boot_id.replace('-', ''), 16))
    need(host != guest)
    for key in ('host_pid', 'host_start_ticks'):
        number(receipt[key])
    serial = read(folder/'serial.log', 16 << 20, receipt['serial_sha256'])
    events = [checkpoint(link[tag], serial) for tag in ('boot','prompt','ready','reply')]
    owner = events[0][0]
    need(all(row[0] == owner for row in events))
    need(all(owner[key] == receipt[key] for key in ('host_boot_id','host_pid','host_start_ticks')))
    boot, prompt, ready, reply = [row[2] for row in events]
    need(boot <= prompt <= ready < reply == len(serial))
    need(prompt == number(receipt['serial_prefix_bytes_before_input']))
    need(link['prompt']['prefix_sha256'] == receipt['serial_prefix_sha256_before_input'])
    t0,t1,t2,t3 = [row[1] for row in events]
    start = number(receipt['start_monotonic_ns'])
    end = number(receipt['end_monotonic_ns'])
    # The complete response must already have been observed before the
    # independent zero-status observation and before closing the time window.
    need(t0 < t1 < number(link['first_input_ns']) < integrity(link['integrity'], guest)
         < t2 < start < t3 < number(link['probe_exit_ns']) < end)
    need(type(link['probe_status']) is int and link['probe_status'] == 0)
    prompt_type = boot_check(stock, serial[:boot], serial[:prompt],
                             read(folder/'stock.json', 65536, link['stock_sha256']))
    nonce = receipt['nonce'].encode('ascii')
    need(re.fullmatch(rb'[0-9a-f]{32}', nonce))
    staging = FORMAT.sub(b'', serial[prompt:ready])
    need(not FRESH.search(staging) and not re.search(rb'login:|Password:|p1@', staging))
    need(nonce not in serial[:ready])
    wire = serial[ready:].replace(b'\r\n', b'\n')
    need(wire.startswith(b'\nP1-PLASMA-BEGIN:'+nonce+b'\n'))
    need(wire.endswith(b'P1-PLASMA-END:'+nonce+b'\n'))
    need(wire.count(nonce) == len(session.CORE)+3)
    result = session.evidence(serial, receipt)
    need(set(result['statuses']) == set(session.CORE+['RECHECK']) and not any(result['statuses'].values()))
    need(read(folder/'session.json', 65536, link['session_sha256']) ==
         stdout(dict(receipt_sha256=receipt_sha256, **result)))
    return dict(schema='s36-prefix-review-v1', compatible=True, prompt_type=prompt_type,
                prefix_bytes=[boot,prompt,ready,reply], duration_ns=end-start,
                link_sha256=link_sha256, receipt_sha256=receipt_sha256,
                probe_digest_record_matches=True, kwin_renderer=result['kwin_renderer'],
                source_authenticated=False, execution_verified_here=False,
                **session.LIMITS)


def main():
    p = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    p.add_argument('folder', type=Path)
    p.add_argument('--link-sha256', required=True)
    p.add_argument('--receipt-sha256', required=True)
    p.add_argument('--evidence', type=Path, default=ROOT)
    a = p.parse_args()
    try:
        result = verify(a.folder, a.link_sha256, a.receipt_sha256, a.evidence)
    except (OSError, ValueError, TypeError, KeyError, IndexError, AttributeError,
            OverflowError, RecursionError):
        print('{"compatible":false}')
        return 2
    print(json.dumps(result, indent=2, sort_keys=True))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
