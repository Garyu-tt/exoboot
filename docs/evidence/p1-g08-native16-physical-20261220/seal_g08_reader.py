#!/usr/bin/env python3
"""Freeze a G08 reader from an independently checked local source contract."""
import argparse
import hashlib
import json
from pathlib import Path
import re

HERE = Path(__file__).resolve().parent
READER = 'verify_physical_g08.py'
CONTROLS = ('collect_g08_capture.py', 'g08_binding.py', 'g08_templates.py')
MODULES = CONTROLS + ('bind_g08_reader.py', 'check_collection.py', 'g08_timeline_02.py',
                      'verify_g08_client_interval.py', 'verify_g08_prefix.py', 'verify_g08_readiness.py',
                      'verify_g08_setup.py', 'verify_g08_xorg.py')
FIELDS = dict(OBSERVER='observer_sha256', NATIVE='native16_sha256',
              LAUNCHER='launcher_sha256', ARGV='argv_nul_sha256')
ARGV = '0878ff285250143f465b0769c119f86311529b3f861525aa93f35ded00e7b2a8'
STALE = {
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
        raise ValueError('incomplete or inconsistent G08 source contract')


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
            and cfg['schema'] == 'g08-offline-sources-v1' and cfg['argv_nul_sha256'] == ARGV)
    seals = cfg['sources']
    require(type(seals) is dict and set(seals) == {READER, *MODULES})
    values = [cfg[field] for field in FIELDS.values()] + list(seals.values())
    require(all(type(s) is str and re.fullmatch('[a-f0-9]{64}', s) and len(set(s)) > 1
                and s not in STALE and s != sha(b'') for s in values))
    require(len(set(values)) == len(values))
    files = {name: read((controls if name in CONTROLS else HERE)/name) for name in seals}
    require(all(sha(data) == seals[name] for name, data in files.items()))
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
    return dict(schema='g08-sealed-reader-v1', contract_sha256=contract_sha256,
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
