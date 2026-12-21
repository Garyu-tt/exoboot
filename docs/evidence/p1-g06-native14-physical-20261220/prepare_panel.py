"""Make one isolated offline G06 panel analyzer from the sealed G03 sources."""
from pathlib import Path
import argparse
import hashlib

BASE = Path(__file__).resolve().parent.parent / 'p1-g03-native11-physical-20261219'
INPUTS = (
    ('panel_geometry.py',
     '0d40ba16122b9b3497314c2e334223c6fda033710e4b903d388c1c5fc8cb6d50',
     b'07bb8ffa632a4356a37262f90aea9920', b'6c57cf7f59064cb4abebe2a13b736726',
     '26a6a4f316b387fbaec707ce7fb6dd731f7ff830a1d680a6896881e6ed24b3f0'),
    ('test_panel_geometry.py',
     '45fdcc1b2ccc6cd4ab6cf171381aa153dd316b757eec4829529a78c50bef0889',
     b'))), 991)', b'))), 972)',
     'd14e5eecb740be777663f74b2ece07ffec2f23e4a53b51e1613b842329b4d02e'),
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
