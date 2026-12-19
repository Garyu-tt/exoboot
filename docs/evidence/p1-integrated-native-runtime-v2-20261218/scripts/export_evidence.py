#!/usr/bin/env python3
"""Export this lane's finished build; never read guest RAM or host entropy."""
from pathlib import Path
import base64
import gzip
import hashlib
import io
import json
import tarfile

B = Path('/mnt/c/Users/mIrbI/Documents/Exoboot-Skrillex-Continuation/cab492c50379/p0')
P = B / 'p1-integrated-runtime-20261218-v2'
BUILD = P / 'build-v1'
O = P / 'evidence-export-v1'
O.mkdir(exist_ok=False)


def sha(data):
    return hashlib.sha256(data).hexdigest()


receipt = json.loads((BUILD / 'bundle-receipt.json').read_text())
addon = (BUILD / 'integrated-runtime-arm64-addon.tar.gz').read_bytes()
assert len(addon) == receipt['bytes'] == 1268188
assert sha(addon) == receipt['sha256'] == '58c28f3654199e72ff13830f5cf093c4bd93de5b274f4b58cf2c78aa210e572f'
assert receipt['skrillex_commit'] == 'a578f58150ab0d2fff54311e8d6b8ac68328def0'
assert receipt['skrillex_tree'] == '974931d498cceb6ca1e21275ff99f9cd7b9570e4'
files = {}
for path in sorted(BUILD.iterdir()):
    if path.is_file() and path.suffix in ('.json', '.stdout', '.stderr', '.mk'):
        files['controls/' + path.name] = path.read_bytes()
for name in ('MANIFEST.json', 'SHA256SUMS'):
    files['runtime/' + name] = (BUILD / 'runtime' / name).read_bytes()
for name in ('source-import.json', 'build_integrated_native_runtime_v2.py'):
    files[name] = (P / name).read_bytes()
files['native-source-manifest.json'] = (BUILD / 'native-source/source-manifest.json').read_bytes()
commands = json.loads(files['controls/commands.json'])
for command in commands:
    for stream in ('stdout', 'stderr'):
        raw = files['controls/' + command['name'] + '.' + stream]
        assert sha(raw) == command[stream + '_sha256']
inventory = [{'path': name, 'bytes': len(data), 'sha256': sha(data)} for name, data in sorted(files.items())]
files['export-manifest.json'] = (json.dumps({'files': inventory, 'physical_execution': False,
                                          'seed_or_seed_digest_exported': False}, indent=2) + '\n').encode()
stream = io.BytesIO()
with tarfile.open(fileobj=stream, mode='w', format=tarfile.USTAR_FORMAT) as archive:
    for name, data in sorted(files.items()):
        member = tarfile.TarInfo(name)
        member.size = len(data)
        member.mode = 0o644
        member.mtime = 0
        archive.addfile(member, io.BytesIO(data))
artifacts = {'build-history.tar.gz': gzip.compress(stream.getvalue(), 9, mtime=0),
             'integrated-runtime-arm64-addon.tar.gz': addon}
export = []
for name, data in artifacts.items():
    (O / name).write_bytes(data)
    wire = base64.b64encode(data).decode('ascii')
    parts = []
    for index, start in enumerate(range(0, len(wire), 80000)):
        part = name + '.' + str(index).zfill(3) + '.b64'
        (O / part).write_text(wire[start:start + 80000])
        parts.append(part)
    export.append({'name': name, 'bytes': len(data), 'sha256': sha(data), 'parts': parts})
(O / 'receipt.json').write_text(json.dumps(export, indent=2) + '\n')
print(json.dumps(export), flush=True)
