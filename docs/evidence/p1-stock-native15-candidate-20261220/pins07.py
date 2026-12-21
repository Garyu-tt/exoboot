#!/usr/bin/env python3
"""Measure a local stock package. This step does not approve any digest."""
import argparse
import hashlib
import json
from pathlib import Path
import re

SOURCE = '4e985fba8565c2a4dc59bc5fed15eabe93185793'
TREE = '839af90ffbcf328c72bf5f238849e2574e1dc863'
BUILDER = 'd2bd6466c747e2fbc1e256562ed82cb1d83dcfba'
REFERENCE = '507489d03991c78d26452307e45125c7698c2d9495db49ffce10e453e20383f9'
OLD = 'e1a3e35e0fb2b5022ed3e56c048a6592ae02cec7a3a933ec1f2bd1e20ad513d3'
FIXED = dict(schema='native15-stock-submit-v1', source=SOURCE, tree=TREE,
             builder=BUILDER, reference_sha256=REFERENCE)
BINARY = 'runtime/bin/linux_direct16'
ARCHIVE = 'integrated-runtime-arm64-addon.tar.gz'
FILES = dict(binary=BINARY, manifest='runtime/MANIFEST.json', package=ARCHIVE,
             commands='commands.json', sums='runtime/SHA256SUMS',
             audit='fixed-cache-diagnostics-audit.json', receipt='bundle-receipt.json')
PARENT = dict(launch='launch.json', result='result.json', verified='verified.json')


def need(ok, what):
    if not ok:
        raise ValueError(what)


def unique(items):
    values = dict(items)
    need(len(values) == len(items), 'duplicate JSON key')
    return values


def parse(raw):
    return json.loads(raw, object_pairs_hook=unique)


def read(path):
    need(path.is_file() and not path.is_symlink(), 'regular input required')
    return path.read_bytes()


def sha(data):
    return hashlib.sha256(data).hexdigest()


def digest(path):
    return sha(read(path))


def seal(path, expected):
    raw = read(path)
    need(sha(raw) == expected, 'digest mismatch')
    return raw


def measurement(build=None):
    data = dict(FIXED, binary_bytes=(build / BINARY).stat().st_size if build else None)
    for mapping, location in ((FILES, build), (PARENT, build.parent if build else None)):
        for k, s in mapping.items():
            data[k+'_sha256'] = digest(location / s) if location else None
    return data


def validate(raw, expected):
    need(sha(raw) == expected, 'independent pins digest required')
    pins = parse(raw)
    need(isinstance(pins, dict) and set(pins) == set(measurement()) and
         all(pins[k] == v for k, v in FIXED.items()), 'wrong candidate')
    need(type(pins['binary_bytes']) is int and pins['binary_bytes'] > 0, 'unbound binary')
    hashes = [pins[k+'_sha256'] for k in (*FILES, *PARENT)]
    need(all(isinstance(s, str) and re.fullmatch('[a-f0-9]{64}', s) and
             len(set(s)) > 1 and s not in (OLD, REFERENCE, sha(b'')) for s in hashes)
         and len(set(hashes)) == len(hashes), 'missing, repeated or stale measurement')
    return pins


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('build', type=Path, nargs='?', help='omit to print an unusable template')
    args = cli.parse_args()
    try:
        print(json.dumps(measurement(args.build), indent=2))
    except (ValueError, OSError):
        cli.error('package incomplete')
