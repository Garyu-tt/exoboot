#!/usr/bin/env python3
"""Prepare only a fresh v4 build from preserved, verified v3 Git bundle bytes."""
import base64
import gzip
import hashlib
import json
from pathlib import Path
import subprocess

P = Path(__file__).resolve().parent
DONOR = P.parent / 'p1-integrated-runtime-proshka-20261218-v3'
COMMIT = 'f393c2468a791dbaf3c8d740eebcc2539623e246'
TREE = 'a3a37993b2203f63f440b75341591e6fed73adf5'
BUNDLE_SHA = '13f9f3548dd88dda22dde712fc6c2a3c7f355ba68fb05d77887c4053d60efcae'
NATIVE_SHA = '3f1f7c7be93e6b8184e54e07655869568c89de43a0a239cb29a64b5749243a97'
NATIVE_COMMIT = 'e7a5e13b837786bcb0367b7455aad346ea7a8446'
NATIVE_TREE = '40b63e449af5b82355b9acc52681a5f860f4c268'


def sha(data):
    return hashlib.sha256(data).hexdigest()


def git(repo, *args):
    return subprocess.check_output(['git', '-C', str(repo), *args], timeout=60).decode().strip()


def main():
    manifest = json.loads((P / 'transfer-manifest.json').read_text(encoding='utf-8-sig'))
    assert manifest['skrillex_commit'] == COMMIT and manifest['skrillex_tree'] == TREE
    assert manifest['native_commit'] == NATIVE_COMMIT and manifest['native_tree'] == NATIVE_TREE
    assert set(manifest['files']) == {
        'build_integrated_native_runtime_v2.py', 'native_source_archive.py',
        'export_integrated_native_sources.py', 'native-source.tgz',
        'native-source-export.json', 'archive-controls-result.json', 'driver.py',
    }
    for name, item in manifest['files'].items():
        encoded = (P / (name + '.b64')).read_text(encoding='utf-8-sig').strip()
        raw = gzip.decompress(base64.b64decode(encoded, validate=True))
        assert len(raw) == item['bytes'] and sha(raw) == item['sha256']
        with (P / name).open('xb') as stream:
            stream.write(raw)
    tracked = {
        'source-full.bundle': BUNDLE_SHA,
        'build-v1/runtime/bin/linux_direct16': '1c4a1519a73cda93bf999d1f8debde4b51918b46579f44e81492257423a1a3f9',
        'build-v1/runtime/MANIFEST.json': 'e57614660f7a26f4e74c00a8002a6e10abd5d6c2bac56724497bdf401a48d6cb',
        'build-v1/integrated-runtime-arm64-addon.tar.gz': 'c920d716bbc41fbc16ab30a0f3e76a622e5919f0458fe07ab533475d504b70ae',
    }
    before = {name: sha((DONOR / name).read_bytes()) for name in tracked}
    assert before == tracked
    source_identity = [git(DONOR / 'source', 'rev-parse', 'HEAD'),
                       git(DONOR / 'source', 'rev-parse', 'HEAD^{tree}'),
                       git(DONOR / 'source', 'status', '--porcelain')]
    assert source_identity == [COMMIT, TREE, '']
    bundle = (DONOR / 'source-full.bundle').read_bytes()
    with (P / 'source-full.bundle').open('xb') as stream:
        stream.write(bundle)
    assert sha((P / 'source-full.bundle').read_bytes()) == BUNDLE_SHA
    source = P / 'source'
    assert not source.exists()
    subprocess.run(['git', 'clone', '--no-checkout', str(P / 'source-full.bundle'), str(source)],
                   check=True, timeout=120)
    git(source, 'checkout', '--detach', COMMIT)
    assert git(source, 'rev-parse', 'HEAD') == COMMIT
    assert git(source, 'rev-parse', 'HEAD^{tree}') == TREE
    assert not git(source, 'status', '--porcelain')
    assert {name: sha((DONOR / name).read_bytes()) for name in tracked} == before
    assert [git(DONOR / 'source', 'rev-parse', 'HEAD'),
            git(DONOR / 'source', 'rev-parse', 'HEAD^{tree}'),
            git(DONOR / 'source', 'status', '--porcelain')] == source_identity
    assert sha((P / 'native-source.tgz').read_bytes()) == NATIVE_SHA
    exported = json.loads((P / 'native-source-export.json').read_text())
    assert exported['sha256'] == NATIVE_SHA and exported['commit'] == NATIVE_COMMIT
    assert exported['tree'] == NATIVE_TREE and exported['immutable_git_objects_only'] is True
    receipt = dict(commit=COMMIT, tree=TREE, source_clean=True, donor_unchanged=True,
                   donor=str(DONOR), donor_identity=source_identity, donor_files=before,
                   full_bundle_bytes=len(bundle), full_bundle_sha256=BUNDLE_SHA,
                   native_archive_sha256=NATIVE_SHA, native_commit=NATIVE_COMMIT,
                   native_tree=NATIVE_TREE, transferred_files=manifest['files'],
                   physical_execution=False, network_configuration_changes=False)
    with (P / 'prepared.json').open('x') as stream:
        json.dump(receipt, stream, indent=2)
        stream.write('\n')
    print(json.dumps(receipt))


if __name__ == '__main__':
    main()
