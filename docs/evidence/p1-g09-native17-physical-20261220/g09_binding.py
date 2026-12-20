#!/usr/bin/env python3
"""Offline G09 binding, no defaults for observations or Native17 artefact hashes."""
import argparse
from datetime import datetime
import hashlib
import json
from pathlib import Path
import re
import uuid

from g09_templates import template

HERE = Path(__file__).resolve().parent
SAMPLE = '/run/p0/p1-stock-gpu-g09-01/sample-g09'
RUNTIME = '/run/p0/p1-native17-physical-01/linux_direct16'
NONCE = '49bd56d30f5c4a7fa10b399bb32f6ee1'
PREVIOUS_NONCE = '0089827e4f0246c00ce5bacbc849f45d'
SOURCE_NONCE = '07bb8ffa632a4356a37262f90aea9920'
STALE_NONCES = (PREVIOUS_NONCE, 'fe3dd288716143e2959dcc0cf85899e8', SOURCE_NONCE, '6c57cf7f59064cb4abebe2a13b736726', '01a2919ac856721f83df2f18f8c90e9c')
G06_PIDS = frozenset((19716, 20418, 20425, 20483))
G07_PIDS = frozenset((31336, 32224, 32231, 32286))
G07_TERMINAL_SHA = '6c21b4b1a028c640317020a6df0661f84b757e604e8eb46ff4ab8ce6fac33281'
G08_PIDS = frozenset((13241, 14339, 14346, 14402))
G08_TERMINAL_SHA = 'e41d5c93b6088d584c81823519782626a4fcf53470979381a42caa14107afc16'
STALE_PIDS = G08_PIDS | G07_PIDS | G06_PIDS | {5753, 6359, 6366, 17631, 24200, 24731, 24738}
ARGV = 'bac97dca6cb8c794d19de614dfc645162689d93c29bb37a74ef52d188b313d93'
STATUS = (420, 'bb9e1feb9075e3a3e08321dd8858a848d454737341ee7571f82519a498426308')
LOADER = '/run/p0/p1-a6a743/egl/lib/ld-linux-aarch64.so.1'
LOADER_SHA = 'de9354274cf75ec36e280d3a1a072c4c5736bfb77299b1dba8a10c9ea6efbd3b'
BUSYBOX_SHA = '7d93682be37cf6ed46699f6fff546b80bf133cf8ec342c2d04bc23387f78bc34'
OLD = {G08_TERMINAL_SHA, G07_TERMINAL_SHA,
       'eebd5b6c9db4eeba084c35efc8082ebbe54bc20a27f7de98e08b42230aadb9bb',
       '1b0b2e9742104bf16596572bcd32984ffa11d139cc0e96e60da0e52a4440b6b3',
       'aae4da91376dadf4fc5fffb6687b8cbbb32d16a53c0186a61cf3a00eed31a71d',
       '6f49ceb25258694d9b6a0c16ca84900da3b6379d6a717f442d6d6bcd8b05dab6',
       '5aae28fdfff8ece7a8df532ff42dfe7629805d976da552807aa1f995d9b23a51',
       '0878ff285250143f465b0769c119f86311529b3f861525aa93f35ded00e7b2a8',
       '266e9e30b31a1b08133f851a7c0ecb68524bb52809ac1a9826800e86e76a764a',
       '507489d03991c78d26452307e45125c7698c2d9495db49ffce10e453e20383f9',
       '0e4265d31efd70bbae1c78ffae28b91d5465a3f2a42089c02828a6a3907e6f72',
       '5006e1f16284961f3c71bc80396c00c04869c507779041df25f20cf9eb801312',
       'ca2745b1bc8d5ed2547d7debea482cfcaa58040c14c1386a5e1b752652b9d1b5',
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
HASHES = ('native17_sha256', 'argv_nul_sha256', 'launcher_sha256')
PAYLOADS = {
    'readiness': 'f5982c71a4298288091f726b526f27057a577bca7a14e81b92f4508209db88c3',
    'xsetup': '1adce9a831bbe144a4c8de192e0aff3f9750b950ab0e70998a6f612a7a4b367d',
    'xorg-start': 'cbda15d2ddaf08073cfedccdf9a06e15c44fbf3966ce93e0d4bc1cb4ec8a0757',
    'clients': 'a9e9c3a378402b8150fb43fcefef0fb52c0d305901565534715bd7fc6fd61a43',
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
                native17_sha256=runtime, launcher_sha256=launcher, argv_nul_sha256=argv)
    require(type(pid) is int and 1 < pid < 4194304 and pid not in STALE_PIDS, 'runner PID')
    require(type(tick) is int and 23062311 < tick < 1 << 63, 'runner predates G08 closure')
    t = pins['start_utc']
    require(type(t) is str and re.fullmatch(r'[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}Z', t),
            'UTC format')
    require(datetime.strptime(t, '%Y-%m-%dT%H:%M:%SZ') > datetime(2026, 12, 20, 18, 49, 37),
            'stale start')
    for key in HASHES:
        v = pins[key]
        require(type(v) is str and re.fullmatch('[a-f0-9]{64}', v) and len(set(v)) > 1 and
                v not in OLD | {sha(b''), BUSYBOX_SHA, LOADER_SHA}, key)
    require(len({pins[k] for k in HASHES}) == len(HASHES), 'non-distinct seals')
    require(argv == ARGV, 'wrong Native17 arguments')


def checked(pins):
    require(type(pins) is dict and set(pins) == set(IDENTITY+SERVER+HASHES), 'binding fields')
    for key, top in [('runner_pid', 4194304), ('server_pid', 4194304),
                     ('runner_starttime', 1 << 63), ('server_starttime', 1 << 63),
                     ('http_port', 65536)]:
        require(type(pins[key]) is int and 1 < pins[key] < top, key)
    require(pins['server_pid'] not in STALE_PIDS and pins['runner_pid'] != pins['server_pid'] and
            pins['server_starttime'] > 23062311 and
            pins['server_starttime'] >= pins['runner_starttime'], 'server identity')
    require(pins['http_port'] == 26417, 'G09 HTTP port')
    boot = pins['host_boot_id']
    require(boot == '6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6' and str(uuid.UUID(boot)) == boot,
            'boot UUID')
    check_owner(pins['runner_pid'], pins['runner_starttime'], pins['start_utc'],
                pins['native17_sha256'], pins['launcher_sha256'], pins['argv_nul_sha256'])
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
               R_SHA=p['native17_sha256'], ARGV_SHA=p['argv_nul_sha256'],
               LAUNCHER_SHA=p['launcher_sha256'], BIND=binding_sha(p))
    block = ''.join(f'{key}={value}\n' for key, value in env.items())
    deliveries = '\n'.join(f'    delivery {name} {seal} || return 1'
                           for name, seal in PAYLOADS.items())
    header = template('capture_guards.sh.in')
    require(header.count('@BINDING@') == header.count('@DELIVERIES@') == 1, 'guard template')
    header = header.replace('@BINDING@\n', block).replace('@DELIVERIES@', deliveries)
    result = {'binding.json': canonical(p)}
    for phase in ('request', 'export'):
        name = f'{phase}_g09_capture_once.sh'
        body = header + template(f'{phase}_g04_capture_once.sh.in')
        require(body.endswith('\n') and '\r' not in body and '@BINDING@' not in body and
                '@DELIVERIES@' not in body and body.count('kill -USR2 "$P"') == int(phase == 'request'),
                'script framing')
        require(SAMPLE.rsplit('/', 1)[0] in body and 'S=$D/sample-g09' in body and
                RUNTIME in body and '/run/g09/' in body and NONCE in body and
                '01a2919ac856721f83df2f18f8c90e9c' not in body and 'sample-g05' not in body and
                'native13-physical' not in body and PREVIOUS_NONCE not in body and 'sample-g04' not in body and
                'native12-physical' not in body and 'native14-physical' not in body and
                'native16-physical' not in body and 'sample-g08' not in body and '/run/g08/' not in body and
                'native15-physical' not in body and 'sample-g07' not in body and '/run/g07/' not in body and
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
