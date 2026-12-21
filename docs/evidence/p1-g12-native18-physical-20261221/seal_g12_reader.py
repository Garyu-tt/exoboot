#!/usr/bin/env python3
"""Freeze a G12 reader from an independently checked local source contract."""
import argparse
import hashlib
import json
from pathlib import Path
import re

HERE = Path(__file__).resolve().parent
READER = 'verify_physical_g12.py'
CONTROLS = ('collect_g12_capture.py', 'g12_binding.py', 'g12_templates.py')
MODULES = CONTROLS + ('bind_g12_reader.py', 'check_collection.py', 'g12_timeline_02.py',
                      'verify_g12_client_interval.py', 'verify_g12_prefix.py', 'verify_g12_readiness.py',
                      'verify_g12_setup.py', 'verify_g12_xorg.py')
FIELDS = dict(OBSERVER='observer_sha256', NATIVE='native18_sha256',
              LAUNCHER='launcher_sha256', ARGV='argv_nul_sha256')
ARGV = 'e934119d1462ff0e4f7a541caae6317910136855302267ab070fb413770d3264'
STALE = {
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

    'eebd5b6c9db4eeba084c35efc8082ebbe54bc20a27f7de98e08b42230aadb9bb',
    'e41d5c93b6088d584c81823519782626a4fcf53470979381a42caa14107afc16',
    '1b0b2e9742104bf16596572bcd32984ffa11d139cc0e96e60da0e52a4440b6b3',
    'aae4da91376dadf4fc5fffb6687b8cbbb32d16a53c0186a61cf3a00eed31a71d',
    '6f49ceb25258694d9b6a0c16ca84900da3b6379d6a717f442d6d6bcd8b05dab6',
    '5aae28fdfff8ece7a8df532ff42dfe7629805d976da552807aa1f995d9b23a51',
    '0878ff285250143f465b0769c119f86311529b3f861525aa93f35ded00e7b2a8',
    '266e9e30b31a1b08133f851a7c0ecb68524bb52809ac1a9826800e86e76a764a',
    '5006e1f16284961f3c71bc80396c00c04869c507779041df25f20cf9eb801312',
    '507489d03991c78d26452307e45125c7698c2d9495db49ffce10e453e20383f9',
    '0e4265d31efd70bbae1c78ffae28b91d5465a3f2a42089c02828a6a3907e6f72',
    '26f76d3e0745f7d3c15db9054996219615eafbc18f1859a008dafbeb7b98f9a7',
    '6c21b4b1a028c640317020a6df0661f84b757e604e8eb46ff4ab8ce6fac33281',
    'a477271d8234e8402d311b588effaa22afc451e69c9f283fef15370b7e6d8a7a',
    'b74afc5449ee0cf552bdb9e7f08544275883d7daf1a144507b00ceffa53405e3',
}


def require(condition):
    if not condition:
        raise ValueError('incomplete or inconsistent G12 source contract')


def unique(items):
    obj = dict(items)
    require(len(items) == len(obj))
    return obj


def sha(raw):
    return hashlib.sha256(raw).hexdigest()


def read(path):
    require(path.is_file() and not path.is_symlink() and 0 < path.stat().st_size <= 65536)
    with path.open('rb') as source:
        data = source.read(65537)
    require(0 < len(data) <= 65536)
    return data


def render(contract, contract_sha256, controls):
    raw = read(contract)
    require(sha(raw) == contract_sha256)
    cfg = json.loads(raw.decode('ascii'), object_pairs_hook=unique)
    require(type(cfg) is dict and set(cfg) == {'schema', 'sources', *FIELDS.values()}
            and cfg['schema'] == 'g12-offline-sources-v1' and cfg['argv_nul_sha256'] == ARGV)
    seals = cfg['sources']
    require(type(seals) is dict and set(seals) == {READER, *MODULES})
    values = [cfg[field] for field in FIELDS.values()] + list(seals.values())
    require(all(type(s) is str and re.fullmatch('[a-f0-9]{64}', s) and len(set(s)) > 1
                and s not in STALE and s != sha(b'') for s in values))
    require(len(set(values)) == len(values))
    files = {name: read((controls if name in CONTROLS else HERE)/name) for name in seals}
    require(all(sha(data) == seals[name] for name, data in files.items()))
    require(b"raise ValueError('G12 requires the sealed G02 image')" not in files['g12_binding.py'])
    source = files[READER].decode('ascii')
    replacements = {key: repr(cfg[field]) for key, field in FIELDS.items()}
    replacements['CODE'] = json.dumps({k: seals[k] for k in MODULES}, sort_keys=True, indent=4)
    for key, value in replacements.items():
        token = '\n' + key + ' = None\n'
        require(source.count(token) == 1)
        source = source.replace(token, '\n' + key + ' = ' + value + '\n')
    files[READER] = source.encode('ascii')
    return files


def freeze(contract, contract_sha256, controls, output):
    files = render(contract, contract_sha256, controls)
    output.mkdir(mode=0o700, exist_ok=False)
    for name, data in files.items():
        with (output/name).open('xb') as f:
            f.write(data)
        require(read(output/name) == data)
    return dict(schema='g12-sealed-reader-v1', contract_sha256=contract_sha256,
                files={k: sha(data) for k, data in sorted(files.items())})


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument('--contract', type=Path, required=True)
    parser.add_argument('--contract-sha256', required=True)
    parser.add_argument('--controls', type=Path, default=HERE)
    parser.add_argument('--output', type=Path, required=True)
    try:
        result = freeze(**vars(parser.parse_args()))
    except (OSError, ValueError, TypeError, RecursionError):
        print(json.dumps(dict(sealed=False)))
        raise SystemExit(2)
    print(json.dumps(result, indent=2))
