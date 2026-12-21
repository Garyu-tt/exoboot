"""Make one isolated offline G08 panel analyzer from the sealed G03 sources."""
from pathlib import Path
import argparse
import hashlib

BASE = Path(__file__).resolve().parent.parent / 'p1-g03-native11-physical-20261219'
if not BASE.is_dir():
    BASE = Path(__file__).resolve().parents[2] / 'exoboot/docs/evidence' / BASE.name
INPUTS = (
    ('panel_geometry.py',
     '0d40ba16122b9b3497314c2e334223c6fda033710e4b903d388c1c5fc8cb6d50',
     b'07bb8ffa632a4356a37262f90aea9920', b'0089827e4f0246c00ce5bacbc849f45d',
     '823a6f8d57ee1ed43e0462a889f95edecd76b88f01e510fd8241866ca6233a1e'),
    ('test_panel_geometry.py',
     '45fdcc1b2ccc6cd4ab6cf171381aa153dd316b757eec4829529a78c50bef0889',
     b'))), 991)', b'))), 980)',
     '2029473bd882098e5e26bec47206dcc5920a919edd2794284310450ce046df32'),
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
