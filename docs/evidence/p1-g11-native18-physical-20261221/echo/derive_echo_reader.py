#!/usr/bin/env python3
"""Derive a separate G11 source contract and frozen reader. No observation inputs."""
import argparse
import hashlib
import json
from pathlib import Path
import types


HERE = Path(__file__).resolve().parent
TEMPLATE = 'f69c9b9e16922e04b70d250aab8663aafe7e670f8773e4fe00654a47778aa01d'
SEALER = '0d92ea9b92fee2ef6381b965ba642ddaf49454d978893315e484bd3eff5e8f2a'
CLOSURE = '10d43a335a93323508603d2d77bc13e654b6ea5442a09b809d2148592833c28a'
FRAGMENT = 'b6bee5af54d535105db8a3cc4c12345bde552be2ece8726f221686b7cddb28e1'
COLLECTOR = 'collect_g11_capture.py'
OLD = '90258ae4a640f18c069d008543205ed11e54ad8a16273b6e1a78871542af573a'
NEW = '3955fd825a6850ad5950b349fe21854afbf14b844ca7517e914fe9f4319a6af9'


def sha(data):
    return hashlib.sha256(data).hexdigest()


def need(ok):
    if not ok:
        raise ValueError('incompatible G11 reader input')


def pinned(path, pin):
    need(path.is_file() and not path.is_symlink() and 0 < path.stat().st_size <= 65536)
    data = path.read_bytes()
    need(sha(data) == pin)
    return data


def write(path, data):
    with path.open('xb') as f:
        f.write(data)
    need(path.read_bytes() == data)


def replace_once(data, key, value):
    need(data.count(key) == 1)
    return data.replace(key, value, 1)


def revised(old):
    need(sha(old) == OLD)
    fragment = pinned(HERE/'echo_fragment.py.inc', FRAGMENT).rstrip(b'\n')
    start = b'def guest_evidence(serial):\n'
    result = replace_once(old, start, fragment + b'\n\n\n' + start)
    head = b'    rows = lines(serial)\n\n    def unique(prefix, expected=None):\n'
    result = replace_once(result, head,
                          head.replace(b'\n\n', b'\n    echo_tail = _setup_echo_tail(serial)\n\n'))
    return replace_once(result,
        b'        hits = [i for i, row in enumerate(rows) if row.startswith(prefix)]\n',
        b'        hits = [i for i, row in enumerate(rows) if row.startswith(prefix)\n'
        b"                and not (prefix == 'G11_XORG_' and i == echo_tail)]\n")


def derive(release, contract, contract_sha256, output):
    release = release.resolve()
    template = json.loads(pinned(release/'reader-sources.template.json', TEMPLATE))
    closure = pinned(release/'verify_g11_closed.py', CLOSURE)
    loader = types.ModuleType('g11_pinned_sealer')
    loader.__file__ = str(release/'seal_g11_reader.py')
    exec(compile(pinned(Path(loader.__file__), SEALER), loader.__file__, 'exec'), vars(loader))
    original = pinned(contract, contract_sha256)
    cfg = json.loads(original, object_pairs_hook=loader.unique)
    need(cfg['sources'] == template['sources'] and cfg['sources'][COLLECTOR] == OLD)
    base = loader.render(contract, contract_sha256, release)
    changed = revised(base[COLLECTOR])
    need(sha(changed) == NEW)
    raw = replace_once(original, OLD.encode(), NEW.encode())
    cfg['sources'][COLLECTOR] = NEW
    need(json.loads(raw, object_pairs_hook=loader.unique) == cfg)
    output.mkdir(mode=0o700, exist_ok=False)
    controls = output/'controls'
    controls.mkdir(mode=0o700)
    for name in loader.CONTROLS:
        write(controls/name, changed if name == COLLECTOR else base[name])
    new_contract = output/'reader-sources.json'
    write(new_contract, raw)
    frozen = output/'reader'
    receipt = loader.freeze(new_contract, sha(raw), controls, frozen)
    diff = {k for k, v in base.items() if sha(v) != receipt['files'][k]}
    need(diff == {COLLECTOR, loader.READER})
    need((frozen/loader.READER).read_bytes() == replace_once(base[loader.READER], OLD.encode(), NEW.encode()))
    write(frozen/'verify_g11_closed.py', closure)
    report = dict(schema='g11-setup-echo-reader-v1', parent_contract_sha256=contract_sha256,
                  parent_reader_sha256=sha(base[loader.READER]), parent_collector_sha256=OLD,
                  seal_g11_reader_sha256=SEALER, verify_g11_closed_sha256=CLOSURE, frozen=receipt)
    write(output/'derivation.json', (json.dumps(report, indent=2, sort_keys=True)+'\n').encode())
    return report


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    for option in ('release', 'contract', 'output'):
        p.add_argument('--'+option, required=True, type=Path)
    p.add_argument('--contract-sha256', required=True)
    try:
        report = derive(**vars(p.parse_args()))
    except (OSError, KeyError, TypeError, ValueError, RecursionError):
        p.exit(2, 'Refused unverified G11 reader derivation or non-fresh output\n')
    print(json.dumps(report, indent=2, sort_keys=True))
