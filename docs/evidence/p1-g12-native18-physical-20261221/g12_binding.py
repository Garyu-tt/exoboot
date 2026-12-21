#!/usr/bin/env python3
"""Offline G12 binding, no defaults for observations or Native18 artefact hashes."""
import argparse
from datetime import datetime
import hashlib
import json
from pathlib import Path
import re
import uuid

from g12_templates import template

HERE = Path(__file__).resolve().parent
SAMPLE = '/run/p0/p1-stock-gpu-g12-01/sample-g12'
RUNTIME = '/run/p0/p1-native18-physical-01/linux_direct16'
NONCE = 'ba21abafcf9c488b9c9b3a4bbe0ebf1a'
PREVIOUS_NONCE = 'ebb0ce533bea77b85395bcf73884d3da'
SOURCE_NONCE = '07bb8ffa632a4356a37262f90aea9920'
STALE_NONCES = (PREVIOUS_NONCE, '26fe14f0e939436f9063d34eeaf8ad9c', '49bd56d30f5c4a7fa10b399bb32f6ee1', '0089827e4f0246c00ce5bacbc849f45d', 'fe3dd288716143e2959dcc0cf85899e8', SOURCE_NONCE, '6c57cf7f59064cb4abebe2a13b736726', '01a2919ac856721f83df2f18f8c90e9c')
G06_PIDS = frozenset((19716, 20418, 20425, 20483))
G07_PIDS = frozenset((31336, 32224, 32231, 32286))
G07_TERMINAL_SHA = '6c21b4b1a028c640317020a6df0661f84b757e604e8eb46ff4ab8ce6fac33281'
G08_PIDS = frozenset((13241, 14339, 14346, 14402))
G08_TERMINAL_SHA = 'e41d5c93b6088d584c81823519782626a4fcf53470979381a42caa14107afc16'
G09_PIDS = frozenset((458, 1787, 1794, 1849))
G09_TERMINAL_SHA = 'ea3cb43074ce8b0d4ca2628a259046cbd7ad496b63711336b1a4a9b76d6cc872'
G10_PIDS = frozenset((18722, 20305, 20312, 20368))
G10_TERMINAL_SHA = '085c144654115f080a033f29752598f3358ce9cd69068c5ac84bce452effacda'
G11_PIDS = frozenset((9027, 10716, 10723, 10824))
G11_TERMINAL_SHA = 'dc78869547d8aab1fe00a6628cb32180f4f19be7a396754e3f8773c9654074a2'
STALE_PIDS = G11_PIDS | G10_PIDS | G09_PIDS | G08_PIDS | G07_PIDS | G06_PIDS | {5753, 6359, 6366, 17631, 24200, 24731, 24738}
ARGV = 'e934119d1462ff0e4f7a541caae6317910136855302267ab070fb413770d3264'
STATUS = (420, '6b8f435729e624613fbab70b87d08f1c8890a989f24a54a13a81c2421eb8b648')
LOADER = '/run/p0/p1-a6a743/egl/lib/ld-linux-aarch64.so.1'
LOADER_SHA = 'de9354274cf75ec36e280d3a1a072c4c5736bfb77299b1dba8a10c9ea6efbd3b'
BUSYBOX_SHA = '7d93682be37cf6ed46699f6fff546b80bf133cf8ec342c2d04bc23387f78bc34'
OLD = {
    '5d70580eeaa8084555e14efdab7f152268210246790762e5735d535c0ea1a28f',
    '5fc35e27029efc62a6eefac88af73a7e8bc4e1910e9b6b817bbe2b2133df531f',
    '203cd8a82bc4cf56bf3e9a811d9494d15a8d1743fd1e737c257219bf2d4dbacd',
    'dc78869547d8aab1fe00a6628cb32180f4f19be7a396754e3f8773c9654074a2',
    '47a313c45b2ce77e9512d8c4874687c6637590fd9d25e4a6d0b6964a6199ddbb',
    'ce278418fc8a3c34c1034ef63d7548e6a41424c99e01a64610cfaa3913e08600',
    'ca5d8113ec422a4b31aa226d7ec2e5acc1373166fd3e1b153f849669bf0bc664',
    '668d6505347a2dc53bdfe00ae6d9be37d4e4d26980d940da56731ae061be9ea2',
    '9053c34efe6f605240403a5704120dbe828dbccd65dbb714d2a77214ddacdbb7',
    '6e0a16338a050f918c2035d5f618ba395d68b2a47f06127887a1aa810530781d',
    '8fd34c4f5784142503e7e8e7729d0c69f1457d9d97c2c4542137bf67e8d5c350',
    'e2e5459b948f55a9e9580966a9fac3fafe634d4526ad7121f93b4f740482e8cb',
    '7fc6b8e069c3d1e527b14923c21eabb594040efbdc3a306a52cf370a5d417e1d',
    '085c144654115f080a033f29752598f3358ce9cd69068c5ac84bce452effacda',
    'dd4356291410fbfe40e85fe70690b7fae478cf67e5d32f99331e4d57efeba628',
       '82f1978939e357e75ad7b889252c17992ee7d26d2f84d9b771ec7bf863154d49',
       'ea3cb43074ce8b0d4ca2628a259046cbd7ad496b63711336b1a4a9b76d6cc872',
       '37d9f179c1bb887e1cc61c00b986ca185fef836c0eafd815e64e1af0eebaaae3',
       'bac97dca6cb8c794d19de614dfc645162689d93c29bb37a74ef52d188b313d93',
       'b30389c6d00ea00b057dbc7ff28c1e38945be3bfcafb567c74f8ca54eafdb016',
       '51a2a74fb34e081703cd69869370bf60786fdb3e4b673059d727ded2c4d639e1',
       '9ebe719a70107be986e2eee91edf9c30c4ab38beaea1dabac0bc8c7b0b903a41',
       'f29d1b6878dcbeec283fad6b6f62541078f9262f00894f080164f924051beb5b',
       G08_TERMINAL_SHA, G07_TERMINAL_SHA,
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
HASHES = ('native18_sha256', 'argv_nul_sha256', 'launcher_sha256')
PAYLOADS = {
    'readiness': 'e56903cbac196f420bfda4d202bd9f1acd6c778da7fec6407975a80b9f55d18b',
    'xsetup': '1df4e7cac3e90346774fe031184f3f675779c2099fb952806bf72e8669b14b66',
    'xorg-start': '0a995d07363ef00eda86299cf35fbc3d9e12c5ede1855123815f815a06bf45e7',
    'clients': '82aa9a2654df36bad54ab844a4bc8eeb5ad92f70ab902626ba5dcb037398f907',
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
                native18_sha256=runtime, launcher_sha256=launcher, argv_nul_sha256=argv)
    require(type(pid) is int and 1 < pid < 4194304 and pid not in STALE_PIDS, 'runner PID')
    require(type(tick) is int and 28777576 < tick < 1 << 63, 'runner predates G11 closure')
    t = pins['start_utc']
    require(type(t) is str and re.fullmatch(r'[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}Z', t),
            'UTC format')
    require(datetime.strptime(t, '%Y-%m-%dT%H:%M:%SZ') > datetime(2026, 12, 21, 12, 39, 14),
            'stale start')
    for key in HASHES:
        v = pins[key]
        require(type(v) is str and re.fullmatch('[a-f0-9]{64}', v) and len(set(v)) > 1 and
                v not in OLD | {sha(b''), BUSYBOX_SHA, LOADER_SHA}, key)
    require(len({pins[k] for k in HASHES}) == len(HASHES), 'non-distinct seals')
    require(argv == ARGV, 'wrong Native18 arguments')


def checked(pins):
    require(type(pins) is dict and set(pins) == set(IDENTITY+SERVER+HASHES), 'binding fields')
    for key, top in [('runner_pid', 4194304), ('server_pid', 4194304),
                     ('runner_starttime', 1 << 63), ('server_starttime', 1 << 63),
                     ('http_port', 65536)]:
        require(type(pins[key]) is int and 1 < pins[key] < top, key)
    require(pins['server_pid'] not in STALE_PIDS and pins['runner_pid'] != pins['server_pid'] and
            pins['server_starttime'] > 28777576 and
            pins['server_starttime'] >= pins['runner_starttime'], 'server identity')
    require(pins['http_port'] == 26420, 'G12 HTTP port')
    boot = pins['host_boot_id']
    require(boot == '6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6' and str(uuid.UUID(boot)) == boot,
            'boot UUID')
    check_owner(pins['runner_pid'], pins['runner_starttime'], pins['start_utc'],
                pins['native18_sha256'], pins['launcher_sha256'], pins['argv_nul_sha256'])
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
               R_SHA=p['native18_sha256'], ARGV_SHA=p['argv_nul_sha256'],
               LAUNCHER_SHA=p['launcher_sha256'], BIND=binding_sha(p))
    block = ''.join(f'{key}={value}\n' for key, value in env.items())
    deliveries = '\n'.join(f'    delivery {name} {seal} || return 1'
                           for name, seal in PAYLOADS.items())
    header = template('capture_guards.sh.in')
    require(header.count('@BINDING@') == header.count('@DELIVERIES@') == 1, 'guard template')
    header = header.replace('@BINDING@\n', block).replace('@DELIVERIES@', deliveries)
    result = {'binding.json': canonical(p)}
    for phase in ('request', 'export'):
        name = f'{phase}_g12_capture_once.sh'
        body = header + template(f'{phase}_g04_capture_once.sh.in')
        require(body.endswith('\n') and '\r' not in body and '@BINDING@' not in body and
                '@DELIVERIES@' not in body and body.count('kill -USR2 "$P"') == int(phase == 'request'),
                'script framing')
        require(SAMPLE.rsplit('/', 1)[0] in body and 'S=$D/sample-g12' in body and
                RUNTIME in body and '/run/g12/' in body and NONCE in body and
                '01a2919ac856721f83df2f18f8c90e9c' not in body and 'sample-g05' not in body and
                'native13-physical' not in body and PREVIOUS_NONCE not in body and 'sample-g04' not in body and
                'native12-physical' not in body and 'native14-physical' not in body and
                'native17-physical' not in body and 'sample-g11' not in body and '/run/g11/' not in body and
                'sample-g10' not in body and '/run/g10/' not in body and
                'sample-g09' not in body and '/run/g09/' not in body and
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
