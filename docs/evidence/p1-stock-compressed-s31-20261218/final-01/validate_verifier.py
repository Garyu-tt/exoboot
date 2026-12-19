#!/usr/bin/env python3
"""Exercise saved-evidence integrity boundaries in disposable local copies."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


def seal(root):
    manifest = json.loads((root / 'manifest.json').read_text())
    manifest['artifacts'] = {
        path.relative_to(root).as_posix(): {
            'bytes': path.stat().st_size,
            'sha256': hashlib.sha256(path.read_bytes()).hexdigest(),
        }
        for path in sorted(root.rglob('*'))
        if path.is_file() and path != root / 'manifest.json'
        and '__pycache__' not in path.parts
    }
    (root / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')


def run(root):
    return subprocess.run([sys.executable, '-B', str(root / 'verify.py')],
                          capture_output=True, text=True, timeout=30)


def main():
    original = Path(__file__).resolve().parent
    baseline = run(original)
    if baseline.returncode:
        raise RuntimeError('baseline verifier failed: ' + baseline.stderr)
    cases = [{'case': 'unmodified packet', 'returncode': baseline.returncode,
              'expected': 'PASS', 'matched': True, 'stdout': baseline.stdout.strip()}]
    controls = [
        ('snapshot-byte-change', 'size/hash mismatch'),
        ('command-byte-change', 'size/hash mismatch'),
        ('summary-overclaim', 'summary does not match preserved evidence'),
        ('materialized-fifo', 'materialized symlink or special file'),
        ('earlier-prefix-change', 'earlier serial prefix changed'),
        ('overlay-byte-change', 'size/hash mismatch'),
    ]
    with tempfile.TemporaryDirectory(prefix='s31-evidence-controls-') as scratch:
        for name, expected in controls:
            parent = Path(scratch) / name
            copied = parent / 'final-01'
            shutil.copytree(original, copied, ignore=shutil.ignore_patterns('__pycache__'))
            shutil.copytree(original.parent / 'start-01', parent / 'start-01')
            if name == 'snapshot-byte-change':
                path = copied / 'snapshot/sample-31/completion.json'
                path.write_bytes(path.read_bytes().replace(b'143', b'137', 1))
            elif name == 'command-byte-change':
                path = copied / 'raw/serial11/commands/0039-s31-owned-panic-stop02.txt'
                path.write_bytes(path.read_bytes().replace(b'kill -TERM', b'kill -KILL', 1))
            elif name == 'summary-overclaim':
                path = copied / 'summary.json'
                summary = json.loads(path.read_text())
                summary['exact_panic_retirement_known'] = True
                path.write_text(json.dumps(summary, indent=2) + '\n')
            elif name == 'materialized-fifo':
                os.mkfifo(copied / 'snapshot/sample-31/input')
            elif name == 'earlier-prefix-change':
                path = parent / 'start-01/raw/serial11/received-prefix-38172.bin'
                data = bytearray(path.read_bytes())
                data[0] ^= 1
                path.write_bytes(data)
            elif name == 'overlay-byte-change':
                path = copied / 'overlay-01/receiver/root.cow.gz'
                data = bytearray(path.read_bytes())
                data[-1] ^= 1
                path.write_bytes(data)
            # Re-seal the outer copy so every rejection exercises a lower
            # evidence boundary, not just the general file manifest.
            seal(copied)
            result = run(copied)
            matched = result.returncode != 0 and expected in result.stderr
            cases.append({'case': name, 'outer_manifest_refreshed': True,
                          'returncode': result.returncode, 'expected_error': expected,
                          'matched': matched, 'stderr_last_line': result.stderr.splitlines()[-1]
                          if result.stderr else ''})
            if not matched:
                raise RuntimeError(name + ': incorrect rejection: ' + result.stdout + result.stderr)
    report = {
        'schema': 'p1-s31-final-verifier-controls-v1',
        'scope': 'local evidence verification only; no device access or saved command execution',
        'verifier_sha256': hashlib.sha256((original / 'verify.py').read_bytes()).hexdigest(),
        'control_script_sha256': hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
        'passed': True, 'cases': cases,
    }
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
