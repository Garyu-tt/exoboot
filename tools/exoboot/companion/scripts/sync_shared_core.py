#!/usr/bin/env python3
"""Check or copy the single canonical C interface into an isolated Exoboot tree.

This is a source operation. It never starts a compiler or accesses a device.
Default is read-only; --write replaces only the explicitly named mirror files.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import tempfile

ROOT = Path(__file__).resolve().parent.parent
NAMES = ('core.h', 'core.c', 'catalog.h', 'catalog.c', 'setup_catalog.h',
         'setup_catalog.c', 'setup_catalog.inc', 'theme.h', 'theme.c',
         'wire.h', 'wire.c', 'zephyr_interface.h', 'zephyr_interface.c')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--exoboot-tree', type=Path, required=True)
    parser.add_argument('--write', action='store_true')
    args = parser.parse_args()
    upstream = args.exoboot_tree.resolve()
    if not (upstream / 'exoboot/remote/meapi_admin.h').is_file():
        raise SystemExit('Expected an existing Exoboot source tree')
    source = ROOT / 'shared/exo_ui'
    destination = upstream / 'exoboot/interface'
    if args.write:
        destination.mkdir(parents=True, exist_ok=True)
    entries = []
    for name in NAMES:
        data = (source / name).read_bytes()
        target = destination / name
        if args.write and (not target.is_file() or target.read_bytes() != data):
            fd, temporary = tempfile.mkstemp(prefix='.shared-', dir=destination)
            try:
                with os.fdopen(fd, 'wb') as stream:
                    stream.write(data)
                    stream.flush()
                    os.fsync(stream.fileno())
                os.chmod(temporary, 0o644)
                os.replace(temporary, target)
            finally:
                if os.path.exists(temporary):
                    os.unlink(temporary)
        matches = target.is_file() and target.read_bytes() == data
        entries.append({'file': name, 'bytes': len(data),
                        'sha256': hashlib.sha256(data).hexdigest(), 'identical': matches})
    result = {'canonical': 'shared/exo_ui', 'mirror': 'exoboot/interface',
              'operation': 'write-and-verify' if args.write else 'read-only-check',
              'identical': all(row['identical'] for row in entries), 'files': entries}
    print(json.dumps(result, indent=2))
    if not result['identical']:
        raise SystemExit(1)


if __name__ == '__main__':
    main()
