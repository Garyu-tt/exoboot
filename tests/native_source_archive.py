#!/usr/bin/env python3
"""Controls for immutable native exports, archive rejection and paired CLI pins."""
import argparse
import copy
import gzip
import hashlib
import io
import json
from pathlib import Path
import subprocess
import sys
import tarfile

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools/p1'))
import native_source_archive as source
from export_integrated_native_sources import export_native_sources


def archive(entries):
    raw = io.BytesIO()
    with tarfile.open(fileobj=raw, mode='w', format=tarfile.USTAR_FORMAT) as stream:
        for name, data, kind in entries:
            item = tarfile.TarInfo(name); item.mode = 0o644; item.mtime = 0
            item.type = kind; item.size = len(data) if kind == tarfile.REGTYPE else 0
            if kind in (tarfile.SYMTYPE, tarfile.LNKTYPE):
                item.linkname = '../outside'
            stream.addfile(item, io.BytesIO(data) if item.isfile() else None)
    return gzip.compress(raw.getvalue(), mtime=0)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--legacy-archive', type=Path, required=True)
    parser.add_argument('--candidate-archive', type=Path, required=True)
    parser.add_argument('--artifacts', type=Path, required=True)
    args = parser.parse_args()
    out = args.artifacts.resolve(); out.mkdir(exist_ok=False)
    cases = []

    def checked(name, operation):
        try:
            details = operation()
        except Exception as error:
            cases.append(dict(name=name, passed=False, error=repr(error)))
            (out / 'result.json').write_text(json.dumps(cases, indent=2) + '\n')
            raise
        cases.append(dict(name=name, passed=True, details=details))

    legacy = args.legacy_archive.read_bytes()
    candidate = args.candidate_archive.read_bytes()
    legacy_sha = '670a78a4eb07ffb3c861e49c3364bff4a3752eeaa5f5c99e0f426efdabed9b19'

    def legacy_control():
        data, manifest = source.read_native_archive(legacy, legacy_sha, allow_legacy=True)
        assert manifest['commit'] == '9d8d0e68abaf08244226405255348e5a50bc61e0'
        assert len(data) == 8
        return dict(sha256=source.sha256(legacy), files=len(manifest['files']))

    checked('original-default-sealed-archive', legacy_control)
    payloads, manifest = source.read_native_archive(candidate, source.sha256(candidate))
    checked('explicit-export-seven-files', lambda: dict(sha256=source.sha256(candidate), commit=manifest['commit'], tree=manifest['tree']))

    def rejected(name, data, digest=None):
        destination = out / ('rejected-' + name)
        try:
            source.unpack_native_source(data, digest or source.sha256(data), destination)
        except (ValueError, OSError, EOFError, tarfile.TarError):
            assert not destination.exists()
            return dict(refused=True, output_created=False)
        raise AssertionError('malformed native source accepted: ' + name)

    def reject(name, data, digest=None):
        checked(name, lambda: rejected(name, data, digest))

    def packed(data):
        return archive([(n, b, tarfile.REGTYPE) for n, b in sorted(data.items())])

    def manifest_change(change):
        value = copy.deepcopy(manifest); change(value)
        data = dict(payloads)
        data['source-manifest.json'] = json.dumps(value).encode()
        return packed(data)

    reject('wrong-archive-sha', candidate, '0' * 64)
    reject('truncated-gzip', candidate[:-4])
    reject('compressed-size-bound', b'x' * (source.MAX_ARCHIVE_BYTES + 1))
    reject('expanded-size-bound', gzip.compress(bytes(source.MAX_TAR_BYTES + 1), mtime=0))
    reject('explicit-legacy-without-new-export', legacy)
    entries = [(n, b, tarfile.REGTYPE) for n, b in sorted(payloads.items())]
    reject('duplicate-member', archive(entries + [entries[0]]))
    reject('missing-member', archive(entries[1:]))
    reject('extra-member', archive(entries + [('untracked.c', b'not from Git', tarfile.REGTYPE)]))
    reject('traversal-member', archive(entries + [('../outside', b'x', tarfile.REGTYPE)]))
    reject('absolute-member', archive(entries + [('/outside', b'x', tarfile.REGTYPE)]))
    for label, kind in [('symlink-member', tarfile.SYMTYPE), ('hardlink-member', tarfile.LNKTYPE)]:
        reject(label, archive([(entries[0][0], b'', kind)] + entries[1:]))
    changed = dict(payloads); changed[source.NATIVE_FILES[0]] += b'\r\nmutation\n'
    reject('source-bytes-changed', packed(changed))
    changed = dict(payloads); changed['source-manifest.json'] = b'[]'
    reject('manifest-not-object', packed(changed))
    changed['source-manifest.json'] = b'{"commit":"0","commit":"1"}'
    reject('duplicate-json-key', packed(changed))
    reject('unrecorded-tree', manifest_change(lambda m: m.update(tree='g' * 40)))
    reject('unrecorded-commit', manifest_change(lambda m: m.update(commit='0' * 39)))
    reject('false-immutable-claim', manifest_change(lambda m: m.update(immutable_git_objects_only=False)))
    reject('wrong-schema', manifest_change(lambda m: m.update(schema='unknown')))
    reject('missing-manifest-entry', manifest_change(lambda m: m['files'].pop()))
    reject('duplicate-manifest-entry', manifest_change(lambda m: m['files'].__setitem__(1, m['files'][0])))
    reject('wrong-source-size', manifest_change(lambda m: m['files'][0].update(bytes=True)))
    reject('wrong-source-sha', manifest_change(lambda m: m['files'][0].update(sha256='0' * 64)))
    reject('wrong-source-git-blob', manifest_change(lambda m: m['files'][0].update(git_blob='0' * 40)))
    reject('wrong-source-git-path', manifest_change(lambda m: m['files'][0].update(git_path='other/source.c')))

    repo = out / 'fixture-repository'; repo.mkdir()
    native = repo / 'tools/p1'; native.mkdir(parents=True)
    originals = {}
    for name in source.NATIVE_FILES:
        data = b'original Git bytes: ' + name.encode() + b'\r\n\0tail\n'
        (native / name).write_bytes(data); originals[name] = data

    def git(*args):
        return subprocess.check_output(['git', '-C', str(repo), *args], stderr=subprocess.PIPE)

    git('init', '-q'); git('add', 'tools')
    git('-c', 'user.name=Native archive fixture', '-c', 'user.email=fixture@example.invalid',
        'commit', '-qm', 'Frozen source fixture')
    commit = git('rev-parse', 'HEAD').decode().strip()
    tree = git('rev-parse', 'HEAD^{tree}').decode().strip()
    (native / source.NATIVE_FILES[0]).write_bytes(b'dirty checkout content')
    (native / source.NATIVE_FILES[1]).unlink()
    (native / 'untracked.c').write_bytes(b'untracked')
    dirty_before = git('status', '--porcelain')

    def immutable_export():
        first, second = out / 'export-one.tgz', out / 'export-two.tgz'
        one = export_native_sources(repo, commit, tree, first)
        two = export_native_sources(repo, commit, tree, second)
        assert first.read_bytes() == second.read_bytes() and one['sha256'] == two['sha256']
        restored, value = source.read_native_archive(first.read_bytes(), one['sha256'])
        for entry in value['files']:
            name = entry['path']; assert restored[name] == originals[name]
            assert git('rev-parse', tree + ':' + entry['git_path']).decode().strip() == entry['git_blob']
        assert git('status', '--porcelain') == dirty_before
        return dict(files=len(value['files']), deterministic=True, dirty_checkout_ignored=True, cr_nul_bytes_preserved=True)

    checked('immutable-all-seven-export', immutable_export)

    def reject_export(name, expected_tree, target):
        before = target.read_bytes() if target.exists() else None
        try:
            export_native_sources(repo, commit, expected_tree, target)
        except (ValueError, OSError):
            assert (target.read_bytes() if target.exists() else None) == before
            return dict(refused=True, existing_output_unchanged=True)
        raise AssertionError('export should have refused: ' + name)

    checked('wrong-freeze-tree', lambda: reject_export('wrong-freeze-tree', '0' * 40, out / 'wrong-tree.tgz'))
    checked('existing-output-preserved', lambda: reject_export('existing-output-preserved', tree, out / 'export-one.tgz'))

    builder = ROOT / 'tools/p1/build_integrated_native_runtime_v2.py'
    for index, extra in enumerate([
            ['--native-source-archive', str(args.candidate_archive)],
            ['--native-source-sha256', source.sha256(candidate)],
            ['--native-source-archive', str(args.candidate_archive), '--native-source-sha256', 'z' * 64],
            ['--native-source-archive', str(args.candidate_archive), '--native-source-sha256', '0' * 63]]):
        def malformed_cli(index=index, extra=extra):
            target = out / ('must-not-create-' + str(index))
            argv = [sys.executable, '-B', str(builder), '--source', str(out / 'absent-source'),
                    '--commit', '0' * 40, '--tree', '0' * 40,
                    '--source-bundle', str(out / 'absent-bundle'), '--source-bundle-sha256', '0' * 64,
                    '--output-dir', str(target)] + extra
            result = subprocess.run(argv, capture_output=True, timeout=10)
            (out / ('cli-' + str(index) + '.stdout')).write_bytes(result.stdout)
            (out / ('cli-' + str(index) + '.stderr')).write_bytes(result.stderr)
            assert result.returncode == 2 and b'error:' in result.stderr and not target.exists()
            return dict(argv=argv, exit_code=result.returncode, output_created=False,
                        stdout_sha256=source.sha256(result.stdout), stderr_sha256=source.sha256(result.stderr))
        checked('paired-cli-refusal-' + str(index), malformed_cli)

    result = dict(schema='p1-native-source-archive-controls-v1', cases=len(cases), passed=len(cases),
                  legacy_archive_sha256=legacy_sha, candidate_archive_sha256=source.sha256(candidate),
                  source_files={str(p.relative_to(ROOT)): source.sha256(p.read_bytes()) for p in
                    [ROOT / 'tools/p1/native_source_archive.py', ROOT / 'tools/p1/export_integrated_native_sources.py',
                     builder, Path(__file__).resolve()]}, records=cases, physical_execution=False)
    (out / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(dict(cases=len(cases), passed=len(cases), physical_execution=False)))


if __name__ == '__main__':
    main()
