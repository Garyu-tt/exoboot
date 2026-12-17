#!/usr/bin/env python3
"""Extract pinned upstream-CI ARM tools into this project's dependency directory.

No package install, container runtime, compiler invocation or mount change.
Only devkitARM and GNU make are extracted from the upstream CI image's layers.
"""
import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import tarfile
import urllib.request

REPOSITORY = 'devkitpro/devkitarm'
IMAGE = '20260610'
MANIFEST = 'sha256:15b79ce75822c289538d8153da5fa7aafe5e6adc32ad8a575a197beca0f0761b'
LAYERS = (
    ('74701f26999d7854982cfa51dafd83beeaf644031b943c4cbd0a245139a742a4', 265076006),
    ('3c5026e520aeec9e208399f6d0a62098d5ee4c13d8cca97cdb9adbc6bb56a1c0', 215133357),
)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--deps', type=Path, required=True)
    args = parser.parse_args()
    root = args.deps.resolve() / ('devkitpro-' + IMAGE)
    root.mkdir(parents=True, exist_ok=True)
    with urllib.request.urlopen('https://auth.docker.io/token?service=registry.docker.io&scope=repository:'
                                + REPOSITORY + ':pull', timeout=30) as response:
        token = json.load(response)['token']
    files = []
    for digest, size in LAYERS:
        archive = root / (digest + '.tar.gz')
        if not archive.is_file():
            temporary = archive.with_suffix('.partial')
            request = urllib.request.Request('https://registry-1.docker.io/v2/' + REPOSITORY +
                '/blobs/sha256:' + digest, headers={'Authorization': 'Bearer ' + token})
            with urllib.request.urlopen(request, timeout=45) as response, temporary.open('wb') as stream:
                total = 0
                while chunk := response.read(1024 * 1024):
                    total += len(chunk)
                    if total > size:
                        raise SystemExit('Image layer exceeded its pinned size')
                    stream.write(chunk)
            if temporary.stat().st_size != size or hashlib.file_digest(temporary.open('rb'), 'sha256').hexdigest() != digest:
                raise SystemExit('Image layer digest mismatch')
            temporary.replace(archive)
        with archive.open('rb') as stream:
            actual = hashlib.file_digest(stream, 'sha256').hexdigest()
        if archive.stat().st_size != size or actual != digest:
            raise SystemExit('Cached image layer digest mismatch')
        with tarfile.open(archive, 'r:gz') as bundle:
            for member in bundle:
                name = PurePosixPath(member.name)
                if name.is_absolute() or '..' in name.parts:
                    raise SystemExit('Unsafe image member')
                if str(name) != 'usr/bin/make' and not str(name).startswith('opt/devkitpro/devkitARM/'):
                    continue
                bundle.extract(member, path=root, filter='data')
                if member.isfile():
                    files.append(str(name))
    compiler = root / 'opt/devkitpro/devkitARM/bin/arm-none-eabi-gcc'
    make = root / 'usr/bin/make'
    if not compiler.is_file() or not make.is_file():
        raise SystemExit('Pinned image did not provide the required tools')
    receipt = {'image': REPOSITORY + ':' + IMAGE, 'manifest': MANIFEST,
               'layers': [{'sha256': digest, 'bytes': size} for digest, size in LAYERS],
               'extracted_files': len(files), 'compiler': str(compiler), 'make': str(make),
               'compiler_invoked': False, 'system_install': False}
    (root / 'EXTRACTION.json').write_text(json.dumps(receipt, indent=2) + '\n')
    print(json.dumps(receipt, indent=2))


if __name__ == '__main__':
    main()
