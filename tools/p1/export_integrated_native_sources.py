#!/usr/bin/env python3
"""Export all seven native inputs from one immutable Exoboot commit/tree."""
import argparse
import gzip
import io
import json
from pathlib import Path
import subprocess
import sys
import tarfile

sys.dont_write_bytecode = True
from native_source_archive import NATIVE_FILES, SCHEMA, git_blob, read_native_archive, sha256


def export_native_sources(repository, ref, expected_tree, output):
    repository = Path(repository).resolve()

    def git(*args):
        return subprocess.check_output(['git', '-C', str(repository), *args])

    commit = git('rev-parse', '--verify', ref + '^{commit}').decode('ascii').strip()
    tree = git('rev-parse', commit + '^{tree}').decode('ascii').strip()
    if tree != expected_tree:
        raise ValueError('native-source tree differs from the requested freeze')
    payloads, files = {}, []
    for name in sorted(NATIVE_FILES):
        path = 'tools/p1/' + name
        entry = git('ls-tree', '-z', commit, '--', path)
        metadata, actual_path = entry[:-1].split(b'\t', 1)
        mode, kind, blob = metadata.decode('ascii').split()
        if actual_path.decode('ascii') != path or mode != '100644' or kind != 'blob':
            raise ValueError('native source must be a tracked regular source file: ' + path)
        content = git('cat-file', 'blob', blob)
        if git_blob(content) != blob:
            raise ValueError('native-source Git blob verification failed: ' + path)
        payloads[name] = content
        files.append(dict(path=name, git_path=path, bytes=len(content),
                          sha256=sha256(content), git_blob=blob))
    manifest = dict(schema=SCHEMA, commit=commit, tree=tree,
                    immutable_git_objects_only=True, files=files)
    payloads['source-manifest.json'] = (json.dumps(manifest, indent=2) + '\n').encode('utf-8')
    buffer = io.BytesIO()
    with tarfile.open(fileobj=buffer, mode='w', format=tarfile.USTAR_FORMAT) as archive:
        for name, content in sorted(payloads.items()):
            entry = tarfile.TarInfo(name)
            entry.size = len(content); entry.mode = 0o644; entry.mtime = 0
            archive.addfile(entry, io.BytesIO(content))
    data = gzip.compress(buffer.getvalue(), compresslevel=9, mtime=0)
    checked, checked_manifest = read_native_archive(data, sha256(data))
    if checked != payloads or checked_manifest != manifest:
        raise ValueError('native-source archive round-trip mismatch')
    with Path(output).open('xb') as stream:
        stream.write(data)
    return dict(schema='p1-integrated-native-source-export-v1', path=str(Path(output).resolve()),
                bytes=len(data), sha256=sha256(data), commit=commit, tree=tree,
                immutable_git_objects_only=True, files=files)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--exoboot', type=Path, required=True)
    parser.add_argument('--ref', required=True)
    parser.add_argument('--expected-tree', required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    print(json.dumps(export_native_sources(args.exoboot, args.ref, args.expected_tree, args.output), indent=2))


if __name__ == '__main__':
    main()
