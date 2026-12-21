"""Make one isolated offline G09 panel analyzer from the sealed G03 sources."""
from pathlib import Path
import argparse
import hashlib

BASE = Path(__file__).resolve().parent.parent / 'p1-g03-native11-physical-20261219'
if not BASE.is_dir():
    BASE = next(p/'exoboot/docs/evidence'/BASE.name for p in Path(__file__).resolve().parents[2:4]
                if (p/'exoboot/docs/evidence'/BASE.name).is_dir())
INPUTS = (
    ('panel_geometry.py',
     '0d40ba16122b9b3497314c2e334223c6fda033710e4b903d388c1c5fc8cb6d50',
     b'07bb8ffa632a4356a37262f90aea9920', b'49bd56d30f5c4a7fa10b399bb32f6ee1',
     '4aefee7989b3cdd1e1d8d5dd630ba4da6ec8a62bdfd9735df9ce9827763fa4b9'),
    ('test_panel_geometry.py',
     '45fdcc1b2ccc6cd4ab6cf171381aa153dd316b757eec4829529a78c50bef0889',
     b'))), 991)', b'))), 993)',
     'f75f56d3b094f0035727b24ce853e6777c144b3acee67059d478ddc11da9d627'),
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
