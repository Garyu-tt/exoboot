#!/usr/bin/env python3
"""Offline G07 binding, no defaults for observations or Native15 artefact hashes."""
import argparse
from datetime import datetime
import hashlib
import json
from pathlib import Path
import re
import uuid

from g07_templates import template

HERE = Path(__file__).resolve().parent
SAMPLE = '/run/p0/p1-stock-gpu-g07-01/sample-g07'
RUNTIME = '/run/p0/p1-native15-physical-01/linux_direct16'
NONCE = 'fe3dd288716143e2959dcc0cf85899e8'
PREVIOUS_NONCE = '6c57cf7f59064cb4abebe2a13b736726'
SOURCE_NONCE = '07bb8ffa632a4356a37262f90aea9920'
STALE_NONCES = (PREVIOUS_NONCE, SOURCE_NONCE, '01a2919ac856721f83df2f18f8c90e9c')
G06_PIDS = frozenset((19716, 20418, 20425, 20483))
STALE_PIDS = G06_PIDS | {5753, 6359, 6366, 17631, 24200, 24731, 24738}
ARGV = '5006e1f16284961f3c71bc80396c00c04869c507779041df25f20cf9eb801312'
STATUS = (420, '748673ccd719b1dec3c7e7d2bc3674bd2ab7462dbfe822047d38f0e9cc1232fa')
LOADER = '/run/p0/p1-a6a743/egl/lib/ld-linux-aarch64.so.1'
LOADER_SHA = 'de9354274cf75ec36e280d3a1a072c4c5736bfb77299b1dba8a10c9ea6efbd3b'
BUSYBOX_SHA = '7d93682be37cf6ed46699f6fff546b80bf133cf8ec342c2d04bc23387f78bc34'
OLD = {'ca2745b1bc8d5ed2547d7debea482cfcaa58040c14c1386a5e1b752652b9d1b5',
       '51e85ac407e3d12e1731f211b71b961b9683b9e5f2fa1328277a5dc714f32cb9',
       '186baaf276595883b63100c54bd0cad92c876f4c1a38c79781482626ba1241d3',
       '1d906174bac7042dd616eb97834154f24b29b6a5564f5a307e214c81fab90cde',
       '3237f285b88fe07b9211da9fad7ec4ec286036b30a67db133886d87f54eaad9a',
       'ec91876e23a370b66005be5fea7220d4fe96453581faf50b279c12d752653f20',
       '25eb13ebdb1fb9d1b8c5edf0354fa2d91f90280a6c13e079b2e5b877ec9e8353',
       'ac424a745d3c9350aa7cdfc0ecddc7bfdcb963176ecb781e15d3e113a7752ba2',
       'a5f7e9604edf7da0337f592525be16b18132fe9eadecd13bb1beb95331a4241e',
       '998ab0ae0b6114ffab5d679d74b130df420ebb5697c20d87a19a94f915198ab5',
       '2cef41a060d2ff836a2849dd9d57492f7e8a98e79fd9cb53381ab8122ae64bdd',
       'e9c923aff22470fb5d56cfe8c6c7c1e2f7d246be1732660c5eda9b265ceb0463'}
IDENTITY = ('runner_pid', 'runner_starttime', 'start_utc', 'host_boot_id')
SERVER = ('server_pid', 'server_starttime', 'http_port')
HASHES = ('native15_sha256', 'argv_nul_sha256', 'launcher_sha256')
PAYLOADS = {
    'readiness': '1bbf28a40c066b78db9e734385235ab0d151165ddd9224c2510c53113a20678f',
    'xsetup': '1023009b76686a65c3fabddb6f03532c97f035bb7fbc7bb9b4a697472576a0f4',
    'xorg-start': 'db17a61c4ed6ee6a765841c1e6ce02a996dbde5db71abccfb6fe26727b76f516',
    'clients': 'd6bd2169b64e912fd005b4c030fa390f7f307d4f4bccaad444a6c7a263c8226d',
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


def check_owner(pid, tick, utc, runtime, launcher, argv):
    pins = dict(runner_pid=pid, runner_starttime=tick, start_utc=utc,
                native15_sha256=runtime, launcher_sha256=launcher, argv_nul_sha256=argv)
    require(type(pid) is int and 1 < pid < 4194304 and pid not in STALE_PIDS, 'runner PID')
    require(type(tick) is int and 19509218 < tick < 1 << 63, 'runner predates G06 closure')
    t = pins['start_utc']
    require(type(t) is str and re.fullmatch(r'[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}Z', t),
            'UTC format')
    require(datetime.strptime(t, '%Y-%m-%dT%H:%M:%SZ') > datetime(2026, 12, 20, 7, 22, 25),
            'stale start')
    for key in HASHES:
        v = pins[key]
        require(type(v) is str and re.fullmatch('[a-f0-9]{64}', v) and len(set(v)) > 1 and
                v not in OLD | {sha(b''), BUSYBOX_SHA, LOADER_SHA}, key)
    require(len({pins[k] for k in HASHES}) == len(HASHES), 'non-distinct seals')
    require(argv == ARGV, 'wrong Native15 arguments')


def checked(pins):
    require(type(pins) is dict and set(pins) == set(IDENTITY+SERVER+HASHES), 'binding fields')
    for key, top in [('runner_pid', 4194304), ('server_pid', 4194304),
                     ('runner_starttime', 1 << 63), ('server_starttime', 1 << 63),
                     ('http_port', 65536)]:
        require(type(pins[key]) is int and 1 < pins[key] < top, key)
    require(pins['server_pid'] not in STALE_PIDS and pins['runner_pid'] != pins['server_pid'] and
            pins['server_starttime'] >= pins['runner_starttime'], 'server identity')
    require(pins['http_port'] == 26415, 'G07 HTTP port')
    boot = pins['host_boot_id']
    require(boot == '6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6' and str(uuid.UUID(boot)) == boot,
            'boot UUID')
    check_owner(pins['runner_pid'], pins['runner_starttime'], pins['start_utc'],
                pins['native15_sha256'], pins['launcher_sha256'], pins['argv_nul_sha256'])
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
               R_SHA=p['native15_sha256'], ARGV_SHA=p['argv_nul_sha256'],
               LAUNCHER_SHA=p['launcher_sha256'], BIND=binding_sha(p))
    block = ''.join(f'{key}={value}\n' for key, value in env.items())
    deliveries = '\n'.join(f'    delivery {name} {seal} || return 1'
                           for name, seal in PAYLOADS.items())
    header = template('capture_guards.sh.in')
    require(header.count('@BINDING@') == header.count('@DELIVERIES@') == 1, 'guard template')
    header = header.replace('@BINDING@\n', block).replace('@DELIVERIES@', deliveries)
    result = {'binding.json': canonical(p)}
    for phase in ('request', 'export'):
        name = f'{phase}_g07_capture_once.sh'
        body = header + template(f'{phase}_g04_capture_once.sh.in')
        require(body.endswith('\n') and '\r' not in body and '@BINDING@' not in body and
                '@DELIVERIES@' not in body and body.count('kill -USR2 "$P"') == int(phase == 'request'),
                'script framing')
        require(SAMPLE.rsplit('/', 1)[0] in body and 'S=$D/sample-g07' in body and
                RUNTIME in body and '/run/g07/' in body and NONCE in body and
                '01a2919ac856721f83df2f18f8c90e9c' not in body and 'sample-g05' not in body and
                'native13-physical' not in body and PREVIOUS_NONCE not in body and 'sample-g04' not in body and
                'native12-physical' not in body and 'native14-physical' not in body and
                'sample-g06' not in body and '/run/g06/' not in body and
                all(value not in body for value in STALE_NONCES), 'foreign capture identity')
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
