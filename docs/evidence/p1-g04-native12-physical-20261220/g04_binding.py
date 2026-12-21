#!/usr/bin/env python3
"""Offline G04 binding, no defaults for observations or Native12 artefact hashes."""
import argparse
from datetime import datetime
import hashlib
import json
from pathlib import Path
import re
import uuid

HERE = Path(__file__).resolve().parent
SAMPLE = '/run/p0/p1-stock-gpu-g04-01/sample-g04'
RUNTIME = '/run/p0/p1-native12-physical-01/linux_direct16'
NONCE = '07bb8ffa632a4356a37262f90aea9920'
LOADER = '/run/p0/p1-a6a743/egl/lib/ld-linux-aarch64.so.1'
LOADER_SHA = 'de9354274cf75ec36e280d3a1a072c4c5736bfb77299b1dba8a10c9ea6efbd3b'
BUSYBOX_SHA = '7d93682be37cf6ed46699f6fff546b80bf133cf8ec342c2d04bc23387f78bc34'
OLD = {'998ab0ae0b6114ffab5d679d74b130df420ebb5697c20d87a19a94f915198ab5',
       '2cef41a060d2ff836a2849dd9d57492f7e8a98e79fd9cb53381ab8122ae64bdd',
       'e9c923aff22470fb5d56cfe8c6c7c1e2f7d246be1732660c5eda9b265ceb0463'}
IDENTITY = ('runner_pid', 'runner_starttime', 'start_utc', 'host_boot_id')
SERVER = ('server_pid', 'server_starttime', 'http_port')
HASHES = ('native12_sha256', 'argv_nul_sha256', 'launcher_sha256')
PAYLOADS = {
    'readiness': 'c9e37951b858c2832830ef71b0c7157b53fefb84779083977049c1e4b05cb191',
    'xsetup': '82e9d1823f0cd1fa3a00e55e2bef0a4079467286dffd15b426d16594ddb75f0c',
    'xorg-start': 'a584ca385728227738a9bd087b7eecdef63cc0b25d31a4e278576683fca593e8',
    'clients': '19f6632c04cbfa800fef8109dd6651064e078674451b6b7314a7e51ca37c8ee8',
}


def require(ok, message):
    if not ok:
        raise ValueError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def pairs(items):
    result = {}
    for key, value in items:
        require(key not in result, 'duplicate key '+key)
        result[key] = value
    return result


def checked(pins):
    require(type(pins) is dict and set(pins) == set(IDENTITY+SERVER+HASHES), 'binding fields')
    for key, top in [('runner_pid', 4194304), ('server_pid', 4194304),
                     ('runner_starttime', 1 << 63), ('server_starttime', 1 << 63),
                     ('http_port', 65536)]:
        require(type(pins[key]) is int and 1 < pins[key] < top, key)
    require(pins['runner_pid'] != pins['server_pid'] and
            pins['server_starttime'] >= pins['runner_starttime'], 'server identity')
    require(pins['http_port'] == 26412, 'G04 HTTP port')
    require(pins['runner_starttime'] > 18109372, 'runner predates G04 admission')
    t = pins['start_utc']
    require(type(t) is str and re.fullmatch(r'[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}Z', t),
            'UTC format')
    require(datetime.strptime(t, '%Y-%m-%dT%H:%M:%SZ') > datetime(2026, 12, 20, 0, 57, 57),
            'stale start')
    boot = pins['host_boot_id']
    require(boot == '6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6' and str(uuid.UUID(boot)) == boot,
            'boot UUID')
    for key in HASHES:
        v = pins[key]
        require(type(v) is str and re.fullmatch('[a-f0-9]{64}', v) and len(set(v)) > 1 and
                v not in OLD | {sha(b''), BUSYBOX_SHA, LOADER_SHA}, key)
    require(len({pins[k] for k in HASHES}) == len(HASHES), 'non-distinct seals')
    return dict(pins)


def load(path):
    require(path.is_file() and not path.is_symlink() and path.stat().st_size <= 4096,
            'bounded binding file')
    return checked(json.loads(path.read_bytes().decode('ascii'), object_pairs_hook=pairs))


def canonical(pins):
    return (json.dumps(checked(pins), sort_keys=True, indent=2)+'\n').encode('ascii')


def binding_sha(pins):
    return sha(canonical(pins))


def intent(pins):
    return (f'nonce={NONCE}\npid={pins["runner_pid"]}\nstarttime={pins["runner_starttime"]}\n'
            f'signal=SIGUSR2\nbinding_sha256={binding_sha(pins)}\n').encode('ascii')


def render(pins):
    """Emit complete shell files only once all required inputs have passed validation."""
    p = checked(pins)
    env = dict(P=p['runner_pid'], START=p['runner_starttime'], UTC=p['start_utc'],
               BOOT=p['host_boot_id'], SERVER=p['server_pid'], TICK=p['server_starttime'],
               PORT=p['http_port'], NONCE=NONCE, R=RUNTIME, L=LOADER, L_SHA=LOADER_SHA,
               R_SHA=p['native12_sha256'], ARGV_SHA=p['argv_nul_sha256'],
               LAUNCHER_SHA=p['launcher_sha256'], BIND=binding_sha(p))
    block = ''.join(f'{key}={value}\n' for key, value in env.items())
    deliveries = '\n'.join(f'    delivery {name} {seal} || return 1'
                           for name, seal in PAYLOADS.items())
    header = (HERE/'capture_guards.sh.in').read_text('ascii')
    require(header.count('@BINDING@') == header.count('@DELIVERIES@') == 1, 'guard template')
    header = header.replace('@BINDING@\n', block).replace('@DELIVERIES@', deliveries)
    result = {'binding.json': canonical(p)}
    for phase in ('request', 'export'):
        name = f'{phase}_g04_capture_once.sh'
        body = header+(HERE/(name+'.in')).read_text('ascii')
        require(body.endswith('\n') and '\r' not in body and '@BINDING@' not in body and
                '@DELIVERIES@' not in body and body.count('kill -USR2 "$P"') == int(phase == 'request'),
                'script framing')
        result[name] = body.encode('ascii')
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--pins', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    files = render(load(args.pins))
    args.output.mkdir(mode=0o700, exist_ok=False)
    for name, data in files.items():
        with (args.output/name).open('xb') as f:
            f.write(data)
        print(f'{sha(data)}  {name}  ({len(data)} bytes)')


if __name__ == '__main__':
    main()
