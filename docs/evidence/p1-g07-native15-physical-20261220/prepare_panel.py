"""Make one isolated offline G07 panel analyzer from the sealed G03 sources."""
from pathlib import Path
import argparse
import hashlib

BASE = Path(__file__).resolve().parent.parent / 'p1-g03-native11-physical-20261219'
if not BASE.is_dir():
    BASE = Path(__file__).resolve().parents[2] / 'exoboot/docs/evidence' / BASE.name
INPUTS = (
    ('panel_geometry.py',
     '0d40ba16122b9b3497314c2e334223c6fda033710e4b903d388c1c5fc8cb6d50',
     b'07bb8ffa632a4356a37262f90aea9920', b'fe3dd288716143e2959dcc0cf85899e8',
     'c0fe3c12a1ad59b5b5d3569f7df800a2db0a70bee1d66e0deffc4921e60f9b79'),
    ('test_panel_geometry.py',
     '45fdcc1b2ccc6cd4ab6cf171381aa153dd316b757eec4829529a78c50bef0889',
     b'))), 991)', b'))), 1001)',
     'a8c72974098ef820f88343c79022b84b3b8b4d50bc9bf72126d314b824152433'),
)


def generate(target):
    files = {}
    for name, old, before, after, new in INPUTS:
        path = BASE / name
        raw = path.read_bytes()
        if path.is_symlink() or hashlib.sha256(raw).hexdigest() != old or raw.count(before) != 1:
            raise ValueError('unexpected original ' + name)
        data = raw.replace(before, after)
        if hashlib.sha256(data).hexdigest() != new:
            raise ValueError('unexpected result ' + name)
        files[name] = data
    target.mkdir(mode=0o700, exist_ok=False)
    for name, data in files.items():
        with (target / name).open('xb') as f:
            f.write(data)
        print(hashlib.sha256(data).hexdigest(), name)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('destination', type=Path)
    generate(parser.parse_args().destination)
