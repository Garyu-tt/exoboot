"""Make one isolated offline G05 panel analyzer from the sealed G03 sources."""
from pathlib import Path
import argparse
import hashlib

BASE = Path(__file__).resolve().parent.parent / 'p1-g03-native11-physical-20261219'
INPUTS = (
    ('panel_geometry.py',
     '0d40ba16122b9b3497314c2e334223c6fda033710e4b903d388c1c5fc8cb6d50',
     b'07bb8ffa632a4356a37262f90aea9920', b'01a2919ac856721f83df2f18f8c90e9c',
     '1a3154857040de25fc446b55966bfb19ac827d5a6f53b828a0acb5386cac356a'),
    ('test_panel_geometry.py',
     '45fdcc1b2ccc6cd4ab6cf171381aa153dd316b757eec4829529a78c50bef0889',
     b'))), 991)', b'))), 978)',
     '6503d6d6d646d1b04ce9ffd8264963c0ec37fc0f4ee86d15088c343ae428e9cd'),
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
