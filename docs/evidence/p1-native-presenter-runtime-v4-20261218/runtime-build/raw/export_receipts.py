#!/usr/bin/env python3
"""Seal the v4 package and byte-preserving command evidence after completion."""
import gzip
import hashlib
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import tarfile

sys.dont_write_bytecode = True
from native_source_archive import read_native_archive

P = Path(__file__).resolve().parent
O = P / 'build-v1'
R = O / 'runtime'
COMMIT = 'f393c2468a791dbaf3c8d740eebcc2539623e246'
TREE = 'a3a37993b2203f63f440b75341591e6fed73adf5'
NATIVE_SHA = '3f1f7c7be93e6b8184e54e07655869568c89de43a0a239cb29a64b5749243a97'


def sha(data):
    return hashlib.sha256(data).hexdigest()


def git(repo, *args):
    return subprocess.check_output(['git', '-C', str(repo), *args], timeout=60).decode().strip()


def main():
    launch = json.loads((P / 'launch.json').read_bytes())
    assert launch['complete'] and launch['exit_code'] == 0
    prepared = json.loads((P / 'prepared.json').read_bytes())
    manifest = json.loads((R / 'MANIFEST.json').read_bytes())
    receipt = json.loads((O / 'bundle-receipt.json').read_bytes())
    assert manifest['skrillex_commit'] == COMMIT and manifest['skrillex_tree'] == TREE
    assert manifest['native_source_mode'] == 'explicit-archive'
    assert manifest['native_source_archive_sha256'] == NATIVE_SHA
    assert receipt['native_source_archive_sha256'] == NATIVE_SHA
    payloads, native = read_native_archive((R / 'native-source.tgz').read_bytes(), NATIVE_SHA)
    assert native == manifest['exoboot_source']
    assert native['commit'] == prepared['native_commit'] and native['tree'] == prepared['native_tree']
    for name, content in payloads.items():
        assert (O / 'native-source' / name).read_bytes() == content
    for name in ['build_integrated_native_runtime_v2.py', 'native_source_archive.py']:
        assert sha((P / name).read_bytes()) == prepared['transferred_files'][name]['sha256']
    assert (R / 'build_integrated_runtime.py').read_bytes() == (P / 'build_integrated_native_runtime_v2.py').read_bytes()
    assert (R / 'native_source_archive.py').read_bytes() == (P / 'native_source_archive.py').read_bytes()
    assert (R / 'source.bundle').read_bytes() == (P / 'source-full.bundle').read_bytes()
    assert sha((P / 'source-full.bundle').read_bytes()) == prepared['full_bundle_sha256']
    for item in manifest['files']:
        path = R / item['path']
        data = path.read_bytes()
        assert len(data) == item['bytes'] and sha(data) == item['sha256']
        assert path.is_symlink() == ('symlink_target' in item)
        if path.is_symlink():
            assert os.readlink(path) == item['symlink_target']
    for line in (R / 'SHA256SUMS').read_bytes().decode('ascii').splitlines():
        digest, name = line.split('  ', 1)
        assert sha((R / name).read_bytes()) == digest
    binary = (R / 'bin/linux_direct16').read_bytes()
    assert len(binary) == receipt['binary_bytes'] and sha(binary) == receipt['binary_sha256']
    assert all(needle in binary for needle in [b'kind=%s cause=%s', b'resource_frames=', b'cursor_frames=', b'clear_frames='])
    archive_path = Path(receipt['archive'])
    assert archive_path == O / 'integrated-runtime-arm64-addon.tar.gz'
    archive = archive_path.read_bytes()
    assert len(archive) == receipt['bytes'] and sha(archive) == receipt['sha256']
    assert sha((R / 'MANIFEST.json').read_bytes()) == receipt['manifest_sha256']
    expected_names = {item['path'] for item in manifest['files']} | {'MANIFEST.json', 'SHA256SUMS'}
    inventory, seen = [], set()
    with tarfile.open(fileobj=io.BytesIO(archive), mode='r:gz') as package:
        for member in package:
            assert member.name in expected_names and member.name not in seen
            seen.add(member.name)
            path = R / member.name
            if member.issym():
                assert path.is_symlink() and member.linkname == os.readlink(path)
                inventory.append(dict(path=member.name, kind='symlink', target=member.linkname))
            else:
                assert member.isfile() and not path.is_symlink()
                content = package.extractfile(member).read()
                assert len(content) == member.size and content == path.read_bytes()
                inventory.append(dict(path=member.name, kind='regular', bytes=len(content), sha256=sha(content)))
    assert seen == expected_names
    names = {'prepared.json', 'launch.json', 'windows-launch.json', 'builder.stdout', 'builder.stderr',
             'transfer-manifest.json', 'build_integrated_native_runtime_v2.py', 'native_source_archive.py',
             'export_integrated_native_sources.py', 'native-source-export.json', 'archive-controls-result.json',
             'driver.py', 'prepare_v4.py', 'prepare_v4.transfer-crlf.py', 'export_receipts.py'}
    commands = json.loads((O / 'commands.json').read_bytes())
    assert len(commands) == 69
    assert commands == manifest['commands']
    names.add('build-v1/commands.json')
    for command in commands:
        for stream in ['stdout', 'stderr']:
            name = 'build-v1/' + command['name'] + '.' + stream
            assert sha((P / name).read_bytes()) == command[stream + '_sha256']
            names.add(name)
    for name in ['bundle-receipt.json', 'native-source-selection.json', 'compressed-negative-result.json',
                 'compressed-negative-location.json', 'runtime/MANIFEST.json', 'runtime/SHA256SUMS',
                 'runtime/integrated.mk', 'runtime/dependencies.json', 'runtime/atomic-dependency.json',
                 'runtime/zstd-dependency.json', 'native-source/source-manifest.json']:
        names.add('build-v1/' + name)
    source_identity = [git(P / 'source', 'rev-parse', 'HEAD'), git(P / 'source', 'rev-parse', 'HEAD^{tree}'),
                       git(P / 'source', 'status', '--porcelain')]
    assert source_identity == [COMMIT, TREE, '']
    donor = Path(prepared['donor'])
    assert {name: sha((donor / name).read_bytes()) for name in prepared['donor_files']} == prepared['donor_files']
    assert [git(donor / 'source', 'rev-parse', 'HEAD'), git(donor / 'source', 'rev-parse', 'HEAD^{tree}'),
            git(donor / 'source', 'status', '--porcelain')] == prepared['donor_identity']
    records = []
    for name in sorted(names):
        data = (P / name).read_bytes()
        records.append(dict(path=name, bytes=len(data), sha256=sha(data), text=data.decode('utf-8')))
    report = dict(schema='p1-presenter-v4-native-runtime-qualification-v1', staging=str(P),
                  source_commit=COMMIT, source_tree=TREE, source_clean=True, files_verified=True,
                  native_source_commit=native['commit'], native_source_tree=native['tree'],
                  native_source_archive_sha256=NATIVE_SHA, native_payloads_verified=7,
                  native_source_all_users_rebuilt=True, commands=69, donor_unchanged=True,
                  package_inventory=inventory, records=records, physical_execution=False)
    data = (json.dumps(report, indent=2) + '\n').encode('utf-8')
    with (P / 'qualification.json').open('xb') as stream:
        stream.write(data)
    compressed = gzip.compress(data, mtime=0)
    with (P / 'qualification.json.gz').open('xb') as stream:
        stream.write(compressed)
    exported = dict(bytes=len(data), sha256=sha(data), gzip_bytes=len(compressed),
                    gzip_sha256=sha(compressed), records=len(records), package=receipt,
                    manifest_sha256=sha((R / 'MANIFEST.json').read_bytes()),
                    sums_sha256=sha((R / 'SHA256SUMS').read_bytes()),
                    regular_archive_bytes=sum(item.get('bytes', 0) for item in inventory),
                    archive_members=len(inventory), physical_execution=False)
    with (P / 'export-receipt.json').open('x') as stream:
        json.dump(exported, stream, indent=2)
        stream.write('\n')
    print(json.dumps(exported))


if __name__ == '__main__':
    main()
