#!/usr/bin/env python3
"""Tiny synthetic S35 archives only; no live closure, network or device access."""
import hashlib
import importlib.util
import inspect
import io
import json
from pathlib import Path
import tarfile
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'tools/p1/verify_closed_s35_archive.py'


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    value = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(value)
    return value


verify = load('verify_s35', SOURCE)
old = load('verify_s34', ROOT / 'tools/p1/verify_closed_s34_archive.py')
sha = lambda value: hashlib.sha256(value).hexdigest()
cases = []
assert inspect.getsource(verify.extract_verified) == inspect.getsource(old.extract_verified)
assert inspect.getsource(verify.safe_name).replace('sample-35', 'sample-34') == inspect.getsource(old.safe_name)
cases.append('bounded-extractor-and-path-rules-reused-unchanged')
launcher = (ROOT / 'tools/p1/launch_stock_compressed_s35.sh').read_bytes()
exporter = (ROOT / 'tools/p1/export_closed_s35.sh').read_text()
assert verify.LAUNCHER_SHA == sha(launcher)
assert all(pin in launcher.decode() and pin in exporter for pin in (
    verify.SOURCE, verify.SOURCE_TREE, verify.MANIFEST_SHA,
    *verify.INPUTS.values()))
assert verify.LAUNCHER_SHA in exporter
assert verify.PACKAGE_SHA in launcher.decode()
cases.append('production-native09-pins-and-exporter-match')
END = '2026-12-19T14:42:15Z'  # Synthetic fixture, never a claimed real end.
for raw, end in [(True, END), (-1, END), (256, END), (3, 'REQUIRED'),
                 (3, '2026-02-30T14:42:15Z'), (3, '2026-12-19T13:42:14Z')]:
    try:
        verify.outcome(raw, end)
        raise AssertionError('invalid outcome accepted')
    except ValueError:
        cases.append('outcome-refused-' + str(raw) + '-' + end)


def stat(pid, start, session='0'):
    fields = ['S'] + ['0'] * 18 + [str(start)] + ['0'] * 3
    fields[3] = str(session)
    return f'{pid} (synthetic ) fixture) ' + ' '.join(fields) + '\n'


manifest = (json.dumps({'skrillex_commit': verify.SOURCE, 'skrillex_tree': verify.SOURCE_TREE,
                        'synthetic_fixture': True}, indent=2) + '\n').encode()
production_manifest_sha = verify.MANIFEST_SHA
# Only the imported test instance uses this tiny fixture. Its production hash
# was bound to the real launcher/exporter above; no source pin is changed.
verify.MANIFEST_SHA = sha(manifest)
completion = {'schema': 'p1-s35-completion-v1', 'runner_raw_status': 3,
              'guest_acceptance_claimed': False, 'kde_claimed': False,
              'frame_evidence': 'raw native-presenter producer/consumer lines in runner.log'}
source = {'sample-35/raw-status': b'3\n', 'sample-35/end.utc': (END + '\n').encode(),
          'sample-35/start.utc': (verify.START + '\n').encode(),
          'sample-35/host-boot-id': (verify.BOOT + '\n').encode(),
          'sample-35/runner-pid': b'24167\n',
          'sample-35/runner-start.stat': stat(24167, 14055166).encode(),
          'sample-35/supervisor-pid': b'24001\n', 'sample-35/launcher-pid': b'24000\n',
          'sample-35/memory-observer.pid': b'24168\n',
          'sample-35/supervisor.stat': stat(24001, 14054000, 24001).encode(),
          'sample-35/supervisor.stat-tail': stat(24001, 14054000, 24001).rsplit(') ', 1)[1].encode(),
          'sample-35/completion.json': (json.dumps(completion, separators=(',', ':')) + '\n').encode(),
          'sample-35/runtime-manifest.json': manifest, 'sample-35/launcher.sh': launcher,
          'sample-35/launcher.sha256': (sha(launcher) + '\n').encode(),
          'sample-35/final-inputs.sha256': ''.join(f'{v}  {k}\n' for k, v in verify.INPUTS.items()).encode(),
          'sample-35/build-contract': f'source={verify.SOURCE}\ntree={verify.SOURCE_TREE}\npackage_sha256={verify.PACKAGE_SHA}\n'.encode(),
          'sample-35/supervisor.stdout': b'S35_COMPLETE raw_status=3\n',
          'sample-35/cow-mount.inode': b'99:100\n',
          'cow/tmpfs/root.cow': b'synthetic cow\0' * 16,
          'sample-35/runner.log': b'fixture only\n', 'sample-35/serial.log': b'fixture only\n'}
for name in ('cow-mounted.mounts', 'start.mounts', 'end.mounts'):
    source['sample-35/' + name] = f'p1-s35-cow {verify.COW_MOUNT} tmpfs rw,nosuid,nodev,noexec 0 0\n'.encode()
for index in range(40 - len(source)):
    source[f'sample-35/final-admission/fixture-{index:02}.txt'] = b'fixture\n'


def sealed(payload):
    names = sorted(name for name in payload if name != 'cow/tmpfs/root.cow') + ['cow/tmpfs/root.cow']
    files = {name: payload[name] for name in names}
    files['export-final-01/files.txt'] = ''.join(name + '\n' for name in names).encode()
    files['export-final-01/source.sha256'] = ''.join(f'{sha(payload[n])}  {n}\n' for n in names).encode()
    files['export-final-01/source.sizes'] = ''.join(f'{n} {len(payload[n])}\n' for n in names).encode()
    files['export-final-01/source.identity'] = ''.join(f'{n} 99:{i+200}:{len(payload[n])}:1:1:1\n' for i, n in enumerate(names)).encode()
    files['export-final-01/source.allocation'] = ''.join(f'{n} {(len(payload[n])+511)//512}\n' for n in names).encode()
    return files


def write_archive(path, files, extra=None):
    with tarfile.open(path, 'w:gz', format=tarfile.PAX_FORMAT) as stream:
        for name, data in files.items():
            item = tarfile.TarInfo(name); item.size = len(data)
            stream.addfile(item, io.BytesIO(data))
        if extra:
            name, kind = extra
            item = tarfile.TarInfo(name)
            if kind == 'pax': item.pax_headers = {'comment': 'unsupported metadata'}
            else: item.type = kind
            if kind in (tarfile.SYMTYPE, tarfile.LNKTYPE): item.linkname = '/untrusted-target'
            stream.addfile(item, io.BytesIO(b''))


variants = ['valid', 'status', 'stat', 'missing-owner', 'bad-owner', 'supervisor-pid',
            'supervisor-start', 'supervisor-attached', 'completion-extra', 'completion-kde',
            'manifest-source', 'launcher', 'build-contract', 'final-inputs', 'marker',
            'cow-device', 'cow-mount-ro', 'cow-mount-missing', 'source-changed', 'source-missing',
            'empty-identities', 'identity-size', 'identity-links', 'allocation-negative',
            'inventory-order', 'duplicate-hash', 'duplicate-size', 'duplicate-member',
            'symlink', 'hardlink', 'directory', 'fifo', 'pax', 'traversal', 'absolute',
            'crc', 'archive-size', 'archive-hash', 'existing-output']
with tempfile.TemporaryDirectory(prefix='s35-verifier-offline-') as temporary:
    root = Path(temporary)
    for mode in variants:
        d = root / mode; d.mkdir()
        payload = dict(source); extra = None; verify.MANIFEST_SHA = sha(manifest)
        if mode == 'status': payload['sample-35/raw-status'] = b'0\n'
        elif mode == 'stat': payload['sample-35/runner-start.stat'] = stat(24167, 14055167).encode()
        elif mode == 'missing-owner':
            del payload['sample-35/memory-observer.pid']; payload['sample-35/extra-fixture'] = b'fixture\n'
        elif mode == 'bad-owner': payload['sample-35/launcher-pid'] = b'0\n'
        elif mode == 'supervisor-pid': payload['sample-35/supervisor-pid'] = b'24002\n'
        elif mode == 'supervisor-start': payload['sample-35/supervisor.stat-tail'] = stat(24001, 1, 24001).rsplit(') ', 1)[1].encode()
        elif mode == 'supervisor-attached': payload['sample-35/supervisor.stat'] = stat(24001, 14054000, 1).encode()
        elif mode.startswith('completion-'):
            data = completion | ({'unexpected': True} if mode == 'completion-extra' else {'kde_claimed': True})
            payload['sample-35/completion.json'] = (json.dumps(data, separators=(',', ':')) + '\n').encode()
        elif mode == 'manifest-source':
            data = manifest.replace(verify.SOURCE.encode(), b'0' * 40)
            payload['sample-35/runtime-manifest.json'] = data; verify.MANIFEST_SHA = sha(data)
        elif mode == 'launcher': payload['sample-35/launcher.sh'] = b'wrong launcher\n'
        elif mode in ('build-contract', 'final-inputs', 'marker'):
            name = {'build-contract': 'build-contract', 'final-inputs': 'final-inputs.sha256', 'marker': 'supervisor.stdout'}[mode]
            payload['sample-35/' + name] = b'wrong\n'
        elif mode == 'cow-device': payload['sample-35/cow-mount.inode'] = b'98:100\n'
        elif mode == 'cow-mount-ro': payload['sample-35/end.mounts'] = payload['sample-35/end.mounts'].replace(b' rw,', b' ro,')
        elif mode == 'cow-mount-missing': payload['sample-35/cow-mounted.mounts'] = b''
        files = sealed(payload)
        if mode == 'source-changed': files['sample-35/runner.log'] = b'changed after seal\n'
        elif mode == 'source-missing': del files['sample-35/runner.log']
        elif mode == 'empty-identities': files['export-final-01/source.identity'] = b''
        elif mode == 'identity-size': files['export-final-01/source.identity'] = files['export-final-01/source.identity'].replace(b'cow/tmpfs/root.cow 99:239:224:', b'cow/tmpfs/root.cow 99:239:225:')
        elif mode == 'identity-links': files['export-final-01/source.identity'] = files['export-final-01/source.identity'].replace(b':1:1:1\n', b':1:1:2\n', 1)
        elif mode == 'allocation-negative': files['export-final-01/source.allocation'] = files['export-final-01/source.allocation'].replace(b' 1\n', b' -1\n', 1)
        elif mode == 'inventory-order': files['export-final-01/files.txt'] = b'\n'.join(files['export-final-01/files.txt'].splitlines()[::-1]) + b'\n'
        elif mode in ('duplicate-hash', 'duplicate-size'):
            key = 'export-final-01/source.' + ('sha256' if mode == 'duplicate-hash' else 'sizes')
            files[key] += files[key].splitlines()[0] + b'\n'
        elif mode == 'duplicate-member': extra = ('sample-35/raw-status', tarfile.REGTYPE)
        elif mode in ('symlink', 'hardlink', 'directory', 'fifo', 'pax'):
            extra = ('sample-35/extra', {'symlink': tarfile.SYMTYPE, 'hardlink': tarfile.LNKTYPE,
                                       'directory': tarfile.DIRTYPE, 'fifo': tarfile.FIFOTYPE, 'pax': 'pax'}[mode])
        elif mode == 'traversal': extra = ('sample-35/../../outside', tarfile.REGTYPE)
        elif mode == 'absolute': extra = ('/tmp/outside', tarfile.REGTYPE)
        path = d / 'archive.tgz'; write_archive(path, files, extra)
        if mode == 'crc':
            data = bytearray(path.read_bytes()); data[-8] ^= 1; path.write_bytes(data)
        expected_bytes = path.stat().st_size + (mode == 'archive-size')
        expected_sha = '0' * 64 if mode == 'archive-hash' else verify.digest(path)
        output = d / 'extracted'
        if mode == 'existing-output': output.mkdir()
        before, before_sha = verify.identity(path), verify.digest(path)
        rejected = False
        try:
            receipt = verify.validate_s35(output, verify.extract_verified(path, expected_bytes, expected_sha, output), 3, END)
        except (ValueError, KeyError, OSError, EOFError, tarfile.TarError):
            rejected = True
        assert rejected == (mode != 'valid'), (mode, rejected)
        assert before == verify.identity(path) and before_sha == verify.digest(path)
        if mode == 'valid':
            assert receipt['verified'] and receipt['regular_member_count'] == 45
            assert receipt['cow_sha256'] == sha(source['cow/tmpfs/root.cow'])
            assert receipt['owner_records_consistent'] and receipt['cow_mount_record_consistency_verified']
            assert receipt['live_owner_absence_independently_verified'] is False
            assert receipt['guest_acceptance_claimed'] is receipt['kde_claimed'] is False
        cases.append('archive-' + mode)
verify.MANIFEST_SHA = production_manifest_sha
print(json.dumps({'schema': 'p1-s35-archive-offline-v1', 'passed': len(cases), 'cases': cases,
                  'verifier_sha256': sha(SOURCE.read_bytes()), 'test_sha256': sha(Path(__file__).read_bytes()),
                  'physical_execution': False, 'closure_observed': False, 'target_archive_execution': False,
                  'scope': 'Tiny synthetic tarballs and local verification only; production native09 pins are unchanged.'}, indent=2))
