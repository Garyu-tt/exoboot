#!/usr/bin/env python3
"""One bounded v4 build; a foreground wsl.exe holds its distribution alive."""
import datetime
import hashlib
import json
from pathlib import Path
import subprocess
import time

P = Path(__file__).resolve().parent
BUILDER_SHA = '2d4a5e9776a6cabdea1c794799898940dde4bc21920ec74ffe5d9180d10e111f'
HELPER_SHA = '54185802ea7cb699ef1e7b36f3ff4956eb1fd4f201169d537011ad6afa2dea8a'
NATIVE_SHA = '3f1f7c7be93e6b8184e54e07655869568c89de43a0a239cb29a64b5749243a97'
COMMIT = 'f393c2468a791dbaf3c8d740eebcc2539623e246'
TREE = 'a3a37993b2203f63f440b75341591e6fed73adf5'


def main():
    builder = P / 'build_integrated_native_runtime_v2.py'
    assert hashlib.sha256(builder.read_bytes()).hexdigest() == BUILDER_SHA
    assert hashlib.sha256((P / 'native_source_archive.py').read_bytes()).hexdigest() == HELPER_SHA
    assert hashlib.sha256((P / 'native-source.tgz').read_bytes()).hexdigest() == NATIVE_SHA
    prepared = json.loads((P / 'prepared.json').read_text())
    assert prepared['commit'] == COMMIT and prepared['tree'] == TREE
    assert prepared['source_clean'] and prepared['donor_unchanged']
    argv = ['python3', '-B', str(builder), '--source', str(P / 'source'), '--commit', COMMIT,
            '--tree', TREE, '--source-bundle', str(P / 'source-full.bundle'),
            '--source-bundle-sha256', prepared['full_bundle_sha256'],
            '--native-source-archive', str(P / 'native-source.tgz'),
            '--native-source-sha256', NATIVE_SHA,
            '--output-dir', str(P / 'build-v1'), '--compressed-base',
            str(P.parent / 'p1-compressed-rootfs-proshka-20261218-v1/ubuntu-desktop.skrz'),
            '--compressed-original-sha256',
            '32cf6249beec88a14072c836c8da97bfd145e6f7ecbd71a21310e3988010b202', '--package']
    record = dict(argv=argv, cwd=str(P), source_commit=COMMIT, source_tree=TREE,
                  builder_sha256=BUILDER_SHA, helper_sha256=HELPER_SHA,
                  native_source_archive_sha256=NATIVE_SHA,
                  started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),
                  physical_execution=False, complete=False, timeout_seconds=1200)
    with (P / 'launch.json').open('x') as stream:
        json.dump(record, stream, indent=2)
    start = time.monotonic()
    try:
        with (P / 'builder.stdout').open('xb') as out, (P / 'builder.stderr').open('xb') as err:
            result = subprocess.run(argv, cwd=P, stdout=out, stderr=err, timeout=1200)
        record['exit_code'] = result.returncode
    except Exception as error:
        record['error'] = repr(error)
        raise
    finally:
        record.update(complete=True, elapsed_monotonic_seconds=time.monotonic() - start,
                      ended_utc=datetime.datetime.now(datetime.timezone.utc).isoformat())
        temporary = P / 'launch.complete.json'
        with temporary.open('x') as stream:
            json.dump(record, stream, indent=2)
        temporary.replace(P / 'launch.json')
    return record['exit_code']


if __name__ == '__main__':
    raise SystemExit(main())
