#!/usr/bin/env python3
"""Download pinned tools into one project directory. No install, sudo or compile."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import tarfile
import urllib.request
import zipfile

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--deps', type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    lock = json.loads((root / 'DEPENDENCIES.lock.json').read_text())
    deps = args.deps.resolve()
    deps.mkdir(parents=True, exist_ok=True)
    if shutil.disk_usage(deps).free < 1800 * 1024 * 1024:
        raise SystemExit('At least 1.8 GiB free space is required in the isolated tool directory')
    for name, item in lock.items():
        if item.get('vendored'):
            continue
        archive = deps / item['url'].rsplit('/', 1)[1]
        target = deps / item['directory']
        stamp = target / '.verified-download'
        if stamp.is_file() and stamp.read_text().strip() == item['sha256']:
            print(name + ': already prepared', flush=True)
            continue
        if not archive.is_file() or hashlib.sha256(archive.read_bytes()).hexdigest() != item['sha256']:
            partial = archive.with_name(archive.name + '.partial')
            print(name + ': downloading', flush=True)
            request = urllib.request.Request(item['url'], headers={'User-Agent': 'ExobootCompanionBuild/0.1'})
            with urllib.request.urlopen(request, timeout=45) as response, partial.open('wb') as out:
                shutil.copyfileobj(response, out, 1024 * 1024)
            if hashlib.sha256(partial.read_bytes()).hexdigest() != item['sha256']:
                raise SystemExit(name + ': SHA-256 mismatch; untrusted download was not extracted')
            partial.replace(archive)
        if name == 'webview2':
            wanted = {'build/native/include/WebView2.h', 'runtimes/win-x64/native/WebView2Loader.dll', 'LICENSE.txt'}
            with zipfile.ZipFile(archive) as z:
                for member in wanted:
                    p = target / member
                    p.parent.mkdir(parents=True, exist_ok=True)
                    p.write_bytes(z.read(member))
        elif name == 'ninja':
            target.mkdir(exist_ok=True)
            with zipfile.ZipFile(archive) as z:
                (target / 'ninja').write_bytes(z.read('ninja'))
            (target / 'ninja').chmod(0o755)
        else:
            # Python's data filter rejects traversal, external links and devices.
            with tarfile.open(archive) as t:
                t.extractall(deps, filter='data')
        stamp.write_text(item['sha256'] + '\n')
        print(name + ': verified and extracted', flush=True)
    print('Dependencies ready; no compiler has been run.', flush=True)

if __name__ == '__main__':
    main()
